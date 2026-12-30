# DR-DLMA 全协议栈（ns-3.46.1 + Aqua-Sim TG）复现指南

本仓库基于 **ns-3.46.1** 与 **Aqua-Sim TG** 完整水声网络协议栈，结合 **PyTorch** 完整复现了水声深度强化学习 MAC 协议 **DR-DLMA**：

> Xiaowen Ye, Yiding Yu, and Liqun Fu, *"Deep Reinforcement Learning Based MAC Protocol for Underwater Acoustic Networks,"* **IEEE Transactions on Mobile Computing (TMC)**, vol. 21, no. 5, pp. 1625–1638, May 2022.

与仅在 Python 中编写理想碰撞模型或只调用传播时延公式的简化实现不同，本仓库中所有 **DATA、ACK、控制帧与测距信标** 均作为真实 `ns3::Packet` 完整流经 **MAC → 物理层（`AquaSimPhyCmn`）→ 信道与传播模型（`AquaSimChannel` + `AquaSimSimplePropagation`）→ 信号缓存与 SINR/BER 解码 → 能耗模型（`AquaSimEnergyModel`）**，同时保持 **零修改原有 ns-3 / Aqua-Sim 核心类源码**。

---

## 一、DR-DLMA 协议机制说明

### 1. 网络模型与长传播时延挑战

- **三维星型拓扑**：水下分布若干发送节点（分别运行 DR-DLMA、TDMA 或 p-ALOHA），水面布设 1 个接入点（AP）。
- **纯分布式无协作**：水下发送节点之间不交换任何控制信令或训练参数；每个 DR-DLMA 节点仅与 AP 交互（上行发送 DATA、下行监听 AP 广播 ACK，必要时与 AP 交互声学信标测量自身单程时延 $D_i$）。
- **时隙结构**：水声传播速度约为 $c = 1500\text{ m/s}$，节点 $i$ 到 AP 的单程传播时延以时隙长度 $\tau$ 计为 $D_i = \lceil d_i / (c\tau) \rceil$（例如 $d = 7500\text{ m}, \tau = 1\text{ s}$ 时 $D = 5$ 个时隙）。每个时隙划分为：
  - **前半时隙 `[0, τ/2)`**：水下节点发送上行 DATA，AP 接收解码；
  - **后半时隙 `[τ/2, τ)`**：若本时隙 AP 恰成功解码 1 个 DATA，则广播 ACK（携带成功发送者 ID）；若空闲或发生碰撞，AP 保持静默。

### 2. DR-DQN 与明智经验回放（Judicious Experience Replay）

由于水声信道传播极慢，节点在时隙 $t$ 发出动作 $a_t$ 后，DATA 需 $D$ 个时隙到达 AP，ACK 返回又需 $D$ 个时隙，**反馈整整滞后 $2D$ 个时隙**。若每发一包都干等 ACK，信道利用率会急剧恶化。

DR-DLMA 的核心解法如下：
1. **流水线连续决策**：节点在每个时隙 $t$ 都立即根据本地状态 $s_t$ 选择动作 $a_t \in \{0\text{ (Wait)},\; 1\text{ (Transmit)}\}$，空中允许同时存在多个在途分组。
2. **因果配对回放**：时隙 $t$ 收到的观测 $o_t$ 与奖励 $r_t$ 实际上对应的是 **$t - 2D$ 时刻发出的动作 $a_{t-2D}$**。因此，节点先把时隙 $t$ 的状态、动作、当步收到的奖励及后继状态写入环形经验池，在采样训练时严格按**绝对时隙编号**将记录 $i$ 与记录 $i + 2D$ 配对重组为真实因果五元组：
   $$e_i = \bigl(s_i,\; a_i,\; r_{i+2D},\; s_{i+2D}\bigr)$$
   并据此计算 TD 目标更新 8 层残差全连接网络（`QNet`）。

