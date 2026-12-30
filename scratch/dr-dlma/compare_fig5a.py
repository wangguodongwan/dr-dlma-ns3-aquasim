"""Recompute AP throughput, collision slots and half-duplex suppression from Fig. 5a traces."""
import argparse
import csv
import hashlib
import json
from pathlib import Path

import numpy as np
import torch

from algo.model import QNet
from algo.plot import plt, rolling, StrMethodFormatter

ROOT = Path(__file__).resolve().parent / "results"


def audit(folder):
    s = json.loads((folder / "summary.json").read_text())
    f = folder / "trace.csv"
    assert hashlib.sha256(f.read_bytes()).hexdigest() == s["trace_sha256"]
    net = QNet()
    net.load_state_dict(torch.load(folder / "policy.pt", weights_only=True, map_location="cpu"))
    assert all(torch.isfinite(p).all() for p in net.parameters())
    fields = ("slot", "action", "obs", "blocked_for_feedback", "ap_ack_target", "phy_tx",
              "collisions", "ap_collisions", "sinr_drops", "updated")
    with f.open() as stream:
        a = np.array([[int(row[k]) for k in fields] for row in csv.DictReader(stream)])
    t, action, obs, blocked, target, tx, coll, ap_col, drops, updates = a.T
    n, lag, x, mode = s["slots"], s["lag"], s["used"], s["channel_mode"]
    assert np.array_equal(t, np.arange(n)) and updates.sum() == s["updates"]
    assert coll.sum() == s["physics"]["collisions"] and drops.sum() == s["physics"]["sinr_drops"]
    ack = target > 0
    assert ack.sum() == s["physics"]["ack_tx"]
    w = s["window"]
    for k, arr in (("total", ack), ("dr", target == 1), ("tdma", target == 2)):
        assert arr[-w:].mean() == s["throughput"][k]
    # Every 5a TX is an AP ACK, a DR DATA, or a TDMA DATA. The bridge tells
    # us whether DR actually sent, ten slots later. Exclude unobserved suffix.
    dr = (abs(obs[lag:]) == 1).astype(int)
    td = (tx - ack)[:-lag] - dr
    sched = (t[:-lag] % 10 >= 10-x).astype(int)
    assert np.all((td >= 0) & (td <= sched))
    assert np.array_equal(action[:-lag] - dr, blocked[lag:])
    if mode == "single":
        # Under this geometry peer packets arrive exactly 13 slots later.
        assert np.array_equal((sched-td)[13:], sched[13:] * dr[:-13])
        assert np.array_equal(blocked[lag+13:], action[13:-lag] * td[:-13])
    else:
        assert np.array_equal(td, sched) and blocked.sum() == 0
    result = dict(x=x, mode=mode, **s["throughput"], theory=s["theory"],
                  all_total=s["all_slots"]["total"], last_10000=s["last_10000"]["total"],
                  collisions=int(coll.sum()), sinr_drops=int(drops.sum()),
                  ap_overlap_slots=int(np.count_nonzero(ap_col)), updates=s["updates"],
                  ap_mean_sinr_db=s["ap_mean_sinr_db"], seconds=s["seconds"],
                  aligned_slots=len(td), dr_blocked=int(blocked.sum()),
                  tdma_scheduled=int(sched.sum()), tdma_sent=int(td.sum()),
                  tdma_blocked=int((sched-td).sum()))
    print(folder.name, result)
    return result, rolling(ack, w)


def main():
    p = argparse.ArgumentParser()
    p.add_argument("--seed", type=int, default=42)
    p.add_argument("--slots", type=int, default=50000)
    a = p.parse_args()
    fig, axes = plt.subplots(2, 2, figsize=(12, 6.6), width_ratios=[2.5, 1], layout="constrained")
    rows = []
    for j, x in enumerate((9, 2)):
        ax, bar = axes[j]
        for i, mode in enumerate(("dual", "single")):
            folder = ROOT / f"fig5a_x{x}_q0_{mode}_s{a.seed}_n{a.slots}"
            row, curve = audit(folder)
            rows.append(row)
            ax.plot(np.arange(a.slots-len(curve)+1, a.slots+1), curve,
                    color=["#163d76", "#cc542e"][i], lw=1.5, label=mode)
            left = 0
            for role, color in (("dr", "#087e77"), ("tdma", "#6a73a8")):
                v = row[role]
                bar.barh(1-i, v, height=.48, left=left, color=color, label=role.upper() if not i else "")
                if v > .08:
                    label = f"{100*v:g}%" if v < .15 else f"{100*v:.2f}%"
                    bar.text(left + v/2, 1-i, label, color="white", weight="bold",
                             ha="center", va="center", fontsize=7 if v < .15 else 9)
                left += v
        for panel in (ax, bar):
            panel.spines[["right", "top", "left", "bottom"]].set_visible(False)
            panel.tick_params(length=0, pad=5, colors="#455973")
        ax.set_title(f"X = {x}    |    Total throughput, 2,000-slot moving average",
                     loc="left", fontsize=12, weight="bold")
        ax.set_xlim(0, a.slots)
        ax.set_ylim(min(.84, ax.get_ylim()[0]-.02), 1.025)
        ax.set_yticks([.85, .90, .95, 1.0])
        ax.xaxis.set_major_formatter(StrMethodFormatter("{x:,.0f}"))
        ax.grid(axis="y", color="#dce3ec", lw=.6)
        ax.axhline(1, ls="--", color="#67738c", label="ideal bound", lw=.8)
        ax.set_ylabel("Packets / slot")
        bar.set_title("Final 2,000 slots", weight="bold", fontsize=12)
        bar.set_xlim(0, 1)
        bar.set_yticks([0, 1], ["single", "dual"])
        bar.set_ylim(-.6, 1.6)
        bar.set_xticks([0, .5, 1], ["0", "0.5", "1"])
    axes[1, 0].set_xlabel("Training slot")
    for ax in axes[1]:
        ax.legend(loc="upper center", bbox_to_anchor=(.5, -.22), ncol=3, frameon=False)
    fig.suptitle(f"Fig. 5(a)    /    Aqua-Sim     ·     seed {a.seed}", weight="bold", fontsize=15)
    fig.savefig(ROOT / "fig5a_comparison.png", dpi=150)
    with (ROOT / "fig5a_comparison.csv").open("w", newline="") as out:
        writer = csv.DictWriter(out, fieldnames=list(rows[0]))
        writer.writeheader()
        writer.writerows(rows)


if __name__ == "__main__":
    main()
