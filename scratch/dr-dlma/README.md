# DR-DLMA 全栈仿真与训练

## 第 6 阶段及全量复跑

在 `AquaSimdev` 的 `/workspace/dr-dlma-ns3/scratch/dr-dlma` 运行 `bash run_all.sh --quick` 做快速检查，运行 `bash run_all.sh` 复跑全部正式实验及生成 [RESULTS.md](RESULTS.md)。用 `JOBS=6 bash run_all.sh` 可以降低并行负载。默认种子 42、43、44，已有相同版本的配置和权重会自动复用。固定策略、单站握手、智能体隔离检查体量较小，每次重新核验。

仅运行 Fig. 6、7、9、10 时使用下列命令。运行脚本和报告脚本都可追加 `--quick` 或相同的 `--seeds`。合并报告依赖同种子 Fig. 5 和 Fig. 8 汇总文件。

```bash
PY=/home/ns3user/dqn-venv/bin/python
bash build_sfama.sh
"$PY" -Bu tests/check_sfama.py
"$PY" -Bu tests/test_agents.py
"$PY" -Bu experiments/run_final.py --jobs 12 --no-trace
"$PY" -Bu experiments/report_final.py
```

新实验的场景在 `experiments/scenes.py` 中。结果分别在 `results/final_quick` 与 `results/final`。每个模型文件按 DR 节点顺序保存各自的 PyTorch state_dict。默认仅保留分段统计、事件、权重和摘要。单独诊断时 `--trace` 会把 DR 训练的决策槽写在独立目录，测距间隔由摘要记录。SFAMA 仅记录物理收发与交付统计。连续训练复用相同算法和环境，关闭 Nimble 停训。各自的梯度更新次数不包含预热和信标期。

## 第 5 阶段

在 AquaSimdev 内以 ns3user 进入 `/workspace/dr-dlma-ns3/scratch/dr-dlma`。使用已有的 optimized 库。如有 C++ 更新，先运行 `bash tests/run_acceptance.sh` 重建并验收。

```bash
PY=/home/ns3user/dqn-venv/bin/python
"$PY" -Bu experiments/run_fig5_fig8.py --quick --jobs 12
"$PY" -Bu experiments/run_fig5_fig8.py --jobs 12
"$PY" -Bu experiments/plot_fig5_fig8.py
"$PY" -Bu experiments/check_fig8.py --jobs 3
"$PY" -Bu tests/test_sweep.py
bash run_docker.sh --scenario fig8b --delay-group 4 --seed 42 --no-trace
```

快速检查使用种子 42、2,000 槽，写入 `results/quick/`。正式扫描使用种子 42、43、44，每组 50,000 槽，写入 `results/`。可给运行和重绘命令传入相同的 `--seeds 42 43 44 45 46` 扩充样本。批处理自动重绘，单独执行绘图命令可从完整结果再生成表和图。重绘会更新对应汇总文件。

重跑同一命令会跳过配置及版本匹配、权重 SHA-256 正确的已完成点。版本由训练、环境、算法源码和仿真库等生成，重新编译后如二进制变化会产生新的版本目录。中断后可直接续跑，未完成的单个种子从头训练。批处理启用 `--no-trace`，每个 `sweep/<版本>/<点位>` 中只保存 `summary.json` 和 `policy.pt`。单独训练时该开关会给目录加上 `_compact`，保留已有的详细轨迹。目录名中的 q 为概率乘 10 的整数（仅限 sweep）。

| 面板 | dual 全部点位 | 追加 single |
|---|---|---|
| 5(a) | X 从 0 到 10，步长 1 | X = 2、5、9 |
| 5(b) | q 从 0 到 1，步长 0.1 | q = 0.3、0.5 |
| 5(c) Case 1 | X = 2，q = 0.1、0.3、0.5、0.7、0.9 | q = 0.3、0.5 |
| 5(c) Case 2 | q = 0.1，X = 1、3、5、7、9 | X = 5 |
| 8(a) | 两个 TDMA，10 槽帧的发送相位为 0–2 和 5–6 | 第 1 组 |
| 8(b) | 两个 ALOHA，概率分别为 0.3 和 0.6 | 第 1 组 |