```mermaid
sequenceDiagram
    participant DR as "DR-DLMA 节点 (单程时延 D)"
    participant AP as "水面 AP (真实 PHY/MAC)"
    participant Buf as "经验池 Replay (2D 配对)"

    Note over DR: 时隙 t 前半段：根据 s_t 决策 a_t
    DR->>AP: 经真实 AquaSimPhy/Channel 发送 DATA (耗时 D)
    DR->>Buf: 暂存时隙 t 的 (s_t, a_t)
    Note over AP: 时隙 t+D：单包解码成功则于后半段广播 ACK
    AP-->>DR: 经真实信道广播 ACK (耗时 D)
    Note over DR: 时隙 t+2D 后半段：收到属于 a_t 的观测 o_{t+2D} 与奖励 r_{t+2D}
    DR->>Buf: 存入时隙 t+2D 的 (r_{t+2D}, s_{t+2D})
    Buf->>DR: 采样训练：按绝对槽号严格配对 (s_t, a_t) 与 (r_{t+2D}, s_{t+2D})
```

### 3. 观测编码、奖励与网络结构

- **四种本地观测编码**（由 $t - 2D$ 时刻是否真实发送与当前时隙 $t$ 是否收到真实 ACK 共同决定）：

| $t-2D$ 实际发送状态 | 时隙 $t$ 收到的 ACK 情况 | 观测值 `obs` | 奖励 `reward` | 物理含义 |
| :--- | :--- |---:|---:| :--- |
| 已发送 (`1`) | 收到指向自己的 ACK | `+1` | `1` | 自身发送成功 |
| 已发送 (`1`) | 未收到指向自己的 ACK | `-1` | `0` | 发生碰撞或信道丢包 |
| 未发送 (`0`) | 收到指向他人的 ACK | `+2` | `1` | 自身静默，其他节点成功 |
| 未发送 (`0`) | 未收到任何 ACK | `-2` | `0` | 信道空闲或其他节点互撞 |

- **状态向量**：由最近 $M = 30$ 个对齐的 `(实际发送标志, obs)` 对拼接而成（维度 `60`）。
- **Q 网络（`QNet`）**：`Input(60) → FC(64, ReLU) → FC(64, ReLU) → 2 × ResBlock(64→64) → Linear(2)`，Xavier 正态初始化，RMSprop 优化器（`lr = 0.01`, `gamma = 0.95`, `batch = 32`, `capacity = 500`）。

### 4. Nimble 自适应训练机制

水下设备算力与电池受限，Nimble 通过监测长度为 $N_r = 2000$ 的滑动平均奖励窗口 $U_t$ 实现按需训练：
- **收敛停训**：训练期间若 $|U_t - U_{t-N_r+1}| / U_{t-N_r+1} < 5\%$，记录基准 $U^*$ 并暂停反向传播（仅做前向推理）。
- **变化重训与信标测距**：暂停期间若网络拓扑移动、调度变更或节点增减导致 $|U_t - U^*| / U^* > 5\%$，节点触发**真实声学信标测距**更新自身时延 $D_i$，重置旧回放与探索率 $\epsilon$，立即恢复在线训练。

---

## 二、全栈复现情况与 `dual` / `single` 双模式说明

### 1. 复现完成度与核心特点

本仓库覆盖原论文 **Fig. 5 – Fig. 10** 全部核心实验，累计完成 **204 次 50,000 时隙正式全栈仿真**（3 随机种子 `42, 43, 44`，含 6 次原生 `AquaSimSFama` 全栈握手对照、24 次 Fig. 8 固定策略 Oracle 核验、88 次真实声学信标测距）。

- **真实物理参数**：载频 `8 kHz`、发射功率 `80 W`、环境噪声 `65 dB`、传输范围 `22 km`、OFDM `MODE 2`（QPSK，BER 门限约 `6.8 dB`）、前导码 `0.05 s`、DATA 载荷 `48 B`、单帧时长 `0.05 s`，所有节点能耗均由 `AquaSimEnergyModel` 真实扣减。
- **零侵入式改造**：原有 ns-3 / Aqua-Sim 核心 C++ 文件改动数为 **0**，仅在 `src/aqua-sim-tg/CMakeLists.txt` 中注册新增模块。
- **极速仿真**：C++ 全栈封装为动态库 `libdr_dlma_sim.so` 由 Python `ctypes` 驱动，纯仿真速度达 **55,000+ slots/s**，单次 50,000 时隙全栈训练（含 PyTorch 反向传播）仅需 **14~24 秒**。

### 2. 为什么要同时设计 `dual` 与 `single` 两种模式？

论文理论模型假设**“水下发送节点之间互不干扰，碰撞只发生在 AP，且 AP 广播的 ACK 不会在接收端与其他节点的 DATA 相撞”**；但真实水声信道是全向广播且换能器为半双工的。为了既能**严格对齐论文理论上限**，又能**客观反映真实水声全栈物理层现象**，本仓库原生支持两种信道模式（均走完整真实 PHY/Channel/Propagation）：

