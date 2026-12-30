"""Fig. 6, 7, 9, 10 measurements. AP traces are for evaluation only."""
from dataclasses import asdict
from contextlib import nullcontext
import csv
import json
import math
import subprocess
from pathlib import Path

import numpy as np
import torch

from algo.distributed import LocalAgent
from algo.model import Config
from env.ns3_env import Ns3Env
from scenes import scene

ROOT = Path(__file__).resolve().parents[1]


def jain(counts):
    denom = len(counts)*sum(int(c)**2 for c in counts)
    return int(sum(counts))**2 / denom if denom else None


def sfama(job):
    p = subprocess.run([ROOT/"build/sfama", str(job["seed"]), str(job["slots"]),
                        str(int(job["mode"]=="single"))], capture_output=True, text=True)
    if p.returncode:
        raise RuntimeError((p.returncode, p.stdout, p.stderr))
    s = json.loads(p.stdout.strip().splitlines()[-1])
    counts = s["success"]
    assert all(s["tx"]) and all(s["rx"]) and sum(counts) <= s["tx"][3]
    assert 0 <= sum(counts)-s["delivered"] <= 1
    assert abs(s["sfama_slot_s"]-s["ctrl_s"]-22000/1500-.01) < 1e-8
    return dict(**job, **s, total=sum(counts)/job["slots"], jain=jain(counts),
                energy_j=sum(s["energy"]), updates=0)


def throughput(targets, nodes):
    counts = np.bincount(targets, minlength=len(nodes)+1)[1:]
    roles = np.array([n.role for n in nodes])
    assert len(counts) == len(nodes)
    return dict(total=float(counts.sum()/len(targets)),
                **{r: float(counts[roles==r].sum()/len(targets)) for r in ("dr","tdma","aloha")},
                jain=jain(counts[roles=="dr"]), jain_all=jain(counts), success=counts.tolist())


