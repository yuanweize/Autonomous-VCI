# 硬件设计详解

[M4-U p7 · HOLD](../../integration/candidates/I4-E5-M4/M4U/) · [TAIL13-r1](../../integration/candidates/I4-E5-M4/M4U/HARNESS.md) · [r19-b A-b](../../integration/candidates/I4-E5-M4/M4U/review/A-b.csv) · 板位及引脚冻结。仅断电试装。

**Autonomous-VCI · I4-E5 r19 / hostlink 0.4.0**  
[English](DESIGN-GUIDE.md) · [元器件参考](COMPONENT-ATLAS.zh-CN.md) · [引脚与网络参考](PIN-NET-REFERENCE.zh-CN.md) · [板面地图](BOARD-MAP.zh-CN.md)

本手册从汽车通信接口（VCI）的系统架构出发，沿电源、信号、连接器和控制策略解释整块电路板为什么这样设计。无论读者是硬件工程师、嵌入式开发者，还是首次阅读多总线汽车原理图，都可以使用本页理解设计，再通过配套参考手册定位任意器件及焊盘。

> **工程范围：** 本页对应冻结版 r19 设计。整机尚未完成首件制造、上电及实车验证；公开工程仍为 **HOLD**。文中电压、时序、性能是设计参数、计算或仿真结果，并非实物测量数据。推荐从离线模拟器开始；涉及实物前必须满足[验证与发布门槛](../VALIDATION.md)。

<img src="../media/r19-hero-front.jpg" alt="Autonomous-VCI r19 实际布局的元器件和主控模块" width="100%">

## 01 · 系统架构

VCI 在诊断应用与车辆电子控制单元的物理通信链路之间建立接口。它不是 ECU 刷写器、万能车辆协议解码器，也不是整车控制器。本设计将**车辆传输层、嵌入式策略、主机传输层和电源域**分开处理。

```mermaid
flowchart LR
  subgraph V["车辆侧 · GND"]
    direction TB
    H["13 芯固定线尾 / 适配线"]
    CA["U2 · CAN A 物理层"]
    CB["U3 · CAN B 物理层"]
    K["U5 · K 线物理层"]
    E["T1 + U6 · 以太网物理层"]
    H <--> CA
    H <--> CB
    H <--> K
    H <--> E
  end
  subgraph B["嵌入式主板 · GND"]
    direction TB
    G["U4 / U9 · 硬件发送门控"]
    M["U1 · ESP32-S31<br/>CAN / UART / 以太网 MAC"]
    S["会话监督<br/>电气及客户端状态"]
    P["协议 / 服务策略"]
    I["本地 API 与仪表盘"]
    W["Wi-Fi SoftAP"]
    G <--> M
    M <--> S <--> P <--> I
    I <--> W
    U["U10 · 独立看门狗"] -.-> M
    S -.-> G
    S -.-> E
  end
  subgraph HST["主机侧 USB 隔离岛 · GND_USB"]
    direction TB
    USB["J1 · USB-C USB 2.0"]
  end
  CA <--> G
  CB <--> G
  K <--> G
  E <--> M
  USB <-->|跨隔离屏障传输信号| ISO["U13 · USB 隔离器"]
  ISO <--> M
  W <--> Client["本地浏览器或主机应用"]
  USB <--> Client
```

*逻辑关系图，不是接线图。接收信号直接到 U1，U4/U9 门控的是发送逻辑。实际电气关系必须以原理图和 PCB 为准。*