| 对比维度 | `dual` 模式（`channel_mode = 0`） | `single` 模式（`channel_mode = 1`） |
| :--- | :--- | :--- |
| **信道拓扑** | 上行 DATA 信道与下行 ACK 信道隔离（AP 仅听上行、发下行；水下节点仅发上行、听下行） | 全网所有节点与 AP 共享同一条全向广播水声信道 |
| **信号缓存与碰撞规则** | `DrDlmaCountedRange`（继承 `AquaSimSignalCacheRange`）：单包完整走 Thorp 衰减与 SINR/BER 校验；多包重叠严格全部判 `COLLISION`（**无捕获效应**） | `DrDlmaCountedSinr`（继承 `AquaSimSignalCacheSINR`）：单包走真实 SINR/BER；多包重叠时按真实信干噪比判定，**允许近远端捕获效应** |
| **节点间旁听与半双工** | 节点之间无 DATA 旁听，不会因听到邻居包而被半双工阻发 | 存在真实邻居 DATA 旁听；当邻居包在时隙边界到达时，节点处于 `RECV` 态会被 `AquaSimMac::SendDown()` **半双工阻发** |
| **核心用途** | **1:1 严格对齐论文 Fig. 5–10 理论上限与算法正确性核验** | **揭示真实水声单信道全栈下的半双工阻发、旁听与捕获效应** |

> **关键物理发现（`dual` vs `single`）**：在 `dual` 模式下，Fig. 5(a) MAE 仅 `0.0107`、Fig. 5(b) MAE 仅 `0.0137`、Fig. 8(a) MAE 仅 `0.0173`，与论文理论上限高度吻合；而在 `single` 模式下，当共线节点间距恰好为整数时隙（如 DR 与 TDMA 相距 `19.5 km = 13 s`）时，一方发出的 DATA 恰好在 13 秒后的时隙起点将另一方置为 `RECV` 忙态，触发真实的半双工阻发效应，甚至会出现 DR 压制 TDMA/ALOHA 独占信道的现象。两口径对照完整记录在 [RESULTS.md](RESULTS.md) 中。

### 3. 全量复现结果速览（详细数据与图表见 [RESULTS.md](RESULTS.md)）

| 实验面板 | 场景描述 | 代表性结果（3 种子均值，50,000 槽） |
| :--- | :--- | :--- |
| **Fig. 5(a)** | 1 DR + 1 TDMA（$X=0\dots10$） | `dual` 全 11 点 MAE = **`0.0107`**（9 点达到 `0.9935–0.9998`） |
| **Fig. 5(b)** | 1 DR + 1 ALOHA（$q=0\dots1$） | `dual` 全 11 点 MAE = **`0.0137`**，精准复现 `1 → 0.5 → 1` V 形曲线 |
| **Fig. 5(c)** | 1 DR + 1 TDMA + 1 ALOHA | `5c1` MAE = `0.0563`，`5c2` MAE = `0.0458`（严格论文 60 维标量编码口径） |
| **Fig. 6** | 5 DR + 2 TDMA + 2 ALOHA（纯分布式） | `dual` 全程 `0.3389` / 末窗 `0.4413`；`single` 全程 `0.4400` / 末窗 `0.4570` |
| **Fig. 7** | 4 同构 DR vs 原生 `AquaSimSFama` | DR-DLMA `0.9728`（`dual`）/ `0.9860`（`single`）包/槽，`8.3 J/包`（单站独占 `Jain≈0.25`）；原生 SFAMA `0.0226` 包/槽，`18.1–18.4 J/包`（DR-DLMA 吞吐为原生 SFAMA 的 **43 倍**） |
| **Fig. 8** | 4 组真实三维坐标传播时延组合 | `8a` MAE = **`0.0173`**（Oracle 对照全 `1.000`）；`8b` 均值 `0.4325–0.4577`（Oracle 静默对照 `~0.540`） |
| **Fig. 9** | 动态移动 / TDMA 掩码变更 / 节点增减 | 9(a) 真实信标测出 `D = 5 → 6 → 7`，末窗恢复至 **`0.9997`**；9(b)/(c) 均实现自适应重训与收敛 |
| **Fig. 10** | Nimble vs 连续训练（18 组配对） | Nimble 总体节省 **`57.82%`** 梯度更新（`377,866` vs `895,788`），吞吐量持平略优（`0.8098` vs `0.8068`） |