def learn(job, folder):
    n = job["slots"]
    nodes, delays, changes = scene(job["fig"], n)
    cfg = Config(window=150 if job["quick"] else 2000)
    agents = [LocalAgent(job["seed"]+1009*i, cfg, d, job["method"]=="continuous")
              for i,d in enumerate(delays)]
    assert len({id(a.agent.net) for a in agents}) == len(agents)
    assert len({id(a.replay) for a in agents}) == len(agents)
    ndr = len(agents)
    dynamic = bool(changes)
    targets = np.zeros(n, dtype=np.int32)
    updates = np.zeros(n+1, dtype=np.int64)
    energy = np.zeros(n+1)
    active = [x.active for x in nodes]
    probes, events = [], []
    pending = None
    due = None
    elapsed = 0
    original_rng = np.random.get_bit_generator()
    trace = nullcontext() if job["no_trace"] else (folder/"trace.tmp").open("w",newline="")
    try:
        with Ns3Env(nodes, channel_mode=int(job["mode"]=="single"), range_m=22000) as env, trace as f:
            env.reset(seed=job["seed"])
            if f:
                log = csv.writer(f)
                log.writerow(["slot","actions","observations","ack_target","updates","energy_j"])
            t = 0
            prev = env.stats()
            while t < n:
                if t in changes:
                    kind, i, *args = changes[t]
                    if kind == "position":
                        env.set_node_position(i,*args)
                        # A frozen agent only monitors rewards until u is crossed.
                        # An active learner needs a fresh D before learning.
                        if agents[0].control.active:
                            pending = "mobile_training"
                        else:
                            due = t + cfg.window
                    elif kind == "mask":
                        env.set_tdma_mask(i,*args)
                    else:
                        env.set_node_active(i,*args)
                        active[i-1] = args[0]
                    events.append(dict(slot=t, change=changes[t], updates=int(updates[t])))
                if due == t and pending is None:
                    pending = "mobile_timeout"
                # Protect the beacon from in-flight packets. Charge all quiet
                # slots and energy to the same experiment, including AP ACKs.
                limit = min([k for k in changes if k>t] + [n])
                if pending and limit-t >= 36:
                    assert ndr == 1
                    begin = t
                    for i in range(1,len(nodes)+1):
                        env.set_node_active(i,False)
                    for _ in range(16):
                        env.step(0)
                        cur = env.stats()
                        if cur["ack_tx"] != prev["ack_tx"]:
                            targets[t] = cur["last_ack_target"]
                        energy[t+1] = cur["energy_j"]
                        updates[t+1] = updates[t]
                        prev = cur
                        t += 1
                    for i, enabled in enumerate(active,1):
                        env.set_node_active(i, enabled)
                    d = env.measure_delay_slots(0)
                    cur = env.stats()
                    assert cur["beacon_rx"] == prev["beacon_rx"]+1 and cur["ack_tx"] == prev["ack_tx"]
                    finish = cur["slots"]
                    assert t < finish <= limit
                    updates[t+1:finish+1] = updates[t]
                    # No epoch boundary falls inside the beacon transaction.
                    energy[finish] = cur["energy_j"]
                    probes.append(dict(slot=begin, end=finish, old=agents[0].lag//2, new=d, reason=pending))
                    elapsed += finish-begin
                    agents[0].reset_link(2*d)
                    t, prev, pending, due = finish, cur, None, None
                    if t == n:
                        break
                actions = [a.decide(t) for a in agents]
                obs, _, _, _, info = env.step(actions)
                assert info["slot"] == t
                for a, act, o in zip(agents,actions,obs):
                    event = a.feedback(t,act,o)
                    if dynamic and event == "resume":
                        pending = "nimble"
                cur = env.stats()
                if cur["ack_tx"] > prev["ack_tx"]:
                    assert cur["ack_tx"] == prev["ack_tx"]+1
                    targets[t] = cur["last_ack_target"]
                if not dynamic and job["mode"]=="dual":
                    for j,d in enumerate(delays):
                        if t>=d:
                            assert info["ack_target"][j] == (targets[t-d] or -1)
                updates[t+1] = sum(a.agent.updates for a in agents)
                energy[t+1] = cur["energy_j"]
                if f:
                    log.writerow((t,actions,obs.tolist(),targets[t],updates[t+1],energy[t+1]))
                t += 1
                prev = cur
            metrics = env.node_stats()
            stats = env.stats()
    finally:
        np.random.set_bit_generator(original_rng)
    assert stats["slots"] == stats["time_s"] == n
    assert stats["ack_tx"] == int((targets>0).sum())
    assert stats["beacon_rx"] == stats["beacons"] == len(probes)
    assert math.isclose(sum(x["energy_j"] for x in metrics), energy[n], abs_tol=1e-6)
    result = throughput(targets,nodes)
    assert result["total"] > 0 and all(a.agent.updates > 0 for a in agents)
    if job["fig"] == "7":
        # DATA starts on an integer tick. AP ACK starts on the half tick
        # following the measured uplink delay of this successful sender.
        latency = 0
        for i, count in enumerate(result["success"]):
            if count:
                measured = metrics[i+1]["last_uplink_delay_s"]
                assert abs(measured-delays[i]) < 1e-8
                latency += count*(measured+.5)
        result["delay"] = latency/sum(result["success"])
    edges = [0,*changes,n]
    epochs = []
    for x,y in zip(edges,edges[1:]):
        epochs.append(dict(start=x,end=y,updates=int(updates[y]-updates[x]),
                           energy_j=float(energy[y]-energy[x]),
                           tail=throughput(targets[y-cfg.window:y],nodes)["total"],
                           **throughput(targets[x:y],nodes)))
    width = 100 if job["quick"] else 500
    bins = [dict(start=x, total=float((targets[x:x+width]>0).mean()),
                 updates=int(updates[x+width])) for x in range(0,n,width)]
    models = [a.agent.net.state_dict() for a in agents]
    assert all(torch.isfinite(v).all() for model in models for v in model.values())
    torch.save(models, folder/"policy.tmp")
    (folder/"policy.tmp").replace(folder/"policy.pt")
    if not job["no_trace"]:
        (folder/"trace.tmp").replace(folder/"trace.csv")
    count = sum(x["rx"] for x in metrics[:1])
    return dict(**job, **result, nodes=[asdict(x) for x in nodes], config=cfg.metadata(),
                tail=throughput(targets[-cfg.window:],nodes), changes=events, probes=probes,
                ranging_slots=elapsed, pending_at_stop=pending, epochs=epochs, bins=bins,
                learners=[dict(seed=a.seed, initial_delay=d, final_delay=a.lag//2,
                               updates=a.agent.updates, blocked=a.blocked, events=a.events)
                          for a,d in zip(agents,delays)],
                updates=int(updates[n]), energy= [x["energy_j"] for x in metrics],
                energy_j=float(energy[n]), metrics=metrics, sinr=metrics[0]["sinr_sum_db"]/count,
                physics={k:v for k,v in stats.items() if k!="ap_last_sinr_db"})
