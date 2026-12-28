<h1 align="center">Autonomous-VCI</h1>
<p align="center"><strong>一个接口，多种车载总线，本地优先的诊断研发平台。</strong></p>
<p align="center">
  <a href="https://github.com/yuanweize/Autonomous-VCI/actions/workflows/host-tests.yml"><img alt="GitHub Actions · Offline host checks" src="https://github.com/yuanweize/Autonomous-VCI/actions/workflows/host-tests.yml/badge.svg?branch=main"></a>
  <a href="docs/HOST-CHECKS-2026-12-25.md"><img alt="Verified local host checks" src="docs/media/badges/local-host-checks.svg"></a>
  <a href="docs/media/simulator/PREVIEW.md"><img alt="Host browser tests · 43/43" src="docs/media/badges/browser-tests.svg"></a>
</p>
<p align="center">
  <a href="LICENSE.md"><img alt="Hardware: TAPR NCL 1.0" src="docs/media/badges/hardware-license.svg"></a>
  <a href="LICENSE.md"><img alt="Software: PolyForm Noncommercial" src="docs/media/badges/software-license.svg"></a>
  <a href="LICENSE.md"><img alt="Docs: CC BY-NC 4.0" src="docs/media/badges/docs-license.svg"></a>
</p>

<p align="center">
  <a href="README.md">English</a> ·
  <a href="#硬件设计">硬件</a> ·
  <a href="#软件与工作流程">软件</a> ·
  <a href="#本地体验">本地体验</a> ·
  <a href="#同类项目与研发定位">同类对比</a> ·
  <a href="docs/reference/README.zh-CN.md">硬件参考手册</a> ·
  <a href="#工程资源">工程资源</a> ·
  <a href="LICENSE.md">许可</a>
</p>

