"""Independent Fig. 8 PHY controls. Never used for training or replay."""
from argparse import Namespace
from concurrent.futures import ProcessPoolExecutor
import csv
from statistics import mean

from run_fig5_fig8 import options, tasks
from train import DELAYS, PRE, stations
from env.ns3_env import Ns3Env


def control(job):
    panel, config, _, version = job
    a = Namespace(**config)
    nodes = stations(a)
    d1, d2, d3 = DELAYS[a.delay_group - 1]
    # For 8a only, predict TDMA occupancy at the AP for each of ten DR phases.
    # 8b's fixed optimal action is silence because 0.54 > 0.28.
    def vacant(t):
        for node, delay in zip(nodes[1:], (d2, d3)):
            if (PRE + t + d1 - delay - node.offset) % node.frame_len < node.x_slots:
                return False
        return True

    actions = [int(panel == "8a" and vacant(t)) for t in range(10)]
    assert sum(actions) == (5 if panel == "8a" else 0)
    with Ns3Env(nodes, channel_mode=0, range_m=a.range_m) as env:
        env.reset(seed=a.seed)
        for _ in range(PRE):
            env.step(0)
        start = env.stats()
        before = env.node_stats()
        for i in range(a.slots):
            if i == a.slots - 2000:
                tail = env.stats()
            env.step(actions[i % 10])
        end = env.stats()
        after = env.node_stats()
    assert end["ap_sinr_drops"] == start["ap_sinr_drops"]
    total = (end["ack_tx"] - tail["ack_tx"]) / 2000
    all_total = (end["ack_tx"] - start["ack_tx"]) / a.slots
    if panel == "8a":
        assert end["ap_collisions"] == start["ap_collisions"]
        # The DR was silent during pre-roll. Only those first d1 slots
        # that would require a DR packet launched before t=0 are empty.
        missing = sum(actions[-d1:])
        assert end["ack_tx"] - start["ack_tx"] == a.slots - missing
        assert total == (all_total if a.slots == 2000 else 1)
    else:
        assert before[1]["tx"] == after[1]["tx"]
    return dict(panel=panel, group=a.delay_group, delays=f"{d1}/{d2}/{d3}", seed=a.seed,
                slots=a.slots, control="complement" if panel=="8a" else "silent",
                total=total, all_total=all_total, n2_tx=after[2]["tx"] - before[2]["tx"],
                n3_tx=after[3]["tx"] - before[3]["tx"], version=version[:12])


if __name__ == "__main__":
    args = options()
    out, jobs = tasks(args.quick, args.seeds)
    jobs = [j for j in jobs if j[0].startswith("8") and j[1]["channel_mode"]=="dual"]
    with ProcessPoolExecutor(max_workers=min(len(jobs), args.jobs)) as pool:
        rows = list(pool.map(control, jobs))
    out.mkdir(exist_ok=True, parents=True)
    with (out / "fig8_controls.csv").open("w", newline="") as stream:
        writer = csv.DictWriter(stream, fieldnames=list(rows[0]))
        writer.writeheader()
        writer.writerows(rows)
    for panel in ("8a","8b"):
        for g in range(1,5):
            data = [r for r in rows if r["panel"]==panel and r["group"]==g]
            print(panel, g, data[0]["control"], "tail", mean(r["total"] for r in data),
                  "all", mean(r["all_total"] for r in data))