| 设计决策 | 工程目的 | 需要理解的取舍 |
| --- | --- | --- |
| 单主控、独立物理层收发器 | 共享软件，同时适应不同总线电气特性 | CAN FD、K 线、以太网是独立电路，不是更换界面文字就能新增协议 |
| 带识别档案的固定线尾 | 不同车辆和适配线的针脚分配可能不同 | 适配线身份与审核后的线束定义必须一致；渲染图不是端子接线图 |
| USB 功能隔离 | 减少主机与车辆之间的非预期接地通路 | 数据和备用供电都要跨隔离屏障传输，实际效果还取决于 PCB 与结构布局 |
| 两种可选的本地主机链路 | 有线或无线访问同一类本地界面 | 受供电策略约束，USB 网络已配置时与 Wi-Fi 热点二选一 |
| 故障默认静默 | 复位和软件异常时不应自动驱动车辆输出 | 上下拉电阻、逻辑门、收发器待机、独立看门狗共同配合软件会话控制 |
| 共享、可移植 C 核心 | 不依赖实物也能开发和测试策略 | 先通过主机仿真再考虑目标机开发；软件仿真不等于实物验收 |

## 02 · 如何阅读原理图、PCB 与器件编号

[可编辑原理图](../../integration/candidates/I4-E5-M4/integration/board/i4.kicad_sch)、[PCB 布局](../../integration/candidates/I4-E5-M4/integration/board/i4.kicad_pcb)、[焊盘网络导出](../../integration/candidates/I4-E5-M4/integration/board/pads.csv)、[板级 BOM](../../integration/candidates/I4-E5-M4/integration/board/bom.csv)和[当前 r19-b 采购 BOM](../../integration/candidates/I4-E5-M4/DFM/assembly/JLC-BOM-r19-b.csv)分别回答不同问题：

| 要查什么 | 从哪里查 |
| --- | --- |
| 电气上连接到哪里 | 原理图网络及经过核对的 PCB 焊盘关系 |
| 设计选用的器件和封装 | PCB 封装 + r19-b BOM；采购前还需核实型号和来源 |
| 物理上在哪 | PCB Editor 和[板面地图](BOARD-MAP.zh-CN.md)，而非仅靠外观渲染图 |
| 是否装配、空焊或不连接 | [元器件参考](COMPONENT-ATLAS.zh-CN.md)、[引脚与网络参考](PIN-NET-REFERENCE.zh-CN.md)、BOM 与 CAD |
| 功能是否经过验证 | [验证记录](../VALIDATION.md)，不能仅以数据手册或 CAD 导出成功来判断 |

建议使用与工程相容的 KiCad 版本（历史检查使用 10.0.7）。在 PCB Editor 中高亮一个网络或仅显示相关铜层，再到原理图中寻找同名网络和关联符号。**U2** 是元件实例编号，**U2.7** 是该实例的第 7 焊盘，`AH` 是网络名，不是电压值，也不是外部接插件的端子编号。原理图相距很远的同名网络在逻辑上仍然连接。

从配套参考的交叉核对可知：工程包含 **184 个参考位号**，其中 154 个计划装配元件、16 个线尾焊接位（实际携带 13 根芯线）、13 个设计特征、1 个 DNP。原理图与 PCB 的 595 个唯一数字或字母编号的（位号、引脚号）键一致；612 个带编号实物焊盘、20 个无编号钢网特征、6 个非镀通孔合计 638 个物理焊盘对象。这些是 CAD 对象统计，不是采购元件数量，也不应与 FAB 文档的 632 个 CAM 网络属性计数混淆。

常见位号：**U** 集成电路或模块；**R** 电阻；**C** 电容；**D** 二极管或 LED；**Q** 晶体管；**L** 电感；**T** 变压器；**F** 保险器件；**Y** 晶振；**J** 连接器或单线焊接位；**TP** 测试点；**H** 机械安装孔。DNP 表示当前装配方案故意不贴装，NC 表示未分配电气连接。二者都不表示允许自行短接或改作其他用途。

### 三个实际原理图追踪例子

