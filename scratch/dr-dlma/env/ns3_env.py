"""Gymnasium interface to one process-local ns-3 simulation.

Node 0 is the AP. Other node IDs follow the supplied station list starting at
one. DR actions/observations use only DR entries in that order. Feedback belongs
to the actual transmission 2*D slots earlier. Unfilled history means silence.
"""
from __future__ import annotations

import ctypes as ct
from dataclasses import dataclass
from pathlib import Path
import sys
import weakref

import numpy as np

_BUILD = Path(__file__).resolve().parents[1] / "build"
try:
    import gymnasium as gym
except ModuleNotFoundError:
    sys.path.insert(0, str(_BUILD / "pydeps"))
    import gymnasium as gym


@dataclass(frozen=True)
class Station:
    role: str
    xyz: tuple[float, float, float]
    active: bool = True
    frame_len: int = 10
    x_slots: int = 0
    offset: int = 0
    slot_mask: int = 0
    q: float = 0.1


I, U, D, L = ct.c_int, ct.c_uint32, ct.c_double, ct.c_uint64
P = ct.POINTER


class SimNode(ct.Structure):
    _fields_ = [("role", I), ("active", I), ("x", D), ("y", D), ("z", D),
                ("frame_len", U), ("x_slots", U), ("offset", U), ("slot_mask", U), ("q", D)]


class SimConfig(ct.Structure):
    _fields_ = [("count", I), ("channel_mode", I), ("nodes", P(SimNode)),
                ("slot_len", D), ("frequency_khz", D), ("tx_power_w", D), ("range_m", D),
                ("noise_db", D), ("ap_x", D), ("ap_y", D), ("ap_z", D), ("seed", U)]


class SimNodeStats(ct.Structure):
    _fields_ = [("tx", L), ("rx", L), ("energy_j", D), ("sinr_sum_db", D),
                ("last_uplink_delay_s", D)]


class SimStats(ct.Structure):
    _fields_ = [(key, L) for key in (
        "slots", "phy_tx", "phy_rx", "collisions", "sinr_drops", "ap_collisions",
        "ap_sinr_drops", "data_tx", "ap_data_rx", "ack_tx", "ack_rx", "beacons", "beacon_rx"
    )] + [("time_s", D), ("energy_j", D), ("ap_last_sinr_db", D), ("last_ack_target", I)]


_lib = ct.CDLL(str(_BUILD / "libdr_dlma_sim.so"))
for _name, _args in {
    "sim_create": [P(SimConfig)],
    "sim_step": [P(I), I, P(I), P(D), P(D)],
    "sim_set_node_position": [I, D, D, D],
    "sim_set_tdma_mask": [I, I],
    "sim_set_node_active": [I, I],
    "sim_measure_delay_slots": [I],
    "sim_get_stats": [P(SimStats)],
    "sim_get_node_stats": [I, P(SimNodeStats)],
    "sim_get_address": [I],
    "sim_get_ack_target": [I],
    "sim_close": [],
}.items():
    _fn = getattr(_lib, _name)
    _fn.argtypes = _args
    _fn.restype = None if _name == "sim_close" else I


def _checked(rc):
    if rc < 0:
        reasons = {-1: "invalid configuration or argument", -2: "installation failed",
                   -3: "simulator clock mismatch", -4: "bridge slotSeq mismatch",
                   -5: "beacon not received or AP unavailable"}
        raise RuntimeError(f"ns-3 error {rc}: {reasons.get(rc, 'unknown')}")
    return rc