Fig. 8 延用本地参考实现中的四组单程时延 (5,8,6)、(5,8,7)、(5,5,6)、(3,8,6)。AP 在原点，DR、节点 2、节点 3 分别沿 +x、−x、−z 轴布置，距离为对应时延秒数乘 1500 米。通过 AP 接收完成时刻减去真实发射时长和发射起点校验时延，有效解码前时延字段留空。回放延迟为 DR 单程时延的两倍。8(a) 到达 AP 的两个 TDMA 相位集合互不相交，理论值为 1。8(b) 静默时恰有一个 ALOHA 发送的概率为 0.54，发送时两个都静默的概率为 0.28，因此理论值取 0.54。

### 结果字段

`fig5_fig8_report.md` 汇总各点理论误差和三张图。独立诊断脚本 `check_fig8.py` 输出 `fig8_controls.csv`，与训练结果分开。该脚本保持全栈 PHY，8(a) 使用已知 TDMA 相位与时延选择互补动作，8(b) 令 DR 保持静默。两种固定策略只用于检验理论值在本拓扑中的可达性。`tests/test_sweep.py` 核验权重、能耗、收发统计和汇总表，若有同版本对照，也检查其竞争节点发包数。两条命令都支持 `--quick`。

- `fig{5,8}_summary.csv` 为等权种子均值，`total_sd` 为样本标准差。`fig{5,8}_seeds.csv` 保留逐种子结果。`dual_single.csv` 的差值方向为 single 减 dual。图中误差线为一个样本标准差。
- `total` 和各协议吞吐量为最后 2,000 槽的 AP ACK 数除以窗口长度，`last_10000` 为最近一万槽，`all_total` 为全部训练槽。误差以末窗均值减理论值，MAE 对每个面板的 dual 点等权计算。
- 物理统计覆盖全部训练槽，剔除起始 8 槽。`ap_collision_rate` 的分母为 AP 成功接收、碰撞丢弃、SINR 丢弃三者的总包数，`collision_rate` 对全网采用相同口径。`ap_overlap_slots` 统计 AP 有碰撞丢包的槽数。被半双工状态阻止、未进入信道的发包请求不计为碰撞。
- `ap_sinr_db` 是 AP 成功接收包的 dB 算术平均。`n0` 为 AP，`n1` 为 DR，`n2` 和 `n3` 按场景顺序排列，具体角色见各列的 `_role`。能耗取各设备 AquaSimEnergyModel 的累计值之差，单位 J。无对应节点或未成功接收时，相应字段留空。
- single 同时启用旁听、半双工与 SINR 捕获。对照时结合各节点 `_tx` 和 `_throughput` 判断实际负载与公平性。固定竞争负载的理论值仅用于核对 dual。

## 第 4 阶段

在容器中运行以下命令。每个目录包含 summary.json、trace.csv、convergence.png 和 policy.pt。相同实验参数会复用输出目录。

```bash
for mode in dual single; do
  for x in 9 2; do
    bash run_docker.sh --scenario fig5a --used "$x" --channel-mode "$mode" --slots 50000 --seed 42
  done
done
/home/ns3user/dqn-venv/bin/python -B compare_fig5a.py
bash run_docker.sh --scenario fig5b --aloha-q 0.3
bash run_docker.sh --scenario fig5c --used 2 --aloha-q 0.1
```

训练使用 PyTorch CPU 和 Matplotlib。采用参考实现的严格参数组，30 对标量输入，6 个 64 单元隐藏层和输出层，两个残差块。RMSprop 学习率 0.01，折扣 0.95，回放容量 500，批大小 32，每 200 次更新同步目标网络。控制器根据本地观测正负计算奖励，前 2D 时隙的反馈不入池。采样显式检查时隙 i 的状态与请求动作、i+2D 的奖励与下一状态。半双工时请求可能被拒绝，历史状态记录本地实际发送标志。Nimble 在 2000 个滑动均值之间按 5% 相对阈值暂停或恢复，暂停时仍保留探索。

DR、TDMA 到 AP 单程分别为 5、8 s。Fig. 5(b) 的 ALOHA 为 8 s，5(c) 为 6 s。训练开始前先让其他节点运行 8 个物理时隙，训练时间轴每帧末 X 个时隙归 TDMA。四组 Fig. 5(a) 均用 22 km 发射范围覆盖相距 19.5 km 的两站。dual 上下行隔离，Range 缓存把重叠包全部标为碰撞。single 共享信道，SINR 缓存允许捕获。两组的单包接收都经过原有 BER 检验。

吞吐量按 AP 真实发出的 ACK 目标分类。summary 中 throughput 是末 2000 时隙，all_slots 和 physics 是全程，均扣除预运行。理论值取 p=X/10 时的 p(1−q)+(1−p)max(q,1−q)。single 的理论值仅用于对照。比较脚本核验轨迹、权重、计数和阻发原因。由延迟观测反推实际发送时排除末 10 个尚无反馈的动作。单次种子结果不能替代多种子均值。