1. **CAN A 信号：** U2 的 7 脚 CANH 为 `AH`，6 脚 CANL 为 `AL`，相同网络到达线尾焊接位 J106/J114；D5 连接两条线及板侧 GND，承担总线防护。U1 的发送逻辑经 U4 门控后由 `TXA` 到 U2.1；U2.4 则直接以 `TWAI0_RX` 送回 U1。这正是 CAN 控制器与物理层收发器的区别。
2. **USB 信号：** J1 正反插方向的 D+/D− 汇入 `HUSB_DP/HUSB_DM`、到 U13 主机侧；U13 设备侧的 `USB_DP/USB_DM` 再到 U1。两组差分对功能相近，但并不意味着它们的地可以相连。
3. **电压观测：** R100 为 150 kΩ、R101 为 10 kΩ，在 `PROT` 与板侧 `GND` 之间组成分压器，输出 `VIN_ADC` 接 U1 的 ADC。理想关系为 VIN_ADC = PROT/16，例如数学模型中 PROT=12.0 V 对应 0.75 V。实际还受电阻容差、ADC 特性与瞬态影响。这是设计计算示例，不是探测或上电指导。

**文档勘误：** 历史 [vl_session.h](../../integration/candidates/I4-E5-M4/hostlink/core/vl_session.h) 注释把 TP8/TP9 写成了有线调试控制台的位置，但冻结 r19 的[焊盘网络导出](../../integration/candidates/I4-E5-M4/integration/board/pads.csv)明确显示 TP3=`UART_RX`、TP4=`UART_TX`、TP8=`USB_SJ_DN`、TP9=`USB_SJ_DP`。以原理图及 PCB 为准；本手册不会修改冻结固件。不可将旧注释当作探测接线指引，任何调试访问及实物接线属于专业台架验收流程。

## 03 · 电源架构与保护

两组名义 5 V 电源向同一板级供电树提供输入。主机 USB 隔离岛有独立的地，主板始终使用板侧地。因此，USB 可以通过隔离转换器为板上电子电路提供备用能量，但不是车辆供电电源。

```mermaid
flowchart TB
  V["车辆侧 · BAT"] --> F["F1 保险 · FUSED"]
  F --> D["D2 防反接串联二极管 · PROT"]
  F -.-> TVS["D1 瞬态抑制 → GND"]
  D --> BUCK["U7 LM5164 + L1 · 5 V CAR5"]
  VG["线束 VGND"] --> RET["F2 · 板侧 GND"]
  USB["J1 · 名义 5 V VBUS · GND_USB"] --> EF["U11 eFuse · VBUS_P"]
  EF --> IS["U14 UCC33420 · 隔离 DC/DC"]
  IS -->|跨隔离屏障| IU["USB_ISO · 板侧 5 V"]
  BUCK --> MUX["U12 TPS2121 · 电源优先选择"]
  IU --> MUX
  MUX --> SYS["SYSIN"]
  SYS --> B3["U8 TPS62160 + L2"]
  B3 --> VDD["VDD33 · 3.3 V 逻辑电源"]
  VDD --> LOAD["U1、逻辑电路和 PHY 逻辑域"]
  BUCK --> CAN["CAR5 供 CAN 收发器 VCC"]
  MUX -.->|PWR_ST| MCU["U1 策略与观测"]
  D -.->|VIN_ADC 分压| MCU
  EF -.->|U13 V1OK| MCU
```

| 功能电路 | r19 实际元件 / 网络 | 设计目的 |
| --- | --- | --- |
| 车辆输入防护 | F1、D1 SMBJ24CA、D2 ES1D、F2；`BAT/FUSED/PROT/VGND/GND` | 限制故障能量与反向电流风险，保护供电转换路径 |
| 车辆降压 | U7 LM5164、L1、输入/输出电容及反馈网络；`PROT → CAR5` | 得到车辆侧 5 V 电源 |
| USB VBUS 保护 | U11 TPS25200、R114–R116；`VBUS → VBUS_P` | 对主机侧电源进行保护与限流 |
| 隔离备用供电 | U14 UCC33420；`VBUS_P → USB_ISO` | 在不直接连接两侧地的情况下，跨屏障传递备用能量 |
| 电源优先选择 | U12 TPS2121、阈值及状态电阻；`CAR5 / USB_ISO → SYSIN` | 优先使用车辆供电，在允许条件下切换至 USB 备用供电并报告来源 |
| 逻辑降压 | U8 TPS62160、L2、反馈与输出电容；`SYSIN → VDD33` | 得到供主控和逻辑电路使用的 3.3 V 电源 |

