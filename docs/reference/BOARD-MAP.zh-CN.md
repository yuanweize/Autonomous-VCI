# r19 PCB 板面标识与点位地图

[M4-U p7 · HOLD](../../integration/candidates/I4-E5-M4/M4U/) · [TAIL13-r1](../../integration/candidates/I4-E5-M4/M4U/HARNESS.md) · [r19-b A-b](../../integration/candidates/I4-E5-M4/M4U/review/A-b.csv) · 板位及引脚冻结。仅断电试装。

[English](BOARD-MAP.md) · [全板引脚/网络索引](PIN-NET-REFERENCE.zh-CN.md) · [元器件图鉴](COMPONENT-ATLAS.zh-CN.md)

## 先确定观察方向

![由原始 CAD 提取的正面与实际翻转背面定位图](images/board-location-map.svg)

[打开可放大 SVG](images/board-location-map.svg) · [184 个元件位置表](data/footprint-locations.csv) · [638 个焊盘对象表](data/pad-map.csv)

| 正面（元件面） | 背面（实际翻面） |
| --- | --- |
| ![r19 原始正面 CAD 图](../media/r19-board-top.jpg) | ![r19 原始背面 CAD 图](../media/r19-board-bottom.jpg) |

定位 SVG 依据冻结 `i4.kicad_pcb` 的真实 14 段外形中心线与焊盘中心坐标生成，属于**定位注释图**，不是生产光绘、钻孔图、实物照片或测试结果。图中的点和标注便于识别元件，其大小和位置并非焊盘铜形状、丝印字样或实体包络；密集区域未逐一显示名字的器件通过完整 CSV 反查。正反面原始板图展示实际 CAD 外观，[媒体来源记录](../media/README.md)说明模型范围。

让天线边朝上，正面 USB-C J1 在右边，底部是两行 16 个固定尾线焊盘。背面是绕竖直轴实际翻板后的方向：USB 侧移动至左边，天线仍向上。184 个 footprint 均在正面记录，背面没有贴装器件（机械孔及焊线盘仍然存在）。板外形标称 60.0 × 72.2 mm，J1 处有退让缺口，不是完整矩形。

### 坐标与索引网格

- 原生 KiCad X 向右、Y 向下，单位 mm；外形中心线范围 X=70–130、Y=47.8–120.0。坐标保留 CAD 中已有分辨率至 0.000001 mm，不代表量产制造精度。
- 原始 `pads.csv` 使用设计坐标原点 `(100,100)`，Y 向上。换算为 KiCad 坐标：`native_x=100+design_x`、`native_y=100-design_y`。提取器对 612 个有编号实体焊盘逐项多重集核验。
- 文档网格 A–F 对应 X 方向每 10 mm 一格（A=70–<80，B=80–<90，C=90–<100，D=100–<110，E=110–<120，F=120–130）；从 Y=47.8 起每 10 mm 一行，共 1–8 行，最后一行较短。格位是由元件 origin 或焊盘中心得到的文档索引，不是零件外形包络或板面丝印。
- 翻板后坐标仍对应原位置，背面图左右网格为 F–A。`kicad_rotation_deg` 为 KiCad 原生旋转角。实际点位以 CAD 位置及封装外形校对，不凭照片距离推断。

示例：U1 元件中心为 `(100,60)` mm，J1 连接器原点为 `(126.325,76)` mm，TP8 为 `(109,73.65)` mm。先在位置表查索引并定位，再通过[引脚与网络参考](PIN-NET-REFERENCE.zh-CN.md)对照原理图。这是专业资料的阅读流程，并非接线/测量教程。

## 如何读丝印与识别标记

实际 `silkscreen-text.csv` 中共 29 个板级笔画文字与 27 个可见元件位号文字；其余字样、Logo 采用多边形等矢量方式绘制，计有 347 个板级丝印图形对象，因此不能只搜索 PCB 的 `PCB_TEXT` 来查标识。参见[标识生成器](../../integration/candidates/I4-E5-M4/src/identity/identity-e5.py)、[丝印事实审计](../../integration/candidates/I4-E5-M4/evidence/legend-audit-r19.txt)和上方实际 CAD 图。没有印位号不代表零件缺失；查全部元件索引即可。

### 正面功能标识

