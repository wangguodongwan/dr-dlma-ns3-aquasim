"""Full-stack Fig. 5/8 grid. One ns-3 simulator per Linux worker, resume by artifact hash."""
import argparse
from concurrent.futures import ProcessPoolExecutor, as_completed
import hashlib
import json
import multiprocessing as mp
import os
from pathlib import Path
import sys
import time

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT))
for key in ("OMP_NUM_THREADS", "OPENBLAS_NUM_THREADS", "MKL_NUM_THREADS"):
    os.environ[key] = "1"


def points():
    # Two Fig. 5c sweeps as in the reference. Use tenths to avoid float keys.
    for x in range(11):
        yield "5a", x, 0, 0, x in (2, 5, 9)
    for q in range(11):
        yield "5b", 0, q, 0, q in (3, 5)
    for q in range(1, 10, 2):
        yield "5c1", 2, q, 0, q in (3, 5)
    for x in range(1, 10, 2):
        yield "5c2", x, 1, 0, x == 5
    for g in range(1, 5):
        yield "8a", 5, 0, g, g == 1
        yield "8b", 0, 0, g, g == 1


def fingerprint():
    digest = hashlib.sha256()
    for path in ("train.py", "algo/model.py", "algo/policy.py", "env/ns3_env.py",
                 "sim/dr_dlma_sim.cc", "sim/dr_dlma_sim.h", "build/libdr_dlma_sim.so",
                 "../../build/lib/libns3.46.1-aqua-sim-tg-optimized.so"):
        digest.update((ROOT / path).read_bytes())
    return digest.hexdigest()


def tasks(quick, seeds):
    out = ROOT / "results"
    if quick:
        out /= "quick"
    slots = 2000 if quick else 50000
    version = fingerprint()
    jobs = []
    for panel, x, q, group, both in points():
        for mode in (("dual", "single") if both else ("dual",)):
            for seed in seeds:
                args = dict(scenario="fig" + panel[:2], used=x, aloha_q=q/10,
                            delay_group=group or 1, channel_mode=mode, slots=slots,
                            seed=seed, no_trace=True, range_m=22000)
                key = f"{panel}_x{x}_q{q}_g{group}_{mode}_s{seed}"
                folder = out / "sweep" / version[:12] / key
                jobs.append((panel, args, folder, version))
    return out, jobs


def load_valid(job):
    panel, cfg, folder, version = job
    try:
        data = json.loads((folder / "summary.json").read_text())
        if (data["version"] == version and all(data[k] == v for k, v in cfg.items())
                and hashlib.sha256((folder / "policy.pt").read_bytes()).hexdigest()
                    == data["policy_sha256"]):
            return data
    except (OSError, ValueError, KeyError, TypeError):
        pass
    return None


def execute(job):
    from train import run
    panel, cfg, folder, version = job
    result = run(argparse.Namespace(**cfg), folder=folder, version=version)
    return folder.name, result["throughput"]["total"], result["updates"], result["seconds"]


def options():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--quick", action="store_true", help="2000 slots, seed 42, separate results/quick")
    p.add_argument("--seeds", nargs="+", type=int)
    p.add_argument("--jobs", type=int, default=min(12, os.cpu_count() or 1))
    a = p.parse_args()
    if not a.seeds:
        a.seeds = [42] if a.quick else [42, 43, 44]
    if a.jobs <= 0 or len(set(a.seeds)) != len(a.seeds) or any(not 0 <= s < 2**32 for s in a.seeds):
        p.error("Use positive jobs and distinct unsigned seeds")
    return a


def main():
    if not __debug__:
        raise RuntimeError("Enable assertions for the sweep")
    a = options()
    out, jobs = tasks(a.quick, a.seeds)
    out.mkdir(exist_ok=True, parents=True)
    todo = [j for j in jobs if not load_valid(j)]
    # Scatter long and short jobs across workers. Randomness is per-run.
    import random
    random.Random(8).shuffle(todo)
    print(f"seeds={a.seeds} slots={jobs[0][1]['slots']} total={len(jobs)} pending={len(todo)} "
          f"workers={a.jobs} version={jobs[0][-1][:12]}", flush=True)
    start = time.monotonic()
    if todo:
        import train
        train.torch.set_num_threads(1)
        train.torch.set_num_interop_threads(1)
        with ProcessPoolExecutor(max_workers=min(a.jobs, len(todo)),
                                 mp_context=mp.get_context("fork")) as pool:
            futures = {pool.submit(execute, job): job for job in todo}
            for i, f in enumerate(as_completed(futures), len(jobs) - len(todo) + 1):
                try:
                    name, total, updates, seconds = f.result()
                except Exception:
                    print("FAILED", futures[f][2].name, flush=True)
                    for future in futures:
                        future.cancel()
                    raise
                print(f"{i:3d}/{len(jobs)} {time.monotonic()-start:6.1f}s {name} "
                      f"T={total:.4f} updates={updates} worker={seconds:.1f}s", flush=True)
    from plot_fig5_fig8 import report
    report(out, jobs)
    print(f"COMPLETE {len(jobs)} runs in {time.monotonic()-start:.1f}s", flush=True)


if __name__ == "__main__":
    main()