D10 连接 CAR5 电源，D11 连接 VDD33，独立 LED 网络驱动 D12。灯光只能提供局部电路状态信息，不能证明总线兼容或隔离通过验收。

R10/R14 提供收发器待机默认状态，R18/R26 令发送禁止信号默认处于高电平，R49 将以太网 PHY 保持在复位，R133 保持辅助激活输出关闭。输入保护、电源选择、默认静默和软件互锁共同工作，彼此不能替代。

### 为什么要把供电预算写入软件

U14 的数据手册在规定条件下给出最高 1.5 W 输出功率，以 5 V 计算，**1.5 W ÷ 5 V = 0.30 A**。隔离备用供电并不是无限容量的 5 V 电源，预算还要考虑转换损耗、温度降额、USB 隔离器和主控无线负载。项目的[功耗计算](../../integration/candidates/I4-E5-M4/evidence/power-budget-e5.txt)明确标记了假设条件。

| 状态（设计策略） | 主机链路与供电限制 |
| --- | --- |
| 仅车辆电源 | 可使用无线链路，但历史镜像另有射频发射功率上限 |
| USB 存在，但网络功能未被主机配置 | 可以使用 SoftAP，并受 USB 供电预算约束 |
| USB 存在，同时车辆以太网 PHY 活跃 | 更严格限制无线发射功率，避免备用供电超载 |
| USB 网络已被主机配置 | 关闭 SoftAP，不允许有线与 Wi-Fi 同时开启 |

[策略源码](../../integration/candidates/I4-E5-M4/hostlink/core/vl_policy.c)与[供电计算说明](../../integration/candidates/I4-E5-M4/hostlink/docs/POWER.md)展示了功耗预算如何转化为软件限制。其中 M1 仅 USB 工况的最坏主机侧电流计算值约 533 mA，已超过 500 mA 的 USB 2.0 假设；M3 起动切换工况最坏值约 604 mA，高于记录中的 U11 最低限流 590 mA。这些是待验证事项，并不意味着更换 USB 端口或线缆便可放行。环境温度、供电瞬态等都需要台架实测。稳压器件本身的 100 V 额定值也不能证明整机适用于 24 V、48 V 或任意过压瞬态环境。

### 功能隔离与地的区别

- **GND_USB：** J1 主机侧外壳及地、U11、U13/U14 主机侧使用该域。
- **GND：** 主板供电返回和车辆侧接口使用该域，U13/U14 板侧同样归属此域；线束 VGND 经 F2 与此域关联。
- **CHASSIS：** J104 是单独命名的焊接位，R5 为 DNP，13 芯线尾定义没有携带 J104。不能将它默认为另一条回流导体。
- U13 跨隔离屏障传输 USB 信号，U14 跨屏障传递能量。不应自行在这两个地之间添加铜桥。

[隔离几何审计](../../integration/candidates/I4-E5-M4/evidence/isolation-e5.txt)的最小封装外间隙为 0.60 mm，仅说明**功能隔离设计几何**，既不是安全隔离认证，也不代表整机爬电距离、耐压或用户防护符合某项正式标准。背面 ENIG 标志开窗只是有意露出的板侧 GND 铜面，不是测试点。

## 04 · 车辆侧物理通信接口

[线束定义](../../integration/candidates/I4-E5-M4/DFM/harness/loom-e5.csv)区分了板上的 16 个线尾焊接位与实际 13 芯线束。外壳插头渲染中的凹腔和触片为外观包络，不是精确供应商端子接线图。每种应用必须使用经过设计审核的适配线及识别档案；并不是所有信号都会转接到每种车辆的插口。