---

## 三、代码整体架构、`AquaSimRlBridge` 原理与逐文件说明

### 1. 四层解耦架构图

```mermaid
flowchart TB
    subgraph L4["第 4 层：实验调度、评测与验收 (scratch/dr-dlma/)"]
        T["train.py / run_all.sh"]
        E["experiments/ (Fig. 5–10 批跑、绘图、报告)"]
        TS["tests/ (物理层、隔离、SFAMA、LeakSanitizer)"]
    end

    subgraph L3["第 3 层：纯 PyTorch 算法内核 (scratch/dr-dlma/algo/)"]
        M["model.py (QNet / Learner / 2D Replay)"]
        P["policy.py (Nimble / Controller)"]
        D["distributed.py (多节点独立 LocalAgent)"]
    end

    subgraph L2["第 2 层：跨语言边界 (ctypes <-> C ABI)"]
        PYENV["env/ns3_env.py (Gymnasium Env)"]
        CSIM["sim/dr_dlma_sim.cc (装拓扑 + Simulator::Stop/Run)"]
    end

    subgraph L1["第 1 层：Aqua-Sim 协议栈与低耦合桥接 (src/aqua-sim-tg/model/)"]
        BR["rl/aqua-sim-rl-bridge.{h,cc}<br/>Object::AggregateObject 挂到 Node"]
        MAC["dr-dlma/aqua-sim-mac-dr-*.{h,cc}<br/>DrDlma / DrAp / DrTdma / DrAloha"]
        CORE["原生未改核心：AquaSimNetDevice / PhyCmn / Channel / EnergyModel / SFama"]
    end

    T --> P
    E --> D
    D --> P --> M
    T --> PYENV
    E --> PYENV
    PYENV <== "ctypes: sim_create / sim_step / sim_close" ==> CSIM
    CSIM <--> BR
    MAC <--> BR
    MAC --> CORE
```

### 2. 核心设计：`AquaSimRlBridge` 的作用与工作原理

在传统的 ns-3 强化学习改造中，常见反模式是直接修改 `AquaSimNetDevice`，往里面硬塞几十个 `SetAction`、`GetAckList`、`HostStatus` 等实验专有字段，导致底层核心类臃肿且难以维护。

本仓库完全没有修改 `AquaSimNetDevice`，而是采用 ns-3 原生的 **对象聚合机制（`Object::AggregateObject`）**，将 `AquaSimRlBridge` 设计为挂载在每个学习节点 `Node` 上的独立“数据信箱”：

1. **职责边界**：`AquaSimRlBridge` 继承自 `ns3::Object`，只承载最小化的节点级交互契约——下行动作 `m_action`（`0/1`），以及当前时隙的客观物理层观测快照 `StepStats`（`slotSeq`、`dataSent`、`ackReceived`、`selfSuccess`、`ackTargetId`、`lastSinrDb`、`energyJ`）。
2. **解耦挂载**：在 `sim/dr_dlma_sim.cc` 创建学习节点时，执行 `node->AggregateObject(bridge)`，把桥接对象直接绑定到 `Node` 上（与 ns-3 挂载 `MobilityModel` 的方式完全一致）。
3. **单步协同闭环**：
   - Python 调用 `env.step(actions)` → 经 `ctypes` 进入 C++ `sim_step()`；
   - `sim_step()` 将动作写入各 DR 节点的 `bridge->SetAction(action)`，然后调用 **`Simulator::Stop(slotLen); Simulator::Run();`** 让真实协议栈推进整整 1 个时隙并暂停；
   - 时隙起点，协议层的 `AquaSimMacDrDlma::StartSlot()` 通过 `GetDevice()->GetNode()->GetObject<AquaSimRlBridge>()` 取出动作决定是否构造真实 DATA 包调用 `SendDown()`；时隙后半段收到真实 ACK 时，在 `OnFrame()` 中调用 `bridge->RecordAck()` 和 `bridge->RecordReception(sinr)` 写入客观结果；
   - `Simulator::Run()` 返回后，`Advance()` 一次性读取 `bridge->GetStepStats()`，按 $2D$ 滞后队列映射为观测值 `{+1, -1, +2, -2}` 返回给 Python。