**[唯一当前版 · M4-U p7 · HOLD](integration/candidates/I4-E5-M4/M4U/)** · [工程包](https://github.com/yuanweize/Autonomous-VCI/releases/download/v0.4.0-m4u-p7/Autonomous-VCI-M4U-p7-HOLD.zip) · [SHA-256](https://github.com/yuanweize/Autonomous-VCI/releases/download/v0.4.0-m4u-p7/Autonomous-VCI-M4U-p7-HOLD.zip.sha256) · [0/50 · 验证](integration/candidates/I4-E5-M4/M4U/VALIDATION.md)

[下壳](integration/candidates/I4-E5-M4/M4U/PRINT/Back.3mf) · [上盖](integration/candidates/I4-E5-M4/M4U/PRINT/Deck.3mf) · [装配](integration/candidates/I4-E5-M4/M4U/BUILD.md) · [PCB](integration/candidates/I4-E5-M4/integration/board/) · [线束](integration/candidates/I4-E5-M4/M4U/HARNESS.md) · [固件](integration/candidates/I4-E5-M4/hostlink/) · [阻塞](integration/candidates/I4-E5-M4/M4U/BLOCKERS.md)

![M4-U · product · CAD](integration/candidates/I4-E5-M4/M4U/media/product.jpg)

外壳 CAD 渲染，省略供应商插芯。未制作实物。

Autonomous-VCI 是源码开放的汽车诊断与车载通讯接口（VCI）研发项目，将六层 ESP32-S31 硬件、CAN FD、K 线、车载以太网、USB-C、本地 Wi-Fi 和响应式网页界面整合在一起，为开发者提供可读、可修改的电子设计和软件实现，适合诊断工具研发、协议研究、转接线设计与台架验证准备。

当前工程样板设计版本为 **I4-E5 r19 / M4-U p7 / hostlink 0.4.0**，包含可编辑 KiCad 工程和实际运行的离线主机模拟器；设计、模拟与后续实物验证门禁见[验证记录](docs/VALIDATION.md)。

## 核心特点

| 多总线硬件 | 本地主机体验 | 开发与工程工作流 |
| :--- | :--- | :--- |
| 双路 CAN FD、K 线和车载以太网设计 | USB-C 网卡或本地 Wi-Fi，共用网页控制面板 | 共享 C 语言协议核心、合成诊断数据、可复现主机测试 |
| 电源监督、功能隔离与失效静默机制 | 设备/连接状态、诊断面板、响应式界面 | PCB、原理图、BOM、DFM、固件、工程记录与 Agent 工作流 |

## 硬件设计

![M4-U · usb · CAD](integration/candidates/I4-E5-M4/M4U/media/usb.jpg)

![M4-U · usb-board · CAD](integration/candidates/I4-E5-M4/M4U/media/usb-board.jpg)

![M4-U · assembly · CAD](integration/candidates/I4-E5-M4/M4U/media/assembly.jpg)

p7 白盖直线收口，开盖后 USB-C 槽朝上敞开。名义上隙 0.275 mm，需成对试印。[同角度对比](integration/candidates/I4-E5-M4/M4U/media/compare.jpg)。以上为 CAD 图，省略受限插芯。J1 采用系列模型，装配 STEP 已校正焊脚长度。

### 技术规格

| 参数 | 工程设计 |
| --- | --- |
| 主控模块 | Espressif ESP32-S31-WROOM-3-N16R16V · 16 MB Flash + 16 MB PSRAM |
| CAN | 2 × CAN FD，独立收发器 |
| K 线 | 专用 K-line 收发器 |
| 以太网 | 100BASE-TX 诊断传输设计 |
| 主机连接 | USB-C CDC-NCM 或 2.4 GHz 本地 Wi-Fi SoftAP，受供电策略约束 |
| 电源架构 | 车端优先、USB 备份、USB 功能隔离 |
| PCB | 72.2 × 60 mm · 六层 · 黑色阻焊 · ENIG |
| 车端线束 | 13 芯固定尾线，独立接口包络 |
| 软件基线 | hostlink 0.4.0，共享 C 核心与嵌入式本地 UI |

### 板面、器件和设计标识


<p align="center">
  <img src="docs/media/r19-board-top.jpg" alt="KiCad 正面正交视图" width="46%">
  <img src="docs/media/r19-board-bottom.jpg" alt="KiCad 反面正交视图" width="46%">
</p>
冻结 r19 PCB 的 KiCad 正反面视图。

### 主要器件与设计角色

| 器件 | 设计角色 |
| --- | --- |
| ESP32-S31 | 嵌入式主控、本地网络与主机协议 |
| TCAN1044A × 2 | CAN FD 物理接口 |
| L9637 | K 线物理收发 |
| LAN8742A + 磁性器件 | 以太网 PHY 与耦合设计 |
| ISOUSB211 | USB High-Speed 功能隔离 |
| UCC33420 | USB 隔离岛 5 V 供电 |
| TPS2121 | 车端优先 / USB 备份电源切换 |
| 硬件 inhibit + 看门狗 | 失效静默、会话与接口监督 |

<p align="center">
  <img src="docs/media/r19-detail-s31.jpg" width="49%" alt="ESP32-S31 模块与原版板面标识">
  <img src="docs/media/r19-detail-usb.jpg" width="49%" alt="USB-C 隔离岛与元件">
</p>
![M4-U · detail-tail-board · CAD](integration/candidates/I4-E5-M4/M4U/media/detail-tail-board.jpg)

![TAIL13-r1](integration/candidates/I4-E5-M4/M4U/media/harness.jpg)

13 芯固定尾线及插合视图。F11 适配线贯通 9 芯，BENCH 独立贯通 12 芯。端子、保持和防误插待实测。

### 六层铜层布局

<p align="center"><img src="docs/media/r19-copper-layers-grid.jpg" width="100%" alt="r19 原生 KiCad 六层铜层图：L1 信号 USB MDI、L2 地平面、L3 3.3V 及信号、L4 电源及信号、L5 地平面、L6 底层信号"></p>
<p align="center"><sub>采用原版的高对比紫红配色，逐层独立展示冻结 r19 KiCad 铜层图形。<a href="docs/media/r19-copper-layers-grid.jpg">全分辨率图</a> · <a href="docs/media/stackup-purple-red.png">铜层展开视图</a>。</sub></p>

## 软件与工作流程

```mermaid
flowchart LR
    V["CAN FD · K-line · Ethernet<br/>车辆侧设计"] <--> D["传输驱动"]
    D <--> C["共享协议核心<br/>会话与服务策略"]
    C <--> H["本地 API / 网页界面"]
    H <--> U["USB-C CDC-NCM"]
    H <--> W["本地 Wi-Fi"]
    S["合成数据与主机模拟器"] -.-> C
```

嵌入式和主机模拟实现共享协议核心。本地浏览器界面围绕设备连接、会话策略、通信接口和诊断信息进行交互，不依赖云端服务。

<p align="center"><img src="docs/media/simulator/zh-CN/desktop-overview.png" alt="中文主机模拟器概览与合成遥测、连接状态" width="100%"></p>
<p align="center"><img src="docs/media/simulator/zh-CN/desktop-diagnostics.png" alt="中文主机模拟器诊断工作区与合成响应" width="100%"></p>
<p align="center"><sub>实际 Chromium 离线主机模拟截图。USB 和车辆状态均为模拟，未连接任何真实设备、车辆。<a href="docs/media/simulator/zh-CN/mobile-overview.png">Wi-Fi 手机尺寸完整截图</a>。</sub></p>

主机预览支持简体中文和英语，默认跟随浏览器可支持的首选语言，手动切换后自动记忆。原冻结固件网页保持不变。

| 工作流 | 可开展的研发工作 |
| --- | --- |
| 体验 | 探索本地面板、传输状态及诊断数据表现方式 |
| 开发 | 利用共享 C 核心及合成数据研究协议功能 |
| 设计审查 | 原理图 → PCB → CAM → BOM 的接口与器件追踪 |
| 台架准备 | 阅读首件检查与验收流程，为后续实物验证做准备 |

## 同类项目与研发定位

r19 将车载通信作为硬件、本地网络和可复用主机软件的综合研发课题。以下是不同方向的参考，不是实物性能跑分或优劣排名。

| 参考项目 / 产品 | 主要优势 | Autonomous-VCI 的侧重点 |
| --- | --- | --- |
| [CANable 2.0](https://canable.io/) | 开源 USB-to-CAN/CAN FD 适配器 | 多总线 VCI 架构与本地 UI |
| [Macchina M2](https://docs.macchina.cc/product-documentation/m2-docs) | 开放汽车接口及硬件扩展 | CAN FD + 车载以太网 + 本地网络设计 |
| [Waveshare USB-CAN-FD-B](https://www.waveshare.com/wiki/USB-CAN-FD) | 商业双通道 CAN/CAN FD 分析器 | 可编辑板级工程、嵌入式策略与主机开发工作流 |
| [OBDLink MX+](https://www.obdlink.com/products/obdlink-mxp/) | 商业蓝牙 OBD-II 与增强诊断 | 可审查的接口实现与合成数据研发环境 |

[完整功能矩阵及官方来源](docs/COMPARISON.zh-CN.md)说明了具体差异和成熟度。在本地模拟器展开 **工程能力及同类参考** 即可直观查看（[实测界面截图](docs/media/simulator/zh-CN/desktop-comparison.png)）。

## 本地体验

需要 Bash、Python 3 和 Clang，不需要连接任何硬件。

```bash
git clone https://github.com/yuanweize/Autonomous-VCI.git
cd Autonomous-VCI

H=integration/candidates/I4-E5-M4/hostlink
bash "$H/host/build.sh"

bash "$H/host/run-preview.sh"
```

打开 [http://127.0.0.1:18071](http://127.0.0.1:18071) 或 [http://127.0.0.1:18041](http://127.0.0.1:18041)，使用程序输出的临时模拟 PIN 体验。两个端口都是本机回环模拟，无需真实设备或车辆；Ctrl+C 退出，使用临时状态文件。

核对冻结 CAD 基线及公开文件完整性：

```bash
python3 tools/verify_snapshot.py --board-only
python3 tools/verify_snapshot.py
```

最新 GCC 离线主机测试通过：61 项核心、63 项策略、50,862 项车辆链路模拟。详见[本地主机测试证据](docs/HOST-CHECKS-2026-12-25.md)、[43 项双语预览浏览器验证及截图来源](docs/media/simulator/PREVIEW.md)和[开发指南](docs/DEVELOPMENT.md)。GitHub Actions 徽章显示实时工作流状态，已通过的本地测试不等于在线 CI 通过。

## 硬件工程参考手册

从实际冻结 r19 工程出发，读懂每个电气子系统、查阅元件、追踪任意连接。完整的中英文参考覆盖 **184 个位号、595 个唯一逻辑引脚键、638 个物理焊盘对象**，分别进行索引，并非根据渲染图推测。

| 参考手册 | 内容 |
| --- | --- |
| [硬件设计详解](docs/reference/DESIGN-GUIDE.zh-CN.md) | 电源和通信架构、功能框图、控制逻辑、离线模拟器使用指南 |
| [完整元器件图谱](docs/reference/COMPONENT-ATLAS.zh-CN.md) | 全部位号的用途、标称值、封装、采购型号、装配状态、位置和网络 |
| [引脚与网络参考](docs/reference/PIN-NET-REFERENCE.zh-CN.md) | 完整逻辑引脚/物理焊盘索引、网络、连接器及测试点 |
| [板面位置与标识地图](docs/reference/BOARD-MAP.zh-CN.md) | 可缩放的 CAD 位置图、真实丝印和板面方向 |

[打开完整硬件参考手册](docs/reference/README.zh-CN.md) · [数据与可复现工具](docs/reference/README.zh-CN.md#可下载的数据资料) · [English](docs/reference/README.md)

## 工程资源

| 资源 | 入口 |
| --- | --- |
| 架构 | [系统架构](docs/ARCHITECTURE.zh-CN.md) · [完整硬件参考手册](docs/reference/README.zh-CN.md) |
| 硬件源文件 | [KiCad 工程](integration/candidates/I4-E5-M4/integration/board/i4.kicad_pro) · [PCB](integration/candidates/I4-E5-M4/integration/board/i4.kicad_pcb) · [原理图](integration/candidates/I4-E5-M4/integration/board/i4.kicad_sch) · [实装 STEP](integration/candidates/I4-E5-M4/fit/E5-r19-populated.step) |
| 制造审查 | [CAM](integration/candidates/I4-E5-M4/DFM/CAM/) · [BOM](integration/candidates/I4-E5-M4/DFM/assembly/JLC-BOM-r19-b.csv) · [制板要求](integration/candidates/I4-E5-M4/DFM/FAB-NOTES.md) |
| 嵌入式与主机 | [固件](integration/candidates/I4-E5-M4/hostlink/firmware/) · [共享核心](integration/candidates/I4-E5-M4/hostlink/core/) · [主机测试](integration/candidates/I4-E5-M4/hostlink/host/) · [本地界面](integration/candidates/I4-E5-M4/hostlink/ui/) |
| 工程记录 | [版本和工程方法](docs/ENGINEERING-RECORD.md) · [验证记录与门禁](docs/VALIDATION.md) · [媒体来源](docs/media/README.md) |
| Agent 协作 | [Agent 指南](AGENTS.md) · [工程 Skills](skills/) · [贡献指南](CONTRIBUTING.md) |

## 贡献与许可

欢迎进行研究、设计审查、协议实验及文档贡献，请先阅读[贡献指南](CONTRIBUTING.md)和[安全政策](SECURITY.md)。

新原创材料采用非商业优先的源码开放许可：硬件 [TAPR NCL 1.0](LICENSES/TAPR-NCL-1.0.pdf)、软件 [PolyForm Noncommercial](LICENSES/PolyForm-Noncommercial-1.0.0.txt)、文档及媒体 [CC BY-NC 4.0](LICENSES/CC-BY-NC-4.0.txt)。个人学习、非商业开发依对应条款开展；超出许可范围的商业用途可另行联系作者获得书面授权。**此前已经授予的开源许可仍有效**，第三方许可保留。详情见[许可说明](LICENSE.md)与[第三方声明](NOTICE.md)。独立开发：[Weize Yuan](https://github.com/yuanweize)。

## 鸣谢

感谢 [KiCad](https://www.kicad.org/)、[Espressif ESP-IDF](https://github.com/espressif/esp-idf)、[Espressif TinyUSB](https://github.com/espressif/esp-usb) 及 [Adobe Source Sans 3](https://github.com/adobe-fonts/source-sans) 社区提供工程工具、库及字体，浏览器测试采用 [Playwright](https://playwright.dev/)。详细来源和许可见[第三方鸣谢及许可通知](NOTICE.md)。