### CAN A 与 CAN B

ESP32-S31 提供数字 CAN 控制器，U2/U3 TCAN1044AV 则把控制器的逻辑信号转换成物理差分 CAN 总线信号。r19 的 VCC 为 CAR5、VIO 为 VDD33，选用 V 型收发器以支撑 3.3 V 逻辑接口；各通道分别具有 STB 待机脚。D5/D6 分别用于总线防护，B 通道经 R22/R23 对应 B2/B10。两条 CAN 是独立的硬件路径。

经典 CAN 与 CAN FD 的主要区别处于数据链路层；选择支持 CAN FD 的收发器并不意味着任何车型、速率及诊断协议都已获得兼容性证明。现实总线还存在既定的终端匹配结构，盲目改变终端电阻可能影响整个网络。本设计将车辆模式与台架夹具模式区分。参考 [TI TCAN1044A-Q1 系列](https://www.ti.com/product/TCAN1044A-Q1)。

### K 线

U5 L9637 为汽车单线串行接口收发器，逻辑域使用 VDD33，车辆侧电源网络为 `K_VS`。U9 门控发送请求，使 `K_SAFE` 到 U5；R20 连接 K_ISO 与线尾 K7，D7 用于抑制瞬态。D30/D31 关联 PROT、K_ISO 与 K_VS，故障计算记录说明为什么总线引脚与供电之间的电位关系需要受控。L9637 的独立 LI 接地、LO 为 NC，因此本设计**没有实现独立 L 线发送通道**。参考 [ST L9637 器件资料](https://www.st.com/en/automotive-analog-and-power/l9637.html)及[故障计算](../../integration/candidates/I4-E5-M4/evidence/faults-e5.txt)。

### 以太网

U6 LAN8742A 使用 RMII 数字数据与时钟、MDC/MDIO 管理线连接主控的以太网 MAC；Y1 是 PHY 时钟设计中使用的 25 MHz 晶振，REFCLKO 提供参考时钟路径。线缆侧采用 T1 Bourns PT61017PEL 磁性器件、耦合电容与四条以太网线尾网络。R40–R43 构成 PHY 侧阻抗网络，具体拓扑以原理图为准。目标传输方式为 100BASE-TX，PHY 默认处于复位，受会话监督控制。DoIP 等上层协议与以太网物理链路不是同一回事；不能据此推断所有原厂软件或车辆协议已经可用。参考 [Microchip LAN8742A](https://www.microchip.com/en-us/product/LAN8742A)。

### 检测、适配线身份及受控辅助输出

KEY_IN 分压进入 ID_ADC，软件据此与预定义适配线档案进行比对；PROT 则单独通过 VIN_ADC 观测。Q30/Q31 形成受控高侧辅助输出，ACT_ADC 提供反馈，软件结合授权档案、会话策略、输出条件、读回与故障互锁决定状态。辅助输出并非通用电源。其默认状态、负载、故障响应与适用范围仍属于台架验收事项。这里不提供车辆唤醒、激活或刷写操作指令。

## 05 · 主机通信与失效静默机制

USB-C 是一种连接器形态。J1 使用 USB 2.0 差分信号及两路 Type-C CC 电阻（R2/R3）；不宣称具备 USB-PD 协商控制器或 SuperSpeed 数据通道。U13 ISOUSB211 支持 High-Speed USB 信号，主机网络功能采用 CDC-NCM。USB 信号速率、网络吞吐量与操作系统驱动兼容性是不同问题，必须进行真实枚举、平台和传输测试。

U1 采用 ESP32-S31-WROOM-3-N16R16V，负责嵌入式计算与本地 Wi-Fi。该模块选用 16 MB Flash + 16 MB PSRAM；模块集成 USB、CAN FD 控制器及以太网 MAC 等能力，但不代表所有外设均已开放，也不是每项芯片特性都在本项目使用。查看 [Espressif 官方模块手册](https://documentation.espressif.com/esp32-s31-wroom-3_wroom-3u_datasheet_en.pdf)与[固件板级绑定](../../integration/candidates/I4-E5-M4/hostlink/firmware/main/board.h)。

软件按职责分层，不允许不受信任的用户请求直接控制 GPIO：

| 层次 | 职责 |
| --- | --- |
| `hostlink/firmware/main` | GPIO、外设驱动、通信传输、USB 网卡、Wi-Fi AP、HTTP |
| `hostlink/core` | 可移植电源策略、会话监督、传输封装与服务分类 |
| `hostlink/ui` | 冻结嵌入式界面及独立现代化主机预览界面 |
| `hostlink/host` | 离线模拟器、合成诊断数据与可重复的软件测试 |

- 硬件 U4 为 CAN 发送逻辑加入 OR 门，INHIBIT 为高时两路发送端保持隐性；U9 为 K 线发送路径串联门控。
- 待机脚、PHY 复位等约束物理层活动，不只依靠界面显示。
- U10 TPS3430 窗口看门狗在适用条件下独立监测控制循环，并能使主控 EN 进入复位，重新回到硬件默认状态。
- 会话监督结合供电、适配线身份、客户端存活、总线状态、验收等级等条件，发生故障或状态不一致时结束已授权会话。
- 可移植核心对诊断服务进行分类，并区分维护类操作。初学者建议采用只读方式理解数据。存在 CAN 控制器或以太网透传，并不授权 不受限制的发送、绕过车辆认证、清除故障、编码或刷写 ECU。

[会话监督源码](../../integration/candidates/I4-E5-M4/hostlink/core/vl_session.h)区分验收等级和硬件安全默认状态；[车辆范围说明](../../integration/candidates/I4-E5-M4/hostlink/docs/VEHICLES.md)记录设计支持与边界，而非实车兼容性证明。固件电气绑定以 r18 为基础，r19 的身份识别与丝印修改没有改变相关网络。

## 06 · 六层 PCB 的工程逻辑

<img src="../media/r19-copper-layers-grid.jpg" alt="真实 KiCad 布局的六个铜层以及各自工程用途" width="100%">

本板尺寸 72.2 × 60 mm，将信号布线、电源分布与电流返回路径分层布局。[制板要求](../../integration/candidates/I4-E5-M4/DFM/FAB-NOTES.md)给出的是建议叠层，并非已经获得板厂回签的结果。

| 层 | KiCad 名称 | 用途 |
| --- | --- | --- |
| L1 | F.Cu | 元器件面信号、USB 和 MDI 差分线段 |
| L2 | In1.Cu | 板侧 GND 平面及隔离岛 GND_USB 区域 |
| L3 | In2.Cu | VDD33 平面及部分信号 |
| L4 | In3.Cu | CAR5/USB_ISO 平面及部分信号 |
| L5 | In4.Cu | 地参考平面 |
| L6 | B.Cu | 底面信号，无贴装元件 |

地平面为信号提供返回路径，不是简单的空闲铜箔。高频返回电流倾向于沿邻近参考平面流动；信号换层、参考平面划分和跨越隔离缝隙均会影响阻抗与电磁辐射。设计的 USB 差分阻抗目标为 **90 Ω，以太网为 100 Ω**，它们不是实测阻抗；部分内层以太网线段已标记为非受控阻抗待审核项。不能为了让铜层视觉效果更漂亮而随意修改覆铜或隔离禁区。

当前设计采用 1.60 mm FR-4、外层 35 µm 铜、内层 17.5 µm 铜、ENIG 沉金、黑色阻焊和白色字符。历史 CAD/CAM 审计给出 332 个需塞孔盖铜的过孔（含 5 个盘中孔）、586 个钢网开口。盘中孔填充在这里是制造要求，而不是外观偏好。仍需板厂确认实际叠层、工艺能力、阻抗及贴装审核。丝印、背面 ENIG 标识开窗和 Logo 均不代表新增信号或测试口。

### 采购选型与 CAD 身份必须单独审核

供应链选择的 MPN 并不能自动视为与原设计标称器件等效。r19-b 记录中的三个器件命名差异需要装配前确认，本手册不修改冻结设计：

| 位号 | CAD 标称器件 | r19-b 选择型号 | 待核实事项 |
| --- | --- | --- | --- |
| U7 | LM5164QDDARQ1 | LM5164DDAR | 确认车规等级要求和最终批准的可订货型号，不能推断二者直接等效 |
| Y1 | ABM8-25.000MHZ-10-D1G-T | NX3225SA-25MHz-STD-CSR-6 | 确认振荡器负载电容、频率容差、等效串联电阻（ESR）及焊盘封装 |
| L2 | SRN4018-2R2M | SRN4018TA-2R2M | 核对具体系列、电流、饱和、温升及机械适配 |

参见[元器件参考](COMPONENT-ATLAS.zh-CN.md)、[r19-b BOM](../../integration/candidates/I4-E5-M4/DFM/assembly/JLC-BOM-r19-b.csv)及原厂资料：[TI LM5164](https://www.ti.com/product/LM5164) / [LM5164-Q1](https://www.ti.com/product/LM5164-Q1)、[NDK NX3225SA](https://www.ndk.com/en/products/lineup/crystal-unit/NX3225SA-standard.html)、[Bourns SRN4018TA](https://www.bourns.com/docs/product-datasheets/srn4018ta.pdf)。以上差异是制造审核事项，并非批准器件替换。

## 07 · 没有实物也能探索实际软件

最安全的体验方式是使用本地主机合成数据预览。[开发指南](../DEVELOPMENT.md)提供构建入口。

```bash
git clone https://github.com/yuanweize/Autonomous-VCI.git
cd Autonomous-VCI
H=integration/candidates/I4-E5-M4/hostlink
bash "$H/host/build.sh"
bash "$H/host/run-preview.sh"
```

按程序输出的回环地址及临时模拟器 PIN 正常进入界面；全程无需接入电路板或汽车。

1. 观察模拟接口状态、本地连接状态；切换语言及显示尺寸。
2. 在诊断工作区查看合成识别、状态以及示例诊断结果。
3. 查看工程能力对比面板，比较传输方式、策略与模拟器边界，避免推断尚未验证的车型支持。
4. 阅读结束后停止本地进程；没有实际 ECU 收到诊断请求。

<img src="../media/simulator/zh-CN/desktop-diagnostics.png" alt="真实中文主机模拟界面及合成诊断输出" width="100%">

主机测试和固件复用同一核心逻辑，但现代化 UI 是独立主机预览，界面中的 USB、无线和车辆状态不能视为实物数据。另见[主机测试证据](../HOST-CHECKS-2026-12-25.md)、[截图与预览来源](../media/simulator/PREVIEW.md)及[同类项目对比](../COMPARISON.zh-CN.md)。

## 08 · 工程审查路线

可靠的工程审查从源文件身份开始，经过电气和制造检查，再谈实物验证。不能从一张渲染图直接跳到车辆使用。

| 阶段 | 需要形成的工程结果 |
| --- | --- |
| 版本配置 | 确认清单、确切 PCB 版本、BOM 变体与固件绑定关系 |
| 电气审查 | 原理图连通性、器件适用范围、电源路径、默认状态、保护、隔离，以及已知的仿真极端工况 |
| 布局与 DFM | 返回平面、阻抗目标、安全布局边界、天线禁区、钻孔/CAM/钢网一致性及真实板厂叠层 |
| 离线软件 | 复现已记录的主机测试，独立报告限制 |
| 首件验收（后续） | 合格工程师按审核后的夹具与验收流程记录供电、瞬态、隔离、电磁兼容、USB 和硬件默认状态 |
| 车辆验证（后续） | 完成发布门槛并获得合法授权后，按正式安全流程确认实际应用兼容性 |

参见[发布门槛](../VALIDATION.md)、[验收记录表](../../integration/candidates/I4-E5-M4/DFM/acceptance.csv)及[工程变更记录](../ENGINEERING-RECORD.md)。记录中的实物验收仍未完成；数据手册、仿真、DRC/ERC、本地主机检查及浏览器测试都不能替代首件与实车验证。请勿依据这份设计叙述手册自行开展实物试验。

## 术语

| 术语 | 本项目中的含义 |
| --- | --- |
| VCI / ECU | 车载通信接口 / 电子控制单元 |
| PHY / MAC | 物理层收发器 / 媒体访问控制器，负责不同层次 |
| CAN / CAN FD | 控制器局域网协议；CAN FD 扩展了数据载荷与数据阶段能力 |
| K-line | 汽车单线串行通信接口 |
| RMII / MDI | 简化 MAC–PHY 数字接口 / 面向传输介质的接口 |
| USB CDC-NCM / SoftAP | USB 网络设备类 / 本地无线接入点 |
| TVS / eFuse / DNP / NC | 瞬态电压抑制器 / 电子保险保护开关 / 不贴装 / 无连接 |
| MUX / Buck / ADC | 电源选择器 / 降压转换器 / 模数转换器 |
| PCB / DRC / ERC / CAM | 印制电路板 / 设计规则检查 / 电气规则检查 / 制造数据 |
| 功能隔离 | 为控制接地和信号通路而设计的电路分隔，不等于已验证安全隔离 |
| HOLD / Acceptance | 工程发布暂停状态；必须先具备必要的实物证据和验收批准 |

## 源文件与技术资料

本手册使用的公开冻结源文件已独立核对 SHA-256：r19 PCB 为 `bfe6cb254f51b77f799079a970da4653c1c5bde7725cd220cd322ca711eafb30`、原理图为 `0e03d7aadbacbc8c8a547843b9c94f9e2d25737e936d8f4db50bd684f787d439`。参考公开基础提交 [45469d5](https://github.com/yuanweize/Autonomous-VCI/commit/45469d5fa8f5445039bdcd38c7f2792301a46ef3)。

以下厂家资料用于查阅器件功能，不代表整机认证：

- [Espressif ESP32-S31-WROOM-3/3U 官方数据手册](https://documentation.espressif.com/esp32-s31-wroom-3_wroom-3u_datasheet_en.pdf)
- [TI TCAN1044A-Q1](https://www.ti.com/product/TCAN1044A-Q1)、[SN74LVC2G32](https://www.ti.com/product/SN74LVC2G32)、[TPS3430-Q1](https://www.ti.com/product/TPS3430-Q1)
- [ST L9637](https://www.st.com/en/automotive-analog-and-power/l9637.html)、[Microchip LAN8742A](https://www.microchip.com/en-us/product/LAN8742A)
- [TI LM5164-Q1](https://www.ti.com/product/LM5164-Q1)、[TPS62160](https://www.ti.com/product/TPS62160)、[TPS25200](https://www.ti.com/product/TPS25200)、[TPS2121](https://www.ti.com/product/TPS2121)
- [TI ISOUSB211](https://www.ti.com/product/ISOUSB211)、[UCC33420-Q1](https://www.ti.com/product/UCC33420-Q1)
- [KiCad PCB Editor 官方文档](https://docs.kicad.org/master/en/pcbnew/pcbnew.html)

[继续查阅元器件 →](COMPONENT-ATLAS.zh-CN.md) · [查阅引脚与网络 →](PIN-NET-REFERENCE.zh-CN.md) · [查阅板面地图 →](BOARD-MAP.zh-CN.md) · [项目许可](../../LICENSE.md)