这样做带来了三个直接好处：**① 原生协议栈零污染**；**② MAC 层不需要写任何 `Simulator::Stop` 控制逻辑，保持纯粹的网络协议代码**；**③ 未来更换强化学习算法或扩展新状态字段（如队列长度、剩余能量）时，无需触碰底层 `NetDevice`/`PHY`**。

---

### 3. 逐文件功能清单

#### A. ns-3 模块侧新增与改动（`src/aqua-sim-tg/`）

| 文件路径 | 类型 | 功能说明 |
| :--- | :--- | :--- |
| [src/aqua-sim-tg/CMakeLists.txt](../../src/aqua-sim-tg/CMakeLists.txt) | 修改（唯一改动的原生文件） | 仅追加注册了以下 7 对新增的 `.cc`/`.h` 文件，使其编入 `libns3.46.1-aqua-sim-tg` 动态库 |
| [model/rl/aqua-sim-rl-bridge.h](../../src/aqua-sim-tg/model/rl/aqua-sim-rl-bridge.h) / [.cc](../../src/aqua-sim-tg/model/rl/aqua-sim-rl-bridge.cc) | 新增 | 节点级 RL 数据桥接对象（`ns3::AquaSimRlBridge`），通过 `AggregateObject` 挂载到 `Node`，负责传递动作、记录每时隙收发状态/ACK/SINR/能耗 |
| [model/dr-dlma/dr-dlma-header.h](../../src/aqua-sim-tg/model/dr-dlma/dr-dlma-header.h) / [.cc](../../src/aqua-sim-tg/model/dr-dlma/dr-dlma-header.cc) | 新增 | 真实 MAC 帧头（继承 `MacHeader`），封装帧类型（`DATA`/`ACK`）、源节点 ID、ACK 目标 ID 与发射时隙序号 `txSlotSeq` |
| [model/dr-dlma/aqua-sim-mac-dr-slotted.h](../../src/aqua-sim-tg/model/dr-dlma/aqua-sim-mac-dr-slotted.h) / [.cc](../../src/aqua-sim-tg/model/dr-dlma/aqua-sim-mac-dr-slotted.cc) | 新增 | 所有时隙协议的公共基类（负责 1 秒时隙时钟 `Tick()`、半时隙收发窗口检查、`Active` 启停控制、真实 `Packet` 构造与 `SendDown()`/`RecvProcess()`）；内部还派生了 `DrDlmaPhyCmn` 以在 `t=0` 预初始化原生 OFDM 调制参数 |
| [model/dr-dlma/aqua-sim-mac-dr-dlma.h](../../src/aqua-sim-tg/model/dr-dlma/aqua-sim-mac-dr-dlma.h) / [.cc](../../src/aqua-sim-tg/model/dr-dlma/aqua-sim-mac-dr-dlma.cc) | 新增 | DR-DLMA 节点 MAC：每时隙起点从 `AquaSimRlBridge` 读取动作发送真实 DATA，收到真实 ACK 后写回 `Bridge` |
| [model/dr-dlma/aqua-sim-mac-dr-ap.h](../../src/aqua-sim-tg/model/dr-dlma/aqua-sim-mac-dr-ap.h) / [.cc](../../src/aqua-sim-tg/model/dr-dlma/aqua-sim-mac-dr-ap.cc) | 新增 | AP 节点 MAC：前半时隙统计经 PHY 解码通过的 DATA 包，若恰收到 1 个有效包，则在后半时隙起点广播真实 ACK |
| [model/dr-dlma/aqua-sim-mac-dr-tdma.h](../../src/aqua-sim-tg/model/dr-dlma/aqua-sim-mac-dr-tdma.h) / [.cc](../../src/aqua-sim-tg/model/dr-dlma/aqua-sim-mac-dr-tdma.cc) | 新增 | 共存 TDMA 节点 MAC：支持按 `FrameLen`/`X`/`Offset` 或运行时动态 `SlotMask` 位掩码在对应时隙发送真实 DATA |
| [model/dr-dlma/aqua-sim-mac-dr-aloha.h](../../src/aqua-sim-tg/model/dr-dlma/aqua-sim-mac-dr-aloha.h) / [.cc](../../src/aqua-sim-tg/model/dr-dlma/aqua-sim-mac-dr-aloha.cc) | 新增 | 共存 p-ALOHA 节点 MAC：使用独立随机流每时隙以概率 `Q` 发送真实 DATA |