| 实际标识 | 对应位置/范围 | 用途 |
| --- | --- | --- |
| `AUTONOMOUS-VCI` 与 Logo | U1 下方识别带，矢量图案 | 项目标识 |
| `I4-E5 R19` | 正面识别带 | 制板版本；电气基线仍为 r18 |
| `SYS` | D12、串联 R92 | 系统状态指示设计 `/LED` → `/IND2`，不是已观察亮灯结果 |
| D11 附近 `3V3` | D11、串联 R91 | `/VDD33` 经 `/IND1` 的电源状态指示 |
| `5V` | D10、串联 R90 | `/CAR5` 经 `/IND0` 的车端电源域状态指示，并非所有主机供电状态 |
| `B61`、`B60`、`RX` | TP1、TP2、TP3 | 内部配置脚及 UART 接收网络 |
| TP6/TP7 附近 `EN`、`3V3` | 模块左侧 | 使能及板侧电源域测试点 |
| `JTAG`、`+` | TP8/TP9 | USB Serial/JTAG 差分对，`+` 指 TP9（不是 UART TX） |
| `1`、`9` | 正面两行起点 | 固定尾线焊盘编号；背面有完整编号 |
| 正反面隔离虚线 | 标识绘制的位置 | 无铜功能隔离界线，仅视觉提示，不是电气连接或保护隔离认证 |

注意 TP4、TP5 虽真实存在，但冻结板上没有 `TX`、`GND` 笔画文字，可通过引脚参考坐标定位。TP7 附近 `3V3` 是测试点标识，D11 附近的 `3V3` 是指示灯标识。不要将 `JTAG` 当作 UART 或把 `5V` 指示灯当作外部供电输入。

### 背面标识及图案

| 标识 | 设计含义 |
| --- | --- |
| `AUTONOMOUS-VCI` / `VEHICLE COMMUNICATION INTERFACE` | 项目名与产品类型 |
| 金色 Logo / ENIG 标记 | B.Mask 开窗下露出 GND 铺铜，KiCad X=103.26–107.74、Y=50.80–56.20 mm；不是独立铜线、信号节点或测试点 |
| `I4-E5 R19` | 制板身份 |
| `2 × CAN FD · K-LINE · 100BASE-TX` | 硬件设计接口类型，不是已认证车型兼容性 |
| `ISOLATED USB-C · ESP32-S31` | 功能隔离及模块设计标识 |
| `ENGINEERING SAMPLE` | 当前工程样板状态 |
| `S/N`、`QC` 框 | 预留序列号/质量检查记录栏，不代表已经标号或盖章通过 |
| `DESIGNED BY WEIZE YUAN · 2026` | 设计署名 |
| DLC 连线表与 1–16 编号 | 本项目接口侧映射，详细见[引脚参考](PIN-NET-REFERENCE.zh-CN.md#车端固定尾线焊盘区)；4、9、15 无固定尾芯 |
| `USB-C`、`ISOLATED` | USB 侧功能隔离岛标识 |

ENIG 标记见 [DFM 第 10 节](../../integration/candidates/I4-E5-M4/DFM/FAB-NOTES.md#10-标识层r19-新增不影响电气)；六层叠层包含正面信号层、内层地/电源/信号、背面信号层等。Gold logo 是铜面视觉标记，不能当作测试点；4 个 H1–H4 安装孔和 2 个 J1 定位孔为非镀机械孔，并非电气节点。

## 位号类型读法

| 前缀 | 本板典型元器件 | 查阅方式 |
| --- | --- | --- |
| `U` | 集成电路及模块（U1 S31、U6 以太网 PHY、U13 USB 隔离器等） | 对照器件图鉴及位置表 |
| `R`、`C`、`L` | 电阻、电容、电感 | 查位号对应的每个焊盘及网络，不凭类型猜测其功能 |
| `D`、`Q` | 二极管/LED、晶体管 | 查看实际引脚编号、原理图、原厂数据手册 |
| `F`、`T`、`Y` | 保护熔断器、磁性器件、晶体 | 查询实际封装及器件图鉴 |
| `J`、`TP`、`H` | 连接座/尾线焊盘、内部维护点、机械安装孔 | 查[连接与测试点表](PIN-NET-REFERENCE.zh-CN.md)和地图 |

`R5`（`DNP chassis`）是冻结 PCB 中明确 DNP 的元件；不贴装不等于不存在封装，也不表示可任意跨接或改动。必须遵守实际装配配置和验收要求。

[审计 JSON](data/pinmap-audit.json)记录提取数量和哈希，[复现方法](PIN-NET-REFERENCE.zh-CN.md#可复现校核)说明如何交叉核查。实机装壳、装配、探针可达性未经过实物核验；请始终区分板面设计索引与认证的测量/验收操作。
