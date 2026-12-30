"""Rebuild paper tables, PHY audit, plots and the final Chinese report."""
import csv
import json
from statistics import mean
from run_final import ROOT, parse
from final_metrics import collect
from final_plots import draw


def table(lines, header, rows):
    lines += ["", "| " + " | ".join(header.split())+" |", "|---"+"|---:"*(len(header.split())-1)+"|"]
    for row in rows:
        assert len(row)==len(header.split()), row
        lines.append("| " + " | ".join(str(v) for v in row)+" |")
    lines.append("")


def read(name):
    with (ROOT/"results"/name).open() as f:
        return list(csv.DictReader(f))


def report(out,data,summary,epochs,pairs):
    assert out==ROOT/"results/final"
    previous=json.loads((ROOT/"results/manifest.json").read_text())
    seeds=sorted(set(r["seed"] for r in data))
    assert previous["slots"]==data[0]["slots"]==50000 and previous["seeds"]==seeds
    assert len(data)==18*len(seeds)
    m=len(seeds)
    def sel(fig):
        return [r for r in summary if r["fig"]==fig]
    def metric(fig,mode,method="nimble"):
        return next(r for r in sel(fig) if r["mode"]==mode and r["method"]==method)
    def fmt(value):
        return "—" if value is None else f"{value:.4f}"
    dual=metric("6","dual")
    single=metric("6","single")
    dt=metric("7","dual")
    sf=metric("7","dual","sfama")
    all_saved=1-sum(r["nimble"] for r in pairs)/sum(r["continuous"] for r in pairs)
    acoustic=1-sum(r["nimble_j"] for r in pairs)/sum(r["continuous_j"] for r in pairs)
    nprobe=sum(len(r.get("probes",[])) for r in data)
    pending=sum(bool(r.get("pending_at_stop")) for r in data)
    lines=["# DR-DLMA 全协议栈复现实验 · Fig. 5–10","",
           f"ns-3.46.1 optimized · Aqua-Sim TG · 每组 50,000 个 1 秒槽 · 种子 {', '.join(map(str,seeds))}。"
           f"两阶段合计 {previous['jobs']+len(data)} 次正式运行，含 {2*m} 次原生 SFAMA。独立控制实验另计。",
           "", "## 主要结果", "",
           f"- Fig. 6 中，五个 DR 节点的 Jain 指数在 dual 和 single 下分别为 {dual['jain']:.4f}、"
           f"{single['jain']:.4f}。平均吞吐量和公平性需合并解读。",
           f"- Fig. 7 中，dual 的 DR-DLMA 与 SFAMA 全程吞吐量分别为 {dt['total']:.5f}、"
           f"{sf['total']:.5f} 包/槽。DR-DLMA 四站 Jain 指数仅为 {dt['jain']:.4f}，接近单站独占时的 0.25。"
           "传输范围固定为 22 km，SFAMA 的原生槽长由该范围决定。",
           f"- Fig. 10 共 {len(pairs)*m} 个配对，按更新总次数计算，Nimble 节省 {all_saved:.2%} 的梯度更新。"
           f"水声设备能耗合计变化为 {-acoustic:+.2%}。通信能耗与训练计算量分别统计。",
           "- Fig. 5(c)、Fig. 8(b) 仍存在学习偏差。保留全部种子的结果，没有按收敛表现筛选。",
           "", "## 指标与边界", "",
           "所有 DATA、ACK、控制帧和测距信标均通过真实 PHY 和 AquaSimSimplePropagation。"
           "频率 8 kHz，发射功率 80 W，噪声参数 65，前导时间 0.05 s，DATA 载荷 48 B，MODE 2。"
           "dual 隔离上下行，Range 缓存严格拒绝重叠包。single 共享广播信道，SINR 缓存允许捕获和旁听。"
           "这两种模式同时改变了旁听、半双工阻发和捕获条件。single 的实际发包负载会变化。",
           "", "成功以 AP 实际发出 ACK 为准，SFAMA 对 DATA 的包 UID 去重并用 SendUp 交付交叉核对。"
           "Fig. 5、8 沿用前阶段末 2,000 槽口径，剔除 8 个预运行槽。Fig. 6、7、9、10 均从第 0 槽计入训练、"
           "竞争、传播和测距开销，主指标取全程，另列末窗。分表均值为逐种子等权均值。"
           "Jain 指数为 (Σx)²/(NΣx²)，逐次计算后再平均，包含零吞吐节点。"
           "能耗来自各节点 AquaSimEnergyModel，含 AP，未测 CPU 或 GPU。",
           "", "各 Agent 使用独立随机流、网络、优化器、目标网络、回放池和 Nimble 实例。"
           "第 i 个 Agent 从本地动作和观测学习，按绝对槽配对 t 与 t+2Dᵢ。控制器间不共享经验、权重或 AP 统计。"
           "使用 30 对历史、容量 500、批量 32、阈值 5%、窗口 2,000 和学习率 0.01。",
           "", "## Fig. 6　异构网络", "",
           "节点顺序为 DR 1–5、ALOHA 1–2、TDMA 1–2，单程时延依次为 1、2、3、4、5、1、4、2、3 槽。"
           "发送概率为 0.4、0.2。两组 TDMA 在 10 槽帧内占用相位 0–2、4–6。"
           "位置按节点编号等角分布，距离由时延乘以 1,500 m/s 得到。"]
    table(lines,"模式 全程总量 DR TDMA ALOHA 末窗总量 Jain(DR) Jain(全体) 能耗(kJ)",
          [[r["mode"],*[fmt(r[k]) for k in ("total","dr","tdma","aloha","tail","jain","jain_all")],
            f"{r['energy_j']/1000:.2f}"] for r in sel("6")])
    table(lines,"模式 DR1 DR2 DR3 DR4 DR5 A1 A2 T1 T2",
          [[r["mode"]]+[fmt(r[f"node_{i}"]) for i in range(1,10)] for r in sel("6")])
    lines += [f"dual 下五个 DR 的累计速率仅为 {dual['dr']:.4f} 包/槽。组内 Jain 高反映五个低速率接近。"
              "single 同时改变了竞争节点的发包行为和接收处的捕获条件，不能将两组差异仅归于一个因素。",
              "", "![Fig. 6](results/final/fig6.png)", "", "## Fig. 7　同构网络与原生 Slotted FAMA", "",
              "AP 在原点，四站分别位于 (1500,0)、(0,3000)、(−4500,0)、(0,−6000) 米。"
              "双方均使用饱和业务。SFAMA 初始每站排入 3 包，每收到有效目标 ACK 补 1 包，保留原生退避和突发机制。"
              "源码默认保护间隔 0.01 s、最大退避 4 槽、最大突发 2 包，控制帧为 MODE 1。"
              "最大传播时延按 22000/1500 计算。实测控制帧和 DATA 均占 0.05 s，原生槽长为 14.726667 s。"
              "统一采用每秒成功包数，未把一个 SFAMA 槽当成一个 DR 槽。"]
    table(lines,"模式 协议 包/槽 Jain DATA→ACK(s) 能耗(kJ) J/成功包",
          [[r["mode"],"SFAMA" if r["method"]=="sfama" else "DR-DLMA", f"{r['total']:.5f}",
            fmt(r["jain"]),fmt(r["delay_s"]),f"{r['energy_j']/1000:.2f}",f"{r['j_per_success']:.2f}"]
           for r in sel("7")])
    table(lines,"模式 协议 节点1 节点2 节点3 节点4",
          [[r["mode"],"SFAMA" if r["method"]=="sfama" else "DR-DLMA"]+
           [fmt(r[f"node_{i}"]) for i in range(1,5)] for r in sel("7")])
    lines += ["每个种子的成功包分布如下。跨种子的主导站可能不同，直接从平均速率计算 Jain 会掩盖单次运行中的饥饿。"]
    table(lines,"模式 协议 种子 节点1 节点2 节点3 节点4 最大份额",
          [[r["mode"],"SFAMA" if r["method"]=="sfama" else "DR-DLMA",r["seed"],*r["success"],
            f"{max(r['success'])/sum(r['success']):.2%}"] for r in data if r["fig"]=="7"])
    table(lines,"模式 协议 AP(kJ) 节点1(kJ) 节点2(kJ) 节点3(kJ) 节点4(kJ)",
          [[r["mode"],"SFAMA" if r["method"]=="sfama" else "DR-DLMA"]+
           [f"{r[f'energy_{i}_j']/1000:.2f}" for i in range(5)] for r in sel("7")])
    lines += ["DATA→ACK 从成功 DATA 实际开始发射计到 AP 开始发送 ACK，不含排队、先行握手及 ACK 返程。"
              "DR-DLMA 按 AP 验证的每站传播时延加半槽，以成功数加权。SFAMA 按 PHY 时间戳计时。"
              "下表 RTS→ACK 取该 DATA 最近一次 RTS 发射至 AP 发 ACK，包含突发内的等待。"]
    table(lines,"模式 RTS发送 CTS发送 DATA发送 ACK发送 ACK实收 上层交付 RTS→ACK(s)",
          [[r["mode"]]+[f"{r[k]:.2f}" for k in ("rts_tx","cts_tx","data_tx","ack_tx","ack_rx","delivered",
                                                 "rts_to_ack_s")] for r in sel("7") if r["method"]=="sfama"])
    lines += ["四站竞争时两个远端的成功数为零。[逐站单独供包检查](results/sfama_links.csv)中，"
              "四条链路均完成真实握手和上层交付。该结果限定在当前拓扑、范围、负载与本仓库实现。",
              "", "![Fig. 7](results/final/fig7.png)", "", "## Fig. 9　动态网络", "",
              "动态面板按本次任务的事件类型编排，属于指定场景的复现。与本地旧工程的 9(a)–9(d) 编排有差异。",
              "", "- 9(a) 在 20,000 槽将 DR 从 x=7,500 m 移至 9,000 m，35,000 槽将 AP 从原点移至 x=−1,500 m。"
              "时延组合 5/2/3 → 6/2/3 → 7/1/3，两个 TDMA 分别占相位 0–2 和 4–7。",
              "- 9(b) 时延 3/3/4，ALOHA q=0.2。25,000 槽调用掩码接口，TDMA 从 0x300 改为 0x3f8，即末 2 槽改为末 7 槽。",
              "- 9(c) 时延 4/3/2/6。20,000 槽让 q=0.6 的 ALOHA 退出，q=0.1 的 ALOHA 保留。"
              "35,000 槽让占用末 2 槽的 TDMA 加入。Active 控制发送，未关闭设备接收和能耗。",
              "", "每个阶段的吞吐量都包含变化时刻的在途包。末窗为该阶段最后 2,000 槽。"]
    table(lines,"面板 模式 训练 起点 终点(不含) 全阶段 末窗 DR TDMA ALOHA",
          [[r["fig"],r["mode"],r["method"],r["start"],r["end"]]+
           [fmt(r[k]) for k in ("total","tail","dr","tdma","aloha")] for r in epochs])
    lines += ["![Fig. 9](results/final/fig9.png)", "", "### 测距及调度核对", "",
              "下表为每个种子的实际事件。重训时间指本地检测到变化的槽号，测距需要额外的静默与传播时间。"
              "每行按时间顺序列出探测到的单程时延。触发原因及精确起止位置见控制事件表。"]
    table(lines,"场景 信道 种子 恢复训练次数 测距占槽 依次实测D(槽)",
          [[r["fig"],r["mode"],r["seed"],sum(e["event"]=="resume" for e in r["learners"][0]["events"]),
            r["ranging_slots"],"、".join(str(b["new"]) for b in r["probes"]) or "—"]
           for r in data if r["fig"].startswith("9") and r["method"]=="nimble"])
    td = [r for r in data if r["fig"]=="9b" and r["method"]=="nimble"]
    tx = [mean(r["metrics"][2]["tx"] for r in td if r["mode"]==mode) for mode in ("dual","single")]
    lines += [f"动态实验两种训练方式共完成 {nprobe} 次声学信标测距，结束时有 {pending} 个待测请求。",
              "", f"9(b) 的 TDMA 节点全程实际发送次数在 dual 下平均为 {tx[0]:,.1f}，在 single 下为 {tx[1]:,.1f}。"
              "掩码只规定发送机会。半双工会使节点错过机会，局部奖励也可能不越过 5% 门限。",
              "", "## Fig. 10　Nimble 更新次数与设备能耗", "",
              "Nimble 暂停后，滑动均值相对停训基准偏离超过 5% 就重新训练并启动信标测距。"
              "移动时正在训练的节点立即测距，暂停的节点等待偏离触发，最长一个窗口后补测。"
              "每次先留 16 槽排空在途包，再使用真实信标。所有槽和能耗都计入实验。"
              "跨测距间隔清空旧回放和观测，保留网络参数。连续训练不因稳定而停训，在移动时同样更新时延。"
              "因此梯度次数不必等于 50,000。接近结束时若剩余槽不足，未完成的测距标在各摘要的 pending_at_stop。"]
    table(lines,"场景 模式 Nimble更新 连续更新 节省 Nimble吞吐 连续吞吐 Nimble(kJ) 连续(kJ) 测距次数(N/C)",
          [[r["fig"],r["mode"],f"{r['nimble']:.1f}",f"{r['continuous']:.1f}",f"{r['saved']:.2%}",
            fmt(r["nimble_t"]),fmt(r["continuous_t"]),f"{r['nimble_j']/1000:.2f}",
            f"{r['continuous_j']/1000:.2f}",f"{r['nimble_probes']:.1f}/{r['continuous_probes']:.1f}"]
           for r in pairs])
    lines += ["节省比例为每对同种子实验的 1−Nimble 更新次数/连续更新次数，再按种子平均。"
              "测距次数还含移动时主动探测，不能直接当成重训次数。",
              "", f"所有动态实验中，Nimble 合计执行 {sum(r['updates'] for r in data if r['fig'].startswith('9') and r['method']=='nimble'):,} 次更新，"
              f"连续训练合计执行 {sum(r['updates'] for r in data if r['method']=='continuous'):,} 次。"
              f"每次平均通信能耗分别为 {mean(r['nimble_j'] for r in pairs)/1000:.2f} 和 "
              f"{mean(r['continuous_j'] for r in pairs)/1000:.2f} kJ。平均吞吐量分别为 "
              f"{mean(r['nimble_t'] for r in pairs):.4f} 和 {mean(r['continuous_t'] for r in pairs):.4f} 包/槽。"
              "两种训练方式独立运行，策略、实际流量及探测开销均可变化，能耗差无法归因于梯度计算。",
              "", "![Fig. 10](results/final/fig10.png)", "", "## Fig. 5 与 Fig. 8　逐点核对", "",
              "Fig. 5 使用 p=X/10，理论值为 p(1−q)+(1−p)max(q,1−q)。"
              "Fig. 8(a) 两个 TDMA 占用相位 0–2 和 5–6。8(b) 两个 ALOHA 分别以 0.3 和 0.6 发送。"
              "四组时延从物理坐标产生。独立对照固定动作不会进入 DR-DQN 的表格。"]
    controls=read("fig8_controls.csv")
    table(lines,"面板 单程时延 固定动作 末窗吞吐 全程吞吐",
          [[f,g[0]["delays"],g[0]["control"],fmt(mean(float(x["total"]) for x in g)),
            fmt(mean(float(x["all_total"]) for x in g))]
           for f in ("8a","8b") for i in range(1,5)
           for g in [[x for x in controls if x["panel"]==f and int(x["group"])==i]]])
    old=(ROOT/"results/fig5_fig8_report.md").read_text().splitlines()[2:]
    lines += [s.replace("](","](results/").replace("## ","### ",1) for s in old]
    lines += ["","## 数据与复跑","",
              "[逐次结果](results/final/all_seeds.csv) · [独立 Agent](results/final/agents.csv) · "
              "[控制事件](results/final/events.csv) · [动态阶段](results/final/epochs_seeds.csv) · "
              "[逐种子配对](results/final/fig10_seeds.csv) · [目录索引](results/final/manifest.json)",
              "", "在宿主机 PowerShell 运行以下命令。省略 --quick 即为正式实验。"
              "只使用已有编译库时可直接复用权重。若修改仿真源码，先运行底层验收重新构建。",
              "", "```powershell",
              "docker exec -u ns3user -w /workspace/dr-dlma-ns3/scratch/dr-dlma AquaSimdev bash run_all.sh --quick",
              "docker exec -u ns3user -w /workspace/dr-dlma-ns3/scratch/dr-dlma AquaSimdev bash run_all.sh",
              "```", "", "容器内分步复跑命令如下。正式实验使用 12 个工作进程。"
              "快速检查仅用种子 42，前阶段 2,000 槽，本阶段 3,000 槽且 Nimble 窗口缩至 150。"
              "两阶段在同一版本下均按种子和配置断点续跑。",
              "", "```bash","cd /workspace/dr-dlma-ns3/scratch/dr-dlma",
              "PY=/home/ns3user/dqn-venv/bin/python","bash tests/run_acceptance.sh",
              "bash build_sfama.sh",'"$PY" -Bu tests/check_sfama.py','"$PY" -Bu tests/test_agents.py',
              '"$PY" -Bu experiments/run_fig5_fig8.py --jobs 12',
              '"$PY" -Bu experiments/check_fig8.py --jobs 3',
              '"$PY" -Bu tests/test_sweep.py',
              '"$PY" -Bu experiments/run_final.py --jobs 12 --no-trace',
              '"$PY" -Bu experiments/report_final.py',"```",""]
    (ROOT/"RESULTS.md").write_text("\n".join(lines),encoding="utf-8")


if __name__=="__main__":
    a=parse()
    out,data,summary,epochs,pairs=collect(a)
    draw(out,data,summary,pairs)
    if not a.quick and a.no_trace:
        report(out,data,summary,epochs,pairs)
    print("Saved",out)