#### B. 实验工程侧：仿真封装与环境层（`scratch/dr-dlma/sim/` & `env/`）

| 文件路径 | 功能说明 |
| :--- | :--- |
| [sim/dr_dlma_sim.h](sim/dr_dlma_sim.h) | C ABI 头文件，定义 `SimNode`、`SimConfig`、`SimStats` 结构体及 10 个导出 C 函数（创建、步进、改坐标、改 TDMA 掩码、启停节点、声学信标测距、统计查询、销毁） |
| [sim/dr_dlma_sim.cc](sim/dr_dlma_sim.cc) | 全栈 ns-3 场景装配与步进核心：配置 `AquaSimHelper`、`dual`/`single` 信道、`DrDlmaCountedRange`/`Sinr` 碰撞计数缓存、通过 `Simulator::Stop/Run` 步进仿真、实现真实声学信标测距 `SendBeacon()` |
| [sim/sfama.cc](sim/sfama.cc) | Fig. 7 原生 `ns3::AquaSimSFama` 全栈对照程序：在相同星型拓扑与物理参数下运行真实 RTS/CTS/DATA/ACK 握手，通过自定义 `SfamaEndpoint` 核对上层交付包、时延与能耗 |
| [env/ns3_env.py](env/ns3_env.py) | 基于 `ctypes` 加载 `build/libdr_dlma_sim.so` 的标准 Gymnasium 环境 `Ns3Env`，提供 `reset()`、`step()`、`stats()`、`set_node_position()`、`set_tdma_mask()`、`set_node_active()`、`measure_delay_slots()` 与 `close()` |
| [env/requirements.txt](env/requirements.txt) | Python 环境依赖清单（Gymnasium 等） |

#### C. 实验工程侧：算法层（`scratch/dr-dlma/algo/`）

| 文件路径 | 功能说明 |
| :--- | :--- |
| [algo/model.py](algo/model.py) | 算法核心数据结构与模型：`Config` 超参配置、8 层残差 `QNet`、带探索缓存与目标网络同步的 `Learner`、按绝对槽号校验 $2D$ 因果配对的 `Replay` |
| [algo/policy.py](algo/policy.py) | `Nimble` 自适应停训/重训控制器（2000 窗、5% 阈值）与单智能体因果闭环 `Controller` |
| [algo/distributed.py](algo/distributed.py) | 多智能体严格隔离封装 `LocalAgent`（为每个 DR 节点分配独立 `MT19937` 随机流、独立网络/优化器/经验池/Nimble）及连续训练对照 `AlwaysTrain` |
| [algo/plot.py](algo/plot.py) | 单次训练的吞吐量滑动平均收敛曲线绘图工具 |

#### D. 实验工程侧：训练入口、批跑与报告（`scratch/dr-dlma/` & `experiments/`）

| 文件路径 | 功能说明 |
| :--- | :--- |
| [train.py](train.py) | 单次实验命令行入口，支持 Fig. 5(a)/(b)/(c) 与 Fig. 8(a)/(b)、`dual`/`single`、`--no-trace`、结果 `summary.json` 与权重 `policy.pt` 保存 |
| [compare_fig5a.py](compare_fig5a.py) | 从 Fig. 5(a) 轨迹重算 AP 吞吐量、碰撞与半双工阻发对比表（阶段四验收诊断脚本） |
| [experiments/run_fig5_fig8.py](experiments/run_fig5_fig8.py) | Fig. 5 全量扫点 + Fig. 8 四组时延 + 10 组 `dual`/`single` 对照的多进程并发批跑脚本（支持 SHA-256 指纹断点续跑） |
| [experiments/check_fig8.py](experiments/check_fig8.py) | Fig. 8 独立固定策略 Oracle 对照（8a 互补发包 / 8b 静默），用于验证全栈 ns-3 信道理论可达上限 |
| [experiments/plot_fig5_fig8.py](experiments/plot_fig5_fig8.py) | 汇总 Fig. 5 & Fig. 8 多种子 CSV 并绘制 `fig5.png`、`fig8.png`、`dual_single.png` |
| [experiments/scenes.py](experiments/scenes.py) | 统一定义 Fig. 6、Fig. 7、Fig. 9(a)/(b)/(c)、Fig. 10 的拓扑坐标、竞争节点配置与动态事件时间表 |
| [experiments/full_stack.py](experiments/full_stack.py) | Fig. 6/7/9/10 的多智能体与动态事件主驱动循环（含移动/掩码/启停事件触发、16 槽排空与真实信标测距、Jain 公平性计算、SFAMA 子进程调用） |
| [experiments/run_final.py](experiments/run_final.py) | Fig. 6/7/9/10 全部 54 组正式实验的多进程并发执行与断点续跑脚本 |
| [experiments/final_metrics.py](experiments/final_metrics.py) | 只读审计与统计汇总模块：校验所有种子完整性，派生 Fig. 6/7/9/10 汇总表 |
| [experiments/final_plots.py](experiments/final_plots.py) | 绘制 `fig6.png`、`fig7.png`、`fig9.png`、`fig10.png` |
| [experiments/report_final.py](experiments/report_final.py) | 整合两阶段全部数据并自动生成最终中文实验报告 [RESULTS.md](RESULTS.md) |

