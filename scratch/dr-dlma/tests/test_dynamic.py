"""Extra integration checks beyond the five acceptance cases."""
from pathlib import Path
import sys

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from env.ns3_env import Ns3Env, Station
from gymnasium.utils.env_checker import check_env


def test_gym():
    with Ns3Env() as e:
        check_env(e, skip_render_check=True)
    print("PASS Gymnasium check_env")


def test_channels():
    nodes = [Station("dr", (7500, 0, 0)), Station("tdma", (4500, 0, 0))]
    for mode in (0, 1):
        with Ns3Env(nodes, channel_mode=mode) as e:
            e.reset()
            e.set_tdma_mask(2, 1)
            e.step(0)
            e.set_tdma_mask(2, 0)
            e.step(0)
            _, _, _, _, info = e.step(0)
            assert bool(info["sinr_valid"][0]) == bool(mode)
            assert e.stats()["phy_rx"] == mode
            for _ in range(9):
                e.step(0)
            assert e.stats()["data_tx"] == 1 and e.stats()["ack_tx"] == 1
            e.set_tdma_mask(2, 1 << 2)
            e.step(0)
            assert e.stats()["data_tx"] == 2
    print("PASS mode 0 isolated / mode 1 overhearing; runtime TDMA mask changes")


def test_half_duplex():
    # The TDMA packet reaches DR at t=2. DR starts a DATA at that exact
    # boundary or 1 ms before reception, depending on the configured range.
    for mode in (0, 1):
        with Ns3Env([Station("dr", (7500, 0, 0)),
                     Station("tdma", (4498.5, 0, 0), slot_mask=1)], channel_mode=mode) as e:
            e.reset()
            for a in (0, 0, 1):
                e.step(a)
            assert e.stats()["collisions"] == mode
            assert e.stats()["ap_collisions"] == 0
    print("PASS shared-channel half-duplex collision at DR, absent on dual channel")


def test_near_far():
    # Near DATA arrives at 7.99, far DATA at 8.00. Both last 50 ms.
    nodes = [Station("dr", (2985, 0, 0)), Station("tdma", (-12000, 0, 0), slot_mask=1)]
    for mode in (0, 1):
        with Ns3Env(nodes, channel_mode=mode) as e:
            e.reset()
            for k in range(9):
                e.step(int(k == 6))
            s = e.stats()
            assert s["data_tx"] == 2 and s["ap_collisions"] == 2 - mode, s
            assert s["ack_tx"] == s["ap_data_rx"] == mode, s
    with Ns3Env([Station("dr", (7500, 0, 0))], noise_db=85) as e:
        e.reset()
        for k in range(6):
            e.step(int(k == 0))
        s = e.stats()
        assert s["ap_sinr_drops"] == 1 and s["ap_collisions"] == s["ack_tx"] == 0
    print("PASS near/far: dual drops both, single captures near; dual singleton BER rejection")


def test_ranging():
    nodes = [Station("dr", (7500, 0, 0)), Station("dr", (3000, 0, 0)),
             Station("aloha", (-12000, 0, 0), q=1, active=False)]
    with Ns3Env(nodes) as e:
        e.reset(seed=5)
        e.set_node_position(1, 12000, 0, 0)
        assert e.measure_delay_slots(0) == 8
        s = e.stats()
        assert s["beacons"] == s["beacon_rx"] == 1 and s["slots"] == 9
        assert s["data_tx"] == s["ack_tx"] == 0
        for k in range(17):
            obs, _, _, _, info = e.step([int(k == 0), 0])
            assert info["slot"] == k + 9
            assert obs.tolist() == [1 if k == 16 else -2, 2 if k == 10 else -2]
        assert e.stats()["ap_last_sinr_db"] > 6.8
        e.set_node_active(3, True)
        e.set_node_active(1, False)
        e.step([1, 0])
        e.set_node_active(3, False)
        e.step([1, 0])
        assert e.stats()["data_tx"] == 2
    print("PASS 2 DR + ALOHA, movement, acoustic beacon D=8, delayed ACK, dynamic Active")


if __name__ == "__main__":
    if not __debug__:
        raise RuntimeError("Assertions must be enabled")
    for test in (test_gym, test_channels, test_half_duplex, test_near_far, test_ranging):
        test()
