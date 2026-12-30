"""Read-only cross-check of the completed sweep and optional fixed-policy controls."""
import csv
import json
import math
from pathlib import Path
import sys

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "experiments"))
from run_fig5_fig8 import load_valid, options, tasks


def read_csv(path):
    with path.open() as stream:
        return list(csv.DictReader(stream))


def check(quick, seeds):
    out, jobs = tasks(quick, seeds)
    assert len(jobs) == 50 * len(seeds)
    assert len({j[2] for j in jobs}) == len(jobs)
    manifest = json.loads((out / "manifest.json").read_text())
    assert manifest["jobs"] == len(jobs) and manifest["fingerprint"] == jobs[0][-1]
    controls = {}
    path = out / "fig8_controls.csv"
    if path.exists():
        for row in read_csv(path):
            if row["version"] == jobs[0][-1][:12]:
                controls[row["panel"], int(row["group"]), int(row["seed"])] = row
    checked = 0
    size = 0
    for job in jobs:
        panel, args, folder, version = job
        s = load_valid(job)
        assert s and s["no_trace"] and s["trace_sha256"] is None, folder
        assert {f.name for f in folder.iterdir()} == {"policy.pt", "summary.json"}, folder
        size += sum(f.stat().st_size for f in folder.iterdir())
        assert s["lag"] == 2*s["delays"][0]
        nodes = s["node_stats"]
        p = s["physics"]
        assert nodes[0]["tx"] == p["ack_tx"] and nodes[0]["rx"] == p["ap_data_rx"]
        assert all(n["energy_j"] >= 0 for n in nodes)
        assert math.isclose(sum(n["energy_j"] for n in nodes), p["energy_j"], abs_tol=1e-6)
        for key, good in [("", "phy_rx"), ("ap_", "ap_data_rx")]:
            count = p[key+"collisions"]
            total = p[good] + count + p[key+"sinr_drops"]
            assert p[key+"collision_rate"] == count / total
        if args["channel_mode"] == "dual":
            assert p["ap_collisions"] == p["collisions"] and s["dr_blocked_aligned"] == 0
            assert p["sinr_drops"] == 0, folder
            for n, delay in zip(nodes[1:], s["delays"]):
                if n["throughput"] > 0 or panel.startswith("8"):
                    assert math.isclose(n["delay_s"], delay, abs_tol=1e-8)
            control = controls.get((panel, args["delay_group"], args["seed"]))
            if control:
                for i in (2, 3):
                    assert int(control[f"n{i}_tx"]) == nodes[i]["tx"], folder
                checked += 1
    for fig, count in (("5", 40), ("8", 10)):
        assert len(read_csv(out / f"fig{fig}_seeds.csv")) == count * len(seeds)
        summary = read_csv(out / f"fig{fig}_summary.csv")
        assert len(summary) == count
        for row in summary:
            avg = sum(float(row[f"seed_{seed}"]) for seed in seeds) / len(seeds)
            assert abs(avg - float(row["total"])) < 1e-7
            assert abs(avg - float(row["theory"]) - float(row["error"])) < 1e-7
    assert len(read_csv(out / "dual_single.csv")) == 10
    for name in ("fig5", "fig8", "dual_single"):
        with (out / (name+".png")).open("rb") as stream:
            assert stream.read(8) == bytes.fromhex("89504e470d0a1a0a")
    print(f"PASS {len(jobs)} policies + summaries ({size/2**20:.2f} MiB), no traces")
    print(f"PASS PHY counters, delays, energies, {checked} matched Fig. 8 controls")
    print("PASS 50 points, 10 pairs, seed means, errors, 3 PNGs")


if __name__ == "__main__":
    if not __debug__:
        raise RuntimeError("Run without -O")
    args = options()
    check(args.quick, args.seeds)
