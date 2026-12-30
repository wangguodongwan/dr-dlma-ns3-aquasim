"""Fig. 5 and Fig. 8 training on Aqua-Sim. AP-side metrics are collected after controller updates."""
import argparse
from contextlib import nullcontext
from dataclasses import asdict
from math import dist, isclose
import csv
import hashlib
import json
from pathlib import Path
import time

import numpy as np
import torch

from algo.model import Config
from algo.policy import Controller
from env.ns3_env import Ns3Env, Station

ROOT = Path(__file__).resolve().parent
PRE = 8
DELAYS = ((5, 8, 6), (5, 8, 7), (5, 5, 6), (3, 8, 6))


def parse_args():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--scenario", choices=("fig5a", "fig5b", "fig5c", "fig8a", "fig8b"), default="fig5a")
    p.add_argument("--used", type=int, choices=range(11))
    p.add_argument("--aloha-q", type=float)
    p.add_argument("--channel-mode", choices=("dual", "single"), default="dual")
    p.add_argument("--slots", type=int, default=50000)
    p.add_argument("--seed", type=int, default=42)
    p.add_argument("--range-m", type=float, default=22000)
    p.add_argument("--delay-group", type=int, choices=range(1, 5), default=1)
    p.add_argument("--no-trace", action="store_true", help="Only write the summary and policy")
    a = p.parse_args()
    if a.used is None:
        a.used = {"fig5a": 9, "fig5b": 0, "fig5c": 2, "fig8a": 5, "fig8b": 0}[a.scenario]
    if a.aloha_q is None:
        a.aloha_q = .1 if a.scenario in ("fig5b", "fig5c") else 0.
    if not 0 <= a.aloha_q <= 1 or a.slots < 1 or not 0 <= a.seed < 2**32:
        p.error("Invalid probability, number of slots or seed")
    if (a.scenario == "fig5a" and a.aloha_q) or (a.scenario == "fig5b" and a.used):
        p.error("Fig. 5a has no ALOHA node and Fig. 5b has no TDMA node")
    if a.scenario.startswith("fig8") and (a.aloha_q or a.used != (5 if a.scenario == "fig8a" else 0)):
        p.error("Fig. 8 uses fixed competitor schedules")
    return a


def stations(a):
    if a.scenario.startswith("fig8"):
        dr, d2, d3 = DELAYS[a.delay_group - 1]
        nodes = [Station("dr", (1500 * dr, 0, 0))]
        for index, pos in enumerate(((-1500 * d2, 0, 0), (0, 0, -1500 * d3))):
            if a.scenario == "fig8a":
                phase, length = ((0, 3), (5, 2))[index]
                nodes.append(Station("tdma", pos, x_slots=length, offset=(PRE + phase) % 10))
            else:
                nodes.append(Station("aloha", pos, q=(.3, .6)[index]))
        return nodes
    nodes = [Station("dr", (7500, 0, 0))]
    # Relative to the first learning decision, occupy the last X frame slots.
    if a.scenario != "fig5b":
        nodes.append(Station("tdma", (-12000, 0, 0), x_slots=a.used,
                             offset=(PRE - a.used) % 10))
    if a.scenario != "fig5a":
        xyz = (-12000, 0, 0) if a.scenario == "fig5b" else (9000, 0, 0)
        nodes.append(Station("aloha", xyz, q=a.aloha_q))
    return nodes


def theory(x, q):
    p = x / 10
    return p * (1 - q) + (1 - p) * max(q, 1 - q)


def rates(targets, roles):
    out = {k: 0. for k in ("dr", "tdma", "aloha")}
    for i, role in enumerate(roles, 1):
        out[role] += float((targets == i).mean())
    out["total"] = float((targets > 0).mean())
    return out


