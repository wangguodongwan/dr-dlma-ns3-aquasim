"""Run matched Fig. 6, 7, 9, 10 tasks inside the ns3user container."""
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
sys.path.insert(0,str(ROOT))
for k in ("OMP_NUM_THREADS","MKL_NUM_THREADS","OPENBLAS_NUM_THREADS"):
    os.environ[k] = "1"


def parse():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--quick",action="store_true")
    p.add_argument("--seeds",nargs="+",type=int)
    p.add_argument("--jobs",type=int,default=12)
    p.add_argument("--no-trace",action="store_true",default=True)
    p.add_argument("--trace",action="store_false",dest="no_trace")
    a = p.parse_args()
    if not a.seeds:
        a.seeds = [42] if a.quick else [42,43,44]
    if a.jobs < 1 or len(set(a.seeds))!=len(a.seeds) or any(not 0<s<4294944443 for s in a.seeds):
        p.error("Require distinct positive seeds and workers")
    return a


def sha(file):
    return hashlib.sha256(file.read_bytes()).hexdigest()


def grid(a):
    src = ["algo/model.py","algo/policy.py","algo/distributed.py","env/ns3_env.py",
           "experiments/full_stack.py","experiments/scenes.py","experiments/run_final.py",
           "sim/sfama.cc","build/sfama","build/libdr_dlma_sim.so",
           "../../build/lib/libns3.46.1-aqua-sim-tg-optimized.so"]
    version = hashlib.sha256("".join(sha(ROOT/f) for f in src).encode()).hexdigest()
    out = ROOT/"results"/("final_quick" if a.quick else "final")
    if not a.no_trace:
        out /= "traced"
    jobs = []
    for fig in ("6","7","9a","9b","9c"):
        methods = {"6":["nimble"],"7":["nimble","sfama"]}.get(fig,["nimble","continuous"])
        for method in methods:
            for mode in ("dual","single"):
                for seed in a.seeds:
                    job = dict(fig=fig, method=method, mode=mode, seed=seed, quick=a.quick,
                               slots=3000 if a.quick else 50000, no_trace=a.no_trace, version=version)
                    folder = out/version[:12]/f"fig{fig}_{mode}_{method}_s{seed}"
                    jobs.append((job,folder))
    return out,jobs


def valid(task):
    job,folder = task
    try:
        data = json.loads((folder/"summary.json").read_text())
        if any(data[k]!=v for k,v in job.items()) or data["total"]<=0:
            return None
        if job["method"]!="sfama":
            if job["no_trace"] and ((folder/"trace.csv").exists() or not data["no_trace"]):
                return None
            if sha(folder/"policy.pt")!=data["policy_sha256"]:
                return None
            if not job["no_trace"] and sha(folder/"trace.csv")!=data["trace_sha256"]:
                return None
        return data
    except (OSError,KeyError,ValueError,TypeError):
        return None


def execute(task):
    from full_stack import learn, sfama
    job,folder = task
    folder.mkdir(exist_ok=True,parents=True)
    start = time.monotonic()
    if job["method"]=="sfama":
        r = sfama(job)
    else:
        r = learn(job,folder)
        r["policy_sha256"] = sha(folder/"policy.pt")
        if not job["no_trace"]:
            r["trace_sha256"] = sha(folder/"trace.csv")
    r["seconds"] = round(time.monotonic()-start,3)
    tmp = folder/"summary.tmp"
    tmp.write_text(json.dumps(r,indent=2,allow_nan=False)+"\n")
    tmp.replace(folder/"summary.json")
    return f"{folder.name} T={r['total']:.5f} updates={r['updates']} probes={len(r.get('probes',[]))} wall={r['seconds']}"


def main():
    if not __debug__:
        raise RuntimeError("Need assertions enabled")
    args = parse()
    out,jobs = grid(args)
    out.mkdir(exist_ok=True,parents=True)
    todo = [task for task in jobs if not valid(task)]
    print(f"version={jobs[0][0]['version'][:12]} jobs={len(jobs)} pending={len(todo)} workers={args.jobs}")
    start = time.monotonic()
    if todo:
        import full_stack
        full_stack.torch.set_num_threads(1)
        full_stack.torch.set_num_interop_threads(1)
        with ProcessPoolExecutor(max_workers=min(args.jobs,len(todo)),mp_context=mp.get_context("fork")) as pool:
            futures = {pool.submit(execute,task):task for task in todo}
            for i,f in enumerate(as_completed(futures),len(jobs)-len(todo)+1):
                try:
                    print(f"{i}/{len(jobs)} {time.monotonic()-start:.1f}s",f.result(),flush=True)
                except Exception:
                    print("FAILED",futures[f][1],flush=True)
                    for future in futures:
                        future.cancel()
                    raise
    data = [valid(task) for task in jobs]
    assert all(data)
    (out/"manifest.json").write_text(json.dumps([str(folder.relative_to(out)) for j,folder in jobs],indent=2))
    print(f"COMPLETE {len(data)} verified runs in {time.monotonic()-start:.1f}s")


if __name__=="__main__":
    main()
