"""Run with /home/ns3user/dqn-venv/bin/python -B tests/test_phy_stack.py."""
from pathlib import Path
import math
import sys
from time import perf_counter

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from env.ns3_env import Ns3Env, Station, gym


def topology(x):
    return [Station("dr", (7500, 0, 0)), Station("tdma", (-12000, 0, 0), x_slots=x)]


def advance(e, k, action):
    obs, reward, terminated, truncated, info = e.step([action])
    assert info["slot"] == k and not terminated and not truncated and reward == 0
    assert len(obs) == 1 and obs[0] in (-2, -1, 1, 2)
    assert info["energy_j"][0] >= 0
    return int(obs[0]), info["ack_target"][0], float(info["sinr_db"][0])


def test_lag():
    with Ns3Env(topology(0)) as e:
        e.reset(seed=7)
        history = []
        for k in range(17):
            ob, target, sinr = advance(e, k, int(k == 0))
            s = e.stats()
            assert s["slots"] == k + 1 and s["time_s"] == k + 1
            assert s["data_tx"] == 1 and s["ap_data_rx"] == int(k >= 5)
            assert s["ack_tx"] == int(k >= 5)
            assert target == (1 if k == 10 else -1)
            assert ob == (1 if k == 10 else -2)
            history.append(ob)
            if k == 10:
                assert math.isfinite(sinr) and sinr > 6.8 and s["ack_rx"] == 1
                ack_sinr = sinr
        assert s["collisions"] == s["sinr_drops"] == 0 and s["phy_tx"] == 2
        assert s["energy_j"] > 0 and s["ack_rx"] == 2  # DR and TDMA both hear the broadcast
        print(f"[1/5 PASS] D=5: DATA@0 AP_decode/ACK_TX@5 DR_ACK@10 target=1 "
              f"SINR={ack_sinr:.3f} dB obs[0:11]={history[:11]}")


def test_collision():
    with Ns3Env(topology(10)) as e:
        e.reset(seed=7)
        # DR arrivals start at 5, TDMA at 8. The first 3 DR packets are uncontested.
        for k in range(63):
            ob, target, _ = advance(e, k, 1)
            assert ob == (-2 if k < 10 else 1 if k < 13 else -1), (k, ob)
            assert target == (1 if 10 <= k < 13 else -1)
            s = e.stats()
            if k >= 8:
                assert s["ap_collisions"] == 2 * (k - 7)
                assert s["ap_sinr_drops"] == 0
                assert s["ack_tx"] == s["ap_data_rx"] == 3
        assert s["data_tx"] == 126 and s["phy_tx"] == 129
        print(f"[2/5 PASS] X=10: AP collisions={s['ap_collisions']} "
              f"AP SINR drops={s['ap_sinr_drops']} initial ACKs=3 "
              f"obs[13:63]=-1 x50, no DR ACK")


def test_gap():
    with Ns3Env(topology(9)) as e:
        e.reset(seed=7)
        # TDMA frees phase 9. It reaches the AP at phase (9+8)%10=7.
        phase = (9 + 8 - 5) % 10
        for k in range(12):
            ob, target, _ = advance(e, k, int(k % 10 == phase))
            assert (ob, target) == (-2, -1)
        start = e.stats()
        window = []
        for k in range(12, 112):
            ob, target, sinr = advance(e, k, int(k % 10 == phase))
            own = k % 10 == phase
            assert (ob, target) == ((1, 1) if own else (2, 2)), (k, ob, target)
            assert sinr > 6.8
            window.append(ob)
        s = e.stats()
        assert window.count(1) == 10 and window.count(2) == 90
        assert s["ap_collisions"] == s["ap_sinr_drops"] == 0
        assert s["ap_data_rx"] - start["ap_data_rx"] == 100
        throughput = (s["ack_tx"] - start["ack_tx"]) / (s["slots"] - start["slots"])
        assert throughput == 1.0
        # AP slot 111 is occupied by the 12 km TDMA station.
        assert s["last_ack_target"] == 2 and s["ap_last_sinr_db"] > 6.8
        print(f"[3/5 PASS] X=9: DR phase={phase}, feedback slots 12..111 "
              f"+1={window.count(1)} +2={window.count(2)} "
              f"AP ACK throughput={throughput:.3f} pkt/slot, "
              f"12 km uplink SINR={s['ap_last_sinr_db']:.3f} dB")


def test_resets():
    with Ns3Env(topology(9)) as e:
        runs = []
        for _ in range(3):
            obs, info = e.reset(seed=7)
            initial = e.stats()
            assert list(obs) == [-2] and info["addresses"] == (1, 2, 3)
            assert info["time_s"] == initial["slots"] == initial["energy_j"] == 0
            assert initial["phy_tx"] == initial["phy_rx"] == initial["ack_tx"] == 0
            assert initial["last_ack_target"] == -1
            steps = []
            for k in range(37):
                ob, target, sinr = advance(e, k, int(k % 10 == 2))
                steps.append((ob, target, None if math.isnan(sinr) else sinr))
            runs.append((info, steps, e.stats()))
        assert runs[0] == runs[1] == runs[2]
        assert runs[0][1][12][:2] == (1, 1)
        print(f"[4/5 PASS] 3 resets: addresses={info['addresses']} initial t=0 "
              f"37-step observations, ACKs, SINRs and final stats identical; "
              f"energy={e.stats()['energy_j']:.6f} J")


def test_speed():
    with Ns3Env(topology(0)) as e:
        e.reset(seed=7)
        n = 5000
        start = perf_counter()
        for _ in range(n):
            obs, _, _, _, info = e.step([0])
        elapsed = perf_counter() - start
        s = e.stats()
        assert elapsed > 0 and s["slots"] == s["time_s"] == n
        assert s["phy_tx"] == s["phy_rx"] == 0 and s["energy_j"] > 0
        assert obs[0] == -2 and info["slot"] == n - 1
        print(f"[5/5 PASS] {n} idle Gym steps: wall={elapsed:.6f} s, "
              f"{n/elapsed:.0f} slots/s, sim={s['time_s']:.0f} s, PHY_TX=0")


if __name__ == "__main__":
    if not __debug__:
        raise RuntimeError("Assertions must be enabled")
    print(f"Python {sys.version.split()[0]} | Gymnasium {gym.__version__} | ns-3.46.1 optimized")
    print("DrDlmaPhyCmn MODE=2 | preTime=0.05 s | slot=1 s | dual channel | "
          "8 kHz | 80 W | range=15000 m | noise=65 dB")
    for test in (test_lag, test_collision, test_gap, test_resets, test_speed):
        test()
    print("PASS: 5/5")
