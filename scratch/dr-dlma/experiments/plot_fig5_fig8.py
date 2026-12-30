"""Summarize matched seed-level runs. Report AP ACK throughput in packets per slot."""
import csv
from collections import defaultdict
import json
import math
from statistics import mean, stdev

import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt
import numpy as np
from run_fig5_fig8 import tasks, options, load_valid

BLUE, ORANGE, INK = "#1b689b", "#c45120", "#172f48"
LABELS = {"dual": "Dual", "single": "Single"}
COLORS = {"dual": BLUE, "single": ORANGE}


def flatten(panel, s):
    p = s["physics"]
    r = dict(panel=panel, mode=s["channel_mode"], x=s["used"] if panel[0]=="5" else "",
             q=s["aloha_q"] if panel[0]=="5" else "", group=s["delay_group"] if panel[0]=="8" else "",
             delays="/".join(map(str, s["delays"])), slots=s["slots"], window=s["window"],
             seed=s["seed"], theory=s["theory"], **s["throughput"],
             all_total=s["all_slots"]["total"], last_10000=s["last_10000"]["total"],
             updates=s["updates"], elapsed_s=s["seconds"], ap_sinr_db=s["ap_mean_sinr_db"],
             blocked=s["dr_blocked_aligned"], **p)
    for j in range(4):
        node = s["node_stats"][j] if j < len(s["node_stats"]) else {}
        for k in ("role", "energy_j", "tx", "rx", "sinr_db", "delay_s", "throughput"):
            r[f"n{j}_{k}"] = node.get(k)
    assert math.isclose(r["total"], r["dr"] + r["tdma"] + r["aloha"], abs_tol=1e-10)
    assert 0 <= r["total"] <= 1 and r["updates"] > 0
    assert abs(p["ack_tx"] - r["all_total"] * r["slots"]) < 1e-6
    return r


def aggregate(rows):
    first = rows[0]
    keys = ("panel", "mode", "x", "q", "group", "delays", "slots", "window", "theory")
    result = {k: first[k] for k in keys}
    result.update(seeds=len(rows), total_sd=stdev(r["total"] for r in rows) if len(rows)>1 else None)
    for k in first:
        if k in keys or k == "seed":
            continue
        v = [r[k] for r in rows if r[k] is not None]
        result[k] = (v[0] if k.endswith("_role") else mean(v)) if v else None
    result["error"] = result["total"] - result["theory"]
    result["abs_error"] = abs(result["error"])
    for row in rows:
        result[f"seed_{row['seed']}"] = row["total"]
    return result


def write(path, rows):
    with path.open("w", newline="") as f:
        w = csv.DictWriter(f, fieldnames=list(rows[0]))
        w.writeheader()
        for r in rows:
            w.writerow({k: round(v, 8) if isinstance(v, float) else v for k, v in r.items()})


def report(out, jobs):
    raw, groups = [], defaultdict(list)
    for job in jobs:
        s = load_valid(job)
        if s is None:
            raise RuntimeError(f"Missing or stale run: {job[2]}")
        row = flatten(job[0], s)
        raw.append(row)
        groups[(row["panel"], row["x"], row["q"], row["group"], row["mode"])].append(row)
    summary = [aggregate(group) for group in groups.values()]
    for fig in "58":
        part = [r for r in summary if r["panel"][0] == fig]
        write(out / f"fig{fig}_summary.csv", part)
        write(out / f"fig{fig}_seeds.csv", [r for r in raw if r["panel"][0] == fig])
    pairs = []
    for row in summary:
        if row["mode"] != "single":
            continue
        dual = next(r for r in summary if r["mode"]=="dual" and
                    all(r[k]==row[k] for k in ("panel","x","q","group")))
        pair = {k: row[k] for k in ("panel","x","q","group","delays","seeds")}
        for key in ("total","dr","tdma","aloha","ap_collision_rate","collision_rate",
                    "ap_sinr_db","energy_j","n0_energy_j","n1_energy_j","n2_energy_j","n3_energy_j",
                    "ap_collisions","collisions","n1_tx","n2_tx","n3_tx","blocked"):
            pair["dual_"+key], pair["single_"+key] = dual[key], row[key]
        pair["delta_single_minus_dual"] = row["total"]-dual["total"]
        pairs.append(pair)
    write(out / "dual_single.csv", pairs)
    for panel in ("5a", "5b", "5c1", "5c2", "8a", "8b"):
        vals = [r["abs_error"] for r in summary if r["mode"]=="dual" and r["panel"]==panel]
        print(f"{panel}: {len(vals)} dual points, MAE={mean(vals):.5f}, max={max(vals):.5f}")
    print(f"{len(raw)} verified policies, {len(pairs)} matched comparisons")
    (out/"manifest.json").write_text(json.dumps(dict(fingerprint=jobs[0][-1], jobs=len(raw),
        seeds=sorted(set(r['seed'] for r in raw)), slots=raw[0]['slots'],
        panels=len(groups), window=raw[0]['window']), indent=2))
    draw(out, summary, pairs)
    write_report(out, summary, pairs, raw)