def summarize_nodes(before, after, roles, delays, targets):
    rows = []
    for i, (b, e) in enumerate(zip(before, after)):
        tx, rx = e["tx"] - b["tx"], e["rx"] - b["rx"]
        delay = e["last_uplink_delay_s"]
        if i and delay >= 0:
            assert isclose(delay, delays[i-1], abs_tol=1e-8), (delay, delays)
        rows.append(dict(id=i, role=roles[i-1] if i else "ap", tx=tx, rx=rx,
                         energy_j=e["energy_j"] - b["energy_j"],
                         sinr_db=(e["sinr_sum_db"]-b["sinr_sum_db"])/rx if rx else None,
                         delay_s=delay if delay >= 0 else None,
                         throughput=float((targets == i).mean()) if i else None))
    return rows


def run(a, *, folder=None, version=None):
    torch.manual_seed(a.seed)
    np.random.seed(a.seed)
    started = time.perf_counter()
    cfg = Config()
    nodes = stations(a)
    delays = [round(dist(node.xyz, (0, 0, 0))/1500) for node in nodes]
    lag = 2 * delays[0]
    ctrl = Controller(cfg, lag)
    roles = [n.role for n in nodes]
    n = a.slots
    name = f"{a.scenario}_x{a.used}_q{a.aloha_q:g}_{a.channel_mode}_s{a.seed}_n{n}"
    if a.range_m != 22000:
        name += f"_r{a.range_m:g}"
    if a.scenario.startswith("fig8"):
        name += f"_g{a.delay_group}"
    if a.no_trace:
        name += "_compact"
    folder = folder or ROOT / "results" / name
    folder.mkdir(parents=True, exist_ok=True)
    targets = np.full(n, -1, np.int32)
    link_sinr = []
    ap_sinr = []
    blocks = 0
    if not version:
        print("Training", name, "lag", lag, "pre-roll", PRE, flush=True)
    trace = nullcontext() if a.no_trace else (folder / "trace.csv").open("w", newline="")
    with Ns3Env(nodes, channel_mode=int(a.channel_mode == "single"), range_m=a.range_m) as env, trace as f:
        env.reset(seed=a.seed)
        # Real packets fill the acoustic pipeline. The learner remains silent.
        for _ in range(PRE):
            env.step(0)
        start = prev = env.stats()
        before = env.node_stats()
        if f:
            log = csv.writer(f)
            log.writerow(("slot", "sim_slot", "action", "feedback_for", "obs", "reward",
                          "blocked_for_feedback", "dr_ack_target", "dr_sinr_db", "dr_energy_j",
                          "ap_ack_target", "ap_data_sinr_db", "phy_tx", "collisions", "ap_collisions",
                          "sinr_drops", "ap_sinr_drops", "updated", "updates", "active", "epsilon"))
        overlap_slots = 0
        for t in range(n):
            act = ctrl.act(t)
            obs, _, _, _, info = env.step(act)
            assert info["slot"] == t + PRE
            reward, updated, blocked = ctrl.receive(t, act, int(obs[0]))
            blocks += blocked
            cur = env.stats()
            overlap_slots += int(cur["ap_collisions"] > prev["ap_collisions"])
            if cur["ack_tx"] > prev["ack_tx"]:
                assert cur["ack_tx"] == prev["ack_tx"] + 1
                targets[t] = cur["last_ack_target"]
            received = cur["ap_data_rx"] > prev["ap_data_rx"]
            if received:
                ap_sinr.append(cur["ap_last_sinr_db"])
            if info["sinr_valid"][0]:
                link_sinr.append(info["sinr_db"][0])
            if t >= lag and a.channel_mode == "dual":
                assert info["ack_target"][0] == targets[t - lag // 2], (t, info)
                assert not blocked
            if f:
                delta = [cur[k] - prev[k] for k in ("phy_tx", "collisions", "ap_collisions",
                                                     "sinr_drops", "ap_sinr_drops")]
                log.writerow((t, t+PRE, act, t-lag if t >= lag else "", int(obs[0]), reward,
                              int(blocked), info["ack_target"][0],
                              info["sinr_db"][0] if info["sinr_valid"][0] else "",
                              info["energy_j"][0], targets[t], cur["ap_last_sinr_db"] if received else "",
                              *delta, int(updated), ctrl.agent.updates, int(ctrl.control.active),
                              ctrl.agent.epsilon))
            prev = cur
            if not version and (t+1) % 10000 == 0:
                print(f"slot={t+1} updates={ctrl.agent.updates} "
                      f"AP_last2000={(targets[t-1999:t+1]>0).mean():.4f}", flush=True)
        after = env.node_stats()
    assert all(torch.isfinite(p).all() for p in ctrl.agent.net.parameters())
    assert int((targets > 0).sum()) == cur["ack_tx"] - start["ack_tx"]
    assert len(ap_sinr) == cur["ap_data_rx"] - start["ap_data_rx"]
    counters = {k: cur[k]-start[k] for k in ("phy_tx", "phy_rx", "collisions", "ap_collisions",
                "sinr_drops", "ap_sinr_drops", "data_tx", "ap_data_rx", "ack_tx", "ack_rx", "energy_j")}
    # Two ALOHA nodes: choose silence (one sends) or TX (both silent).
    cap = max(.3*.4 + .7*.6, .7*.4) if a.scenario == "fig8b" else theory(a.used, a.aloha_q)
    counters["ap_overlap_slots"] = overlap_slots
    for prefix, rx in [("", "phy_rx"), ("ap_", "ap_data_rx")]:
        col = counters[prefix + "collisions"]
        attempts = counters[rx] + col + counters[prefix + "sinr_drops"]
        counters[prefix + "collision_rate"] = col / attempts if attempts else None
    window = min(cfg.window, n)
    node_stats = summarize_nodes(before, after, roles, delays, targets[-window:])
    assert isclose(sum(r["energy_j"] for r in node_stats), counters["energy_j"], abs_tol=1e-6)
    assert sum(r["tx"] for r in node_stats) == counters["phy_tx"]
    assert sum(r["rx"] for r in node_stats) == counters["phy_rx"]
    result = dict(**vars(a), version=version, delays=delays, topology=[asdict(n) for n in nodes],
                  node_stats=node_stats, name=name, window=window, theory=cap, pre_roll=PRE, lag=lag,
                  throughput=rates(targets[-window:], roles), all_slots=rates(targets, roles),
                  last_10000=rates(targets[-10000:], roles), updates=ctrl.agent.updates,
                  events=ctrl.events, loss=ctrl.agent.loss, config=cfg.metadata(), roles=roles,
                  dr_blocked_aligned=blocks, ap_mean_sinr_db=float(np.mean(ap_sinr)) if ap_sinr else None,
                  dr_mean_sinr_db=float(np.mean(link_sinr)) if link_sinr else None,
                  seconds=time.perf_counter()-started, physics=counters,
                  torch_version=str(torch.__version__), numpy_version=np.__version__,
                  trace_sha256=None if a.no_trace else hashlib.sha256((folder/"trace.csv").read_bytes()).hexdigest())
    tmp = folder / "policy.tmp"
    torch.save(ctrl.agent.net.state_dict(), tmp)
    result["policy_sha256"] = hashlib.sha256(tmp.read_bytes()).hexdigest()
    tmp.replace(folder / "policy.pt")
    tmp = folder / "summary.tmp"
    tmp.write_text(json.dumps(result, indent=2, allow_nan=False)+"\n")
    tmp.replace(folder / "summary.json")
    if version:
        return result
    print(f"{name}: {result['throughput']} theory={cap:g} updates={ctrl.agent.updates} "
          f"collisions={counters['collisions']} elapsed={result['seconds']:.2f}s", flush=True)
    if not a.no_trace:
        from algo.plot import plot_run
        plot_run(folder, result, targets)
    return result


if __name__ == "__main__":
    torch.set_num_threads(1)
    torch.set_num_interop_threads(1)
    run(parse_args())