class Ns3Env(gym.Env):
    """One action bit and one encoded observation per DR. Reward is held at zero.

    The baseline is a 5-slot DR link and an 8-slot TDMA link with X=0.
    Use channel_mode=0 for isolated up/down links, 1 for one shared channel.
    A single ns-3 global simulator requires a separate process per concurrent env.
    """
    metadata = {"render_modes": []}
    _owner = None

    def __init__(self, nodes=None, *, channel_mode=0, slot_len=1.0, frequency_khz=8.0,
                 tx_power_w=80.0, range_m=15000.0, noise_db=65.0, ap_xyz=(0, 0, 0)):
        super().__init__()
        if nodes is None:
            nodes = [Station("dr", (7500, 0, 0)), Station("tdma", (-12000, 0, 0))]
        self.nodes = tuple(nodes)
        self.dr_ids = tuple(i for i, n in enumerate(self.nodes, 1) if n.role.lower() == "dr")
        self.num_dr = len(self.dr_ids)
        self._params = channel_mode, slot_len, frequency_khz, tx_power_w, range_m, noise_db, ap_xyz
        self.action_space = (gym.spaces.MultiBinary(self.num_dr) if self.num_dr else
                             gym.spaces.Box(0, 1, (0,), dtype=np.int8))
        self.observation_space = gym.spaces.Box(-2, 2, (self.num_dr,), dtype=np.int32)
        self._obs, self._sinr, self._energy = (I * self.num_dr)(), (D * self.num_dr)(), (D * self.num_dr)()
        self._live = False
        self._seed = 1

    def reset(self, *, seed=None, options=None):
        super().reset(seed=seed)
        if Ns3Env._owner and Ns3Env._owner() not in (None, self):
            raise RuntimeError("Close the other ns-3 env first")
        self.close()
        if seed is not None:
            self._seed = (int(seed) - 1) % 4294944442 + 1
        roles = {"dr": 1, "tdma": 2, "aloha": 3}
        raw = []
        for n in self.nodes:
            if any(not 0 <= v <= 0xffffffff for v in
                   (n.frame_len, n.x_slots, n.offset, n.slot_mask)):
                raise ValueError("TDMA parameters must be uint32")
            raw.append(SimNode(roles[n.role.lower()], int(n.active), *n.xyz, n.frame_len,
                               n.x_slots, n.offset, n.slot_mask, n.q))
        arr = (SimNode * len(raw))(*raw)
        mode, slot, freq, power, radius, noise, ap = self._params
        cfg = SimConfig(len(arr), mode, arr, slot, freq, power, radius, noise, *ap, self._seed)
        _checked(_lib.sim_create(ct.byref(cfg)))
        self._live = True
        Ns3Env._owner = weakref.ref(self)
        self._slot = 0
        addresses = tuple(_checked(_lib.sim_get_address(i)) for i in range(len(arr) + 1))
        return np.full(self.num_dr, -2, dtype=np.int32), {
            "addresses": addresses, "dr_ids": self.dr_ids, "time_s": self.stats()["time_s"]
        }

    def _require_live(self):
        if not self._live:
            raise RuntimeError("Call reset() first")

    def step(self, action):
        self._require_live()
        a = np.asarray(action).reshape(-1)
        if a.size != self.num_dr or not ((a == 0) | (a == 1)).all():
            raise ValueError(f"Expected {self.num_dr} binary actions")
        raw = (I * self.num_dr)(*map(int, a))
        _checked(_lib.sim_step(raw, self.num_dr, self._obs, self._sinr, self._energy))
        # Gymnasium compares info across seeded resets. NaN != NaN, so use
        # -inf for no decoded signal and expose a separate validity mask.
        sinr = np.ctypeslib.as_array(self._sinr).copy()
        valid = np.isfinite(sinr)
        sinr[~valid] = -np.inf
        info = {"slot": self._slot, "sinr_db": sinr, "sinr_valid": valid,
                "energy_j": np.ctypeslib.as_array(self._energy).copy(),
                "ack_target": tuple(_lib.sim_get_ack_target(i) for i in range(self.num_dr))}
        self._slot += 1
        return np.ctypeslib.as_array(self._obs).copy(), 0.0, False, False, info

    def node_stats(self):
        self._require_live()
        rows = []
        for i in range(len(self.nodes) + 1):
            s = SimNodeStats()
            _checked(_lib.sim_get_node_stats(i, ct.byref(s)))
            rows.append({key: getattr(s, key) for key, _ in s._fields_})
        return rows

    def stats(self):
        self._require_live()
        s = SimStats()
        _checked(_lib.sim_get_stats(ct.byref(s)))
        return {key: getattr(s, key) for key, _ in s._fields_}

    def set_node_position(self, node_id, x, y, z):
        self._require_live()
        _checked(_lib.sim_set_node_position(node_id, x, y, z))

    def set_tdma_mask(self, node_id, mask_bits):
        self._require_live()
        if not 0 <= mask_bits <= 0xffffffff:
            raise ValueError("Mask must be uint32")
        _checked(_lib.sim_set_tdma_mask(node_id, mask_bits))

    def set_node_active(self, node_id, active):
        self._require_live()
        _checked(_lib.sim_set_node_active(node_id, int(active)))

    def measure_delay_slots(self, dr_idx=0):
        """Pause regular TX for a one-way acoustic probe. Elapsed slots count in stats."""
        self._require_live()
        rc = _lib.sim_measure_delay_slots(dr_idx)
        self._slot = self.stats()["slots"]
        return _checked(rc)

    def close(self):
        if self._live:
            _lib.sim_close()
            self._live = False
            Ns3Env._owner = None

    def __del__(self):
        self.close()