def write_report(out, summary, pairs, raw):
    baseline = [r for r in summary if r["mode"] == "dual"]
    seeds = sorted({r["seed"] for r in raw})
    n, w = raw[0]["slots"], raw[0]["window"]
    lines = [
        "# DR-DLMA 全栈实验结果" + ("（快速检查）" if n == 2000 else ""),
        "",
        f"种子 {', '.join(map(str,seeds))}，每组 {n:,} 槽，共 {len(raw)} 次训练。"
        f"吞吐量按最后 {w:,} 槽的 AP 实际 ACK 数计算，单位为包/槽。"
        "物理层统计覆盖全部训练槽。两项均扣除预运行。",
        "",
        "## 双信道与理论值的偏差",
        "",
        "| 面板 | 点数 | 平均绝对误差 | 最大绝对误差 | 最大偏差点 |",
        "|---|---:|---:|---:|---|",
    ]
    for panel in dict.fromkeys(r["panel"] for r in baseline):
        sub = [r for r in baseline if r["panel"] == panel]
        worst = max(sub, key=lambda r:r["abs_error"])
        lines.append(f"| {panel} | {len(sub)} | {mean(r['abs_error'] for r in sub):.4f} | "
                     f"{worst['abs_error']:.4f} | {point_label(worst)} |")
    for fig in "58":
        lines.extend(["", f"## Fig. {fig} 双信道逐点结果", "", f"![Fig. {fig}](fig{fig}.png)", "",
                      f"| 条件 | 理论 | 均值 | 样本标准差 | 均值−理论 | DR | TDMA | ALOHA | 末 {min(n,10000):,} 槽吞吐量 |",
                      "|---|---:|---:|---:|---:|---:|---:|---:|---:|"])
        for r in baseline:
            if r["panel"][0] != fig:
                continue
            sd = f"{r['total_sd']:.4f}" if r["total_sd"] is not None else "—"
            lines.append(f"| {point_label(r)} | {r['theory']:.4f} | {r['total']:.4f} | {sd} | "
                         f"{r['error']:+.4f} | {r['dr']:.4f} | {r['tdma']:.4f} | {r['aloha']:.4f} | "
                         f"{r['last_10000']:.4f} |")
    lines.extend(["", "## 相同条件下的物理层对照", "", "![双信道与单信道](dual_single.png)", "",
                  "每格按 dual / single 排列。竞争节点吞吐量为 TDMA 和 ALOHA 之和。"
                  "单信道允许旁听、半双工阻发和近远端捕获，实际竞争负载可能改变。"
                  "碰撞率按 AP 接收尝试的包数计算，SINR 仅计成功解码包。", "",
                  "| 条件 | 总吞吐量 | 竞争节点吞吐量 | AP 碰撞率 | AP SINR (dB) | 全网能耗 (kJ) |",
                  "|---|---:|---:|---:|---:|---:|"])
    for r in pairs:
        metrics = [[], [], [], [], []]
        for m in ("dual_", "single_"):
            metrics[0].append(f"{r[m+'total']:.4f}")
            metrics[1].append(f"{r[m+'tdma']+r[m+'aloha']:.4f}")
            metrics[2].append(f"{r[m+'ap_collision_rate']:.2%}")
            metrics[3].append(f"{r[m+'ap_sinr_db']:.2f}")
            metrics[4].append(f"{r[m+'energy_j']/1000:.2f}")
        lines.append("| " + point_label(r) + " | " + " | ".join(" / ".join(v) for v in metrics) + " |")
    lines.extend(["", "节点能耗（J）、发送次数、全网碰撞率和阻发次数详见 [配对数据](dual_single.csv)。"
                  "各个种子的原始统计见 [Fig. 5](fig5_seeds.csv) 和 [Fig. 8](fig8_seeds.csv)。", ""])
    (out / "fig5_fig8_report.md").write_text("\n".join(lines), encoding="utf-8")


