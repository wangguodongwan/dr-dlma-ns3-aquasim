"""Validate complete seed sets and derive tables without running a simulator."""
import csv
from collections import defaultdict
import json
from math import isclose
from statistics import mean, stdev

from run_final import grid, valid


def write(path, rows):
    keys = dict.fromkeys(k for row in rows for k in row)
    with path.open("w", newline="") as f:
        w = csv.DictWriter(f,fieldnames=list(keys))
        w.writeheader()
        for r in rows:
            w.writerow({k: round(v,9) if isinstance(v,float) else v for k,v in r.items()})


def check(r):
    n = r["slots"]
    assert isclose(sum(r["success"])/n, r["total"])
    assert all(e>0 for e in r["energy"]) and isclose(sum(r["energy"]),r["energy_j"])
    if r["method"] == "sfama":
        assert min(r["tx"]+r["rx"])>0 and r["delivered"]>0
        assert 0<=sum(r["success"])-r["delivered"]<=1
        assert isclose(r["ctrl_s"]+.01+22000/1500,r["sfama_slot_s"])
        assert r["rts_to_ack"]>r["delay"]>0
        return
    p=r["physics"]
    assert r["updates"]==sum(a["updates"] for a in r["learners"])
    assert p["ack_tx"]==sum(r["success"]) and p["slots"]==n
    assert p["beacon_rx"]==p["beacons"]==len(r["probes"])
    assert sum(e["updates"] for e in r["epochs"])==r["updates"]
    assert isclose(sum(e["energy_j"] for e in r["epochs"]),r["energy_j"])
    assert isclose(sum(e["total"]*(e["end"]-e["start"]) for e in r["epochs"]),p["ack_tx"])
    assert isclose(mean(e["total"] for e in r["bins"]),r["total"])
    assert len(set(a["seed"] for a in r["learners"])) == len(r["learners"])
    assert [a["initial_delay"] for a in r["learners"]]=={
        "6":[1,2,3,4,5],"7":[1,2,3,4],"9a":[5],"9b":[3],"9c":[4]}[r["fig"]]
    if r["mode"]=="dual":
        assert not p["sinr_drops"] and not sum(a["blocked"] for a in r["learners"])
    if r["fig"]=="9a":
        assert [x["new"] for x in r["probes"] if x["old"]!=x["new"]]==[6,7]
    if r["fig"]=="9b" and r["mode"]=="dual":
        assert r["metrics"][2]["tx"] == n*9//20 - sum(
            int((0x300 if i<n//2 else 0x3f8) & (1<<(i%10)) != 0)
            for b in r["probes"] for i in range(b["slot"],b["end"]))
    if r["fig"]=="9c":
        assert r["epochs"][0]["success"][3]==r["epochs"][1]["success"][3]==0
        assert r["epochs"][2]["success"][2]==0
    for a in r["learners"]:
        base = None
        for e in a["events"]:
            assert r["method"]!="continuous"
            if e["event"]=="pause":
                base=e["average"]
            else:
                assert base is not None and abs(e["average"]-base)>.05*base
                base=None
    if r["changes"]:
        resumes=sum(e["event"]=="resume" for e in r["learners"][0]["events"])
        assert resumes == sum(b["reason"]=="nimble" for b in r["probes"]) + int(r["pending_at_stop"]=="nimble")


def summarize(r):
    row = {k:r[k] for k in ("fig","mode","method","seed","slots","total","jain","energy_j",
                             "updates","sinr","seconds")}
    row.update(j_per_success=r["energy_j"]/sum(r["success"]),delay_s=r.get("delay"),
               tail=r.get("tail",{}).get("total"), jain_all=r.get("jain_all",r["jain"]))
    for i,e in enumerate(r["energy"]):
        row[f"energy_{i}_j"] = e
        if i:
            row[f"node_{i}"] = r["success"][i-1]/r["slots"]
    if r["method"]=="sfama":
        row.update(rts_to_ack_s=r["rts_to_ack"],delivered=r["delivered"])
        for direction in ("tx","rx"):
            row.update({f"{k}_{direction}":v for k,v in zip(["rts","cts","data","ack"],r[direction])})
    else:
        for k in ("dr","tdma","aloha"):
            row[k]=r[k]
            row["tail_"+k]=r["tail"][k]
        row.update(tail_jain=r["tail"]["jain"], tail_jain_all=r["tail"]["jain_all"],
                   ap_collisions=r["physics"]["ap_collisions"],probes=len(r["probes"]),
                   probe_slots=r["ranging_slots"],
                   resumes=sum(e["event"]=="resume" for a in r["learners"] for e in a["events"]))
    return row


def averages(rows, keys):
    grouped = defaultdict(list)
    for row in rows:
        grouped[tuple(row[k] for k in keys)].append(row)
    out=[]
    for group,data in grouped.items():
        row=dict(zip(keys, group), seeds=len(data))
        for k in data[0]:
            if k in keys or k=="seed":
                continue
            values=[r[k] for r in data if r[k] is not None]
            row[k]=mean(values) if values else None
            if k in ("total","updates","jain","saved","energy_j") and len(values)>1:
                row[k+"_sd"]=stdev(values)
        out.append(row)
    return out


def collect(a):
    out,jobs=grid(a)
    assert json.loads((out/"manifest.json").read_text())==[str(d.relative_to(out)) for j,d in jobs]
    data=[valid(j) for j in jobs]
    assert all(data)
    raw,epochs,paired,events,agents=[],[],[],[],[]
    for r in data:
        check(r)
        row = summarize(r)
        raw.append(row)
        key = {k:r[k] for k in ("fig","mode","seed","method")}
        for i,agent in enumerate(r.get("learners",[]),1):
            agents.append(dict(**key,id=i,rate=row[f"node_{i}"],energy_j=r["energy"][i],
                               **{k:v for k,v in agent.items() if k not in ("events","seed")},
                               agent_seed=agent["seed"]))
            for e in agent["events"]:
                events.append(dict(**key,id=i,**e))
        for b in r.get("probes",[]):
            events.append(dict(**key,id=1,event="beacon",**b))
        for e in r.get("changes",[]):
            events.append(dict(**key,id=e["change"][1],event=e["change"][0],
                               slot=e["slot"],value=json.dumps(e["change"][2:])))
        for e in r.get("epochs",[]):
            if r["fig"].startswith("9"):
                epochs.append(dict(**key,**{k:v for k,v in e.items() if k!="success"}))
        if r["method"]=="continuous":
            match=next(v for v in data if v["method"]=="nimble" and
                       all(v[k]==r[k] for k in ("fig","mode","seed")))
            paired.append(dict(fig=r["fig"],mode=r["mode"],seed=r["seed"],
                               saved=1-match["updates"]/r["updates"],
                               nimble=match["updates"],continuous=r["updates"],
                               nimble_t=match["total"],continuous_t=r["total"],
                               nimble_j=match["energy_j"],continuous_j=r["energy_j"],
                               nimble_probes=len(match["probes"]),continuous_probes=len(r["probes"])))
    summary=averages(raw,["fig","mode","method"])
    ep=averages(epochs,["fig","mode","method","start","end"])
    pairs=averages(paired,["fig","mode"])
    assert len(pairs)==6 and len(ep)==32 and len(summary)==18
    for file,rows in (("all_seeds",raw),("agents",agents),("events",events),
                      ("epochs_seeds",epochs),("fig9_epochs",ep),("fig10_seeds",paired),
                      ("fig10_summary",pairs)):
        write(out/(file+".csv"),rows)
    for fig in "679":
        write(out/f"fig{fig}_summary.csv",[r for r in summary if r["fig"].startswith(fig)])
    print(f"PASS {len(raw)} runs, {len(agents)} independent learners, {len(paired)} paired comparisons")
    print("PASS PHY, node energies, measured delays, schedules, active nodes, 5% retraining checks")
    return out,data,summary,ep,pairs