#### E. 构建、一键复跑与自动化验收测试（`scratch/dr-dlma/` & `tests/`）

| 文件路径 | 功能说明 |
| :--- | :--- |
| [build_sim.sh](build_sim.sh) | 编译 `sim/dr_dlma_sim.cc` 生成 `build/libdr_dlma_sim.so` |
| [build_sfama.sh](build_sfama.sh) | 编译 `sim/sfama.cc` 生成 `build/sfama` 原生 SFAMA 对照可执行文件 |
| [run_docker.sh](run_docker.sh) | 自动检测并在 Docker 容器内构建及运行单次 `train.py` |
| [run_all.sh](run_all.sh) | 一键全量复现脚本（支持 `--quick` 快速冒烟模式与正式全量模式） |
| [dr-dlma-check.cc](dr-dlma-check.cc) | 阶段二 C++ 侧独立 PHY/MAC 连通性冒烟检查程序 |
| [tests/test_phy_stack.py](tests/test_phy_stack.py) | 物理层 5 项硬验收测试（$2D$ 滞后、真实碰撞、空闲槽抓取 1.0、多轮 Reset 一致性、5000 步速度基准） |
| [tests/test_dynamic.py](tests/test_dynamic.py) | 扩展集成测试（Gymnasium `check_env`、双/单信道隔离与旁听、半双工碰撞、动态移动+声学信标测距、动态 `Active`） |
| [tests/reset_lsan.cc](tests/reset_lsan.cc) | C++ LeakSanitizer 压力测试（连续 100 次创建/步进/销毁，验证 0 内存泄漏） |
| [tests/run_acceptance.sh](tests/run_acceptance.sh) | 一键重建动态库并运行上述全部底层验收测试 |
| [tests/test_agents.py](tests/test_agents.py) | 多智能体严格隔离测试（验证邻居行为不影响本地决策、更新与权重） |
| [tests/check_sfama.py](tests/check_sfama.py) | 原生 SFAMA 四条链路逐一单跑握手与上层交付回归校验 |
| [tests/test_sweep.py](tests/test_sweep.py) | Fig. 5 & Fig. 8 批量结果、权重哈希、物理统计与汇总表一致性审计 |

---

## 四、快速构建与复现步骤

### 1. 编译精简版 ns-3.46.1（首次部署）

在 Linux / Docker 容器中的仓库根目录执行（仅编入水声仿真必要模块以大幅缩短编译时间）：

```bash
./ns3 configure --build-profile=optimized --disable-examples --disable-tests \
  --enable-modules=core,network,mobility,energy,internet,applications,traffic-control,stats,aqua-sim-tg
./ns3 build
```

### 2. 编译仿真驱动并运行底层验收

```bash
cd scratch/dr-dlma
bash tests/run_acceptance.sh   # 编译 libdr_dlma_sim.so + 物理层/动态/LeakSanitizer 全项验收
bash build_sfama.sh            # 编译原生 AquaSimSFama 对照程序
```

### 3. 一键快速检查与完整复现 Fig. 5–10

```bash
# 快速全流程冒烟测试（几分钟内跑通 Fig. 5–10 全链路）
bash run_all.sh --quick

# 正式全量复现（3 种子 × 50,000 槽，共 204 组正式实验并自动生成 RESULTS.md 与全部图表）
bash run_all.sh
```

更详尽的各阶段分步命令、指标定义与全部实验数据请参阅 [README.md](README.md) 和 [RESULTS.md](RESULTS.md)。