def axes_style(ax):
    ax.set_axisbelow(True)
    ax.grid(axis="y", lw=.7, color="#d7dfe6")
    ax.spines[["top","right"]].set_visible(False)
    ax.tick_params(length=3, colors=INK)
    ax.set_ylabel("Packets per slot")


def draw(out, rows, pairs):
    plt.rcParams.update({"font.family":"DejaVu Sans","font.size":10,"axes.labelcolor":INK,
                         "axes.edgecolor":"#8ca1b2","text.color":INK, "axes.titleweight":"bold"})
    n, w, count = (rows[0][k] for k in ("slots","window","seeds"))
    note = (f"{count} seed{'s' if count>1 else ''}   /   final {w:,} of {n:,} slots"
            + ("   /   bars show ±1 sample SD" if count > 1 else "   /   quick check only"))
    def panel(key, mode="dual"):
        return [r for r in rows if r["panel"]==key and r["mode"]==mode]

    def finish(fig, name, handles, labels):
        fig.legend(handles, labels, ncol=len(labels), frameon=False, loc="upper center",
                   bbox_to_anchor=(.5,.934))
        fig.text(.5,.018,note,ha="center",color="#46627a")
        fig.savefig(out / name, dpi=180, facecolor="white")
        plt.close(fig)

    fig, axes = plt.subplots(2, 2, figsize=(11.6,8.7))
    fig.subplots_adjust(left=.08, right=.98, top=.825, bottom=.105, hspace=.43, wspace=.22)
    fig.suptitle("Fig. 5    |    Coexistence under acoustic propagation delay", weight="bold", fontsize=16)
    for ax, key, label, field in zip(axes.flat, ("5a","5b","5c1","5c2"),
          ("(a)  TDMA","(b)  ALOHA","(c)  Case 1   ·   X = 2","(c)  Case 2   ·   q = 0.1"), "xqqx"):
        axes_style(ax)
        ax.set_title(label, loc="left")
        ax.set_xlabel("TDMA occupancy X" if field=="x" else "ALOHA probability q")
        ax.set_ylim(-.025, 1.12)
        data = panel(key)
        x = [r[field] for r in data]
        ax.set_xticks(x)
        for metric, color, marker in (("dr","#178875","^"),("tdma","#7560a5","s"),("aloha","#b58b16","D")):
            if (metric=="tdma" and key=="5b") or (metric=="aloha" and key=="5a"):
                continue
            ax.plot(x, [r[metric] for r in data], marker=marker, color=color, ms=4, lw=1.25,
                    label="Dual "+metric.upper())
        ax.plot(x,[r["theory"] for r in data], "--", color=INK, lw=1.7, label="Theory")
        for mode, marker in (("dual","o"),("single","X")):
            subset = panel(key, mode)
            ax.errorbar([r[field] for r in subset], [r["total"] for r in subset],
                        yerr=[r["total_sd"] or 0 for r in subset], color=COLORS[mode],
                        lw=1.9, elinewidth=1.2, capsize=3, marker=marker, ms=6,
                        ls="-" if mode=="dual" else "none", mfc="white" if mode=="dual" else ORANGE,
                        mew=1.5, label=LABELS[mode]+" total",zorder=5)
    handles, labels=axes.flat[-1].get_legend_handles_labels()
    finish(fig,"fig5.png",handles,labels)

    fig, axes = plt.subplots(1,2,figsize=(11.6,5.5))
    fig.subplots_adjust(left=.08,right=.98,top=.78,bottom=.2,wspace=.22)
    fig.suptitle("Fig. 8    |    Robustness across one-way delays", weight="bold",fontsize=16)
    for ax,key,label in zip(axes,("8a","8b"),("(a)  Two TDMA nodes","(b)  Two ALOHA nodes")):
        axes_style(ax)
        data=panel(key)
        ax.set_title(label,loc="left")
        ax.set_ylim(0,1.14 if key=="8a" else .72)
        ax.set_xticks(range(4),[r["delays"] for r in data])
        ax.set_xlim(-.55,3.55)
        ax.set_xlabel("One-way slots (DR / node 2 / node 3)", labelpad=9)
        ax.axhline(data[0]["theory"],ls="--",lw=1.5,color=INK,label="Theory",zorder=4)
        for mode in ("dual","single"):
            sub=panel(key,mode)
            locs=[r["group"]-1 + ((-.22 if mode=="dual" else .22) if r["group"]==1 else 0) for r in sub]
            ax.bar(locs,[r["total"] for r in sub],.4,color=COLORS[mode],
                   yerr=[r["total_sd"] for r in sub] if count>1 else None,capsize=3, label=LABELS[mode])
            for pos,r in zip(locs,sub):
                ax.text(pos,r["total"]-(r["total_sd"] or 0)-.065,f"{r['total']:.3f}",
                        ha="center",va="center",fontsize=8.3,color="white",weight="bold")
    finish(fig,"fig8.png",*axes[0].get_legend_handles_labels())
    draw_pairs(out, pairs, n, w, count)