## 第 3 阶段

在容器内进入 `/workspace/dr-dlma-ns3/scratch/dr-dlma`。项目使用已编译的 ns-3.46.1 optimized 库。
若在新环境中缺少 Gymnasium，请用指定解释器安装 `env/requirements.txt`。本机已在 `build/pydeps` 安装 Gymnasium，NumPy 来自 dqn-venv。

```bash
bash build_sim.sh
/home/ns3user/dqn-venv/bin/python -Bu tests/test_phy_stack.py
/home/ns3user/dqn-venv/bin/python -Bu tests/test_dynamic.py
```

使用 `bash tests/run_acceptance.sh` 重新构建、执行以上测试及 LeakSanitizer 检查。完整日志保存在 `build/acceptance.log`。

## 节点与时隙

AP 的节点 ID 为 0，其他节点按列表顺序从 1 编号。水声地址由 Aqua-Sim 分配，通过 reset 返回的 addresses 查询。动作、观测和测距索引仅按列表中 DR 的顺序从 0 编号。
每进程只允许一个正在运行的 ns-3 环境。重复 reset 会先销毁原仿真。环境不训练模型，reward 暂为 0，由调用者决定何时结束。

```python
from env.ns3_env import Ns3Env, Station

nodes = [
    Station("dr", (7500, 0, 0)),
    Station("tdma", (-12000, 0, 0), frame_len=10, x_slots=9),
    Station("aloha", (0, 4500, 0), q=0.1, active=False),
]
with Ns3Env(nodes, channel_mode=0) as env:
    obs, info = env.reset(seed=7)
    for k in range(112):
        obs, reward, terminated, truncated, info = env.step([int(k % 10 == 2)])
    print(env.stats())
```

默认参数为时隙 1 s、ModeId 2、preTime 0.05 s、载频 8 kHz、功率 80 W、范围 15000 m、噪声 65 dB。
模式 0 使用两条真实信道，AP 只在上行接收，站点只在下行接收。模式 1 使用一条共享信道，站点可旁听且受半双工影响。
第 2 阶段 MAC 规定 DATA 在前半时隙解码完成、ACK 在后半时隙解码完成。建议使用距离为 1500 m × 时隙秒数的整数倍的链路。非整数时延不会被信道取整，跨出接收窗口的帧仍可能被 MAC 拒绝。

## 观测与统计

每步执行一次 Stop 和 Run，返回前核对桥接对象的 slotSeq。第 k 步按 k−2D 时隙**实际发送**的记录与当前真实 ACK 配对。
有发送记录且收到自己的 ACK 时为 +1，否则为 −1。无发送记录且收到他人 ACK 时为 +2，否则为 −2。初始历史按静默处理。info 中 ack_target 为节点 ID，−1 表示无 ACK。sinr_db 对应本步最后一个有效接收，无信号为负无穷，sinr_valid 同步标记。C 接口无信号返回 NaN。
统计按 PHY 事件累计。collisions 只统计信号缓存提交时具有 COLLISION 状态的帧；sinr_drops 统计 RECEPTION 进入原有 BER 检查后未触发 PHY Rx 的帧。同一次重叠可能产生各一次丢弃。ack_rx 含所有成功接收广播的站点。吞吐量按窗口内 AP 实际 ACK 发送数除以窗口时隙数计算。

## 动态控制

- `set_tdma_mask(node_id, bits)` 的第 i 位表示帧内相位 i，0 恢复 X/Offset。需要彻底停发可用 `set_node_active(node_id, False)`，接收仍保留。
- `set_node_position(node_id, x, y, z)` 修改后续传播使用的坐标。初始 D 根据配置距离计算，移动后用 `measure_delay_slots(dr_idx)` 更新对应 DR 的 D。
- 测距使用同一 AP 的真实下行短控制帧。同步调用期间暂停各节点的业务发送，仿真按整时隙推进，直到收到信标或超时。返回值为扣除发射时长后四舍五入的单程时隙数。可从 stats 读取实际消耗的时隙。已有在途包保持传播，测距期间没有逐步训练输出。建议在业务空窗测距，避免旧反馈与新时延重叠。
- C ABI 及配置字段见 `sim/dr_dlma_sim.h`。常规调用成功返回 0，出现错误返回负值。