def point_label(r):
    if r["panel"][0] == "8":
        return f"{r['panel']}    {r['delays']}"
    params = []
    if r["panel"] != "5b":
        params.append(f"X={r['x']}")
    if r["panel"] != "5a":
        params.append(f"q={r['q']:g}")
    return f"{r['panel']}    " + ", ".join(params)


def draw_pairs(out, pairs, slots, window, seeds):
    fig, axes = plt.subplots(1, 5, figsize=(13.5, 6.1), sharey=True)
    fig.subplots_adjust(left=.16, right=.98, bottom=.14, top=.78, wspace=.23)
    fig.suptitle("Shared channel effects    |    Matched operating points", weight="bold", fontsize=16)
    metrics = [
        ("Total", "packets / slot", lambda r, m: r[m+"total"]),
        ("TDMA + ALOHA", "packets / slot", lambda r, m: r[m+"tdma"]+r[m+"aloha"]),
        ("AP collisions", "% of received attempts", lambda r, m: 100*r[m+"ap_collision_rate"]),
        ("AP SINR", "dB, decoded packets", lambda r, m: r[m+"ap_sinr_db"]),
        ("Network energy", "joules / slot", lambda r, m: r[m+"energy_j"]/slots),
    ]
    ys = np.arange(len(pairs))
    axes[0].set_yticks(ys, [point_label(r) for r in pairs])
    axes[0].set_ylim(len(pairs)-.4, -.6)
    for i, (ax, (label, unit, value)) in enumerate(zip(axes, metrics)):
        ax.set_title(label)
        ax.set_xlabel(unit, fontsize=9)
        ax.tick_params(axis="y", length=0, pad=10)
        ax.spines[["top", "right", "left"]].set_visible(False)
        ax.grid(axis="x", lw=.6, color="#d7dfe6")
        for y in ys[::2]:
            ax.axhspan(y-.5, y+.5, color="#f2f6f9", zorder=-1)
        a, b = [[value(r, m) for r in pairs] for m in ("dual_", "single_")]
        ax.hlines(ys, a, b, color="#8396a8", lw=1.45)
        ax.scatter(a, ys, s=52, facecolor="white", edgecolors=BLUE, lw=1.8, label="Dual", zorder=3)
        ax.scatter(b, ys, s=32, color=ORANGE, marker="X", label="Single", zorder=4)
        if i < 2:
            ax.set_xlim(-.05, 1.05)
            ax.set_xticks([0,.25,.5,.75,1])
        else:
            ax.margins(x=.09)
            ax.locator_params(axis="x", nbins=4)
    fig.legend(*axes[0].get_legend_handles_labels(), loc="upper center", frameon=False,
               ncol=2, bbox_to_anchor=(.56,.925))
    fig.text(.55,.025, f"Seeds: {seeds}    /    Throughput: final {window:,} slots"
             f"    /    PHY and energy: all {slots:,} slots", ha="center", color="#46627a")
    fig.savefig(out/"dual_single.png", dpi=180, facecolor="white")
    plt.close(fig)


if __name__ == "__main__":
    args = options()
    report(*tasks(args.quick, args.seeds))
