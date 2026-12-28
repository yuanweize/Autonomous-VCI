# r19 全板引脚与网络参考手册

[M4-U p7 · HOLD](../../integration/candidates/I4-E5-M4/M4U/) · [TAIL13-r1](../../integration/candidates/I4-E5-M4/M4U/HARNESS.md) · [r19-b A-b](../../integration/candidates/I4-E5-M4/M4U/review/A-b.csv) · 板位及引脚冻结。仅断电试装。

[English](PIN-NET-REFERENCE.md) · [板面点位图](BOARD-MAP.zh-CN.md) · [元器件图鉴](COMPONENT-ATLAS.zh-CN.md)

**对应版本：** I4-E5 r19，电气基线 r18，hostlink 0.4.0。本手册以公开的冻结[PCB](../../integration/candidates/I4-E5-M4/integration/board/i4.kicad_pcb)、[原理图](../../integration/candidates/I4-E5-M4/integration/board/i4.kicad_sch)和[版本绑定记录](../../integration/candidates/I4-E5-M4/release/BINDING.json)为准，不把外壳效果图、旧注释或 CAD 检查当作实物验收。

## 一分钟查到任意点位

| 已知信息 | 查阅入口 | 可查内容 |
| --- | --- | --- |
| 元件及焊盘编号（如 `U13.8`） | [全部焊盘对象 CSV](data/pad-map.csv) | 电气网络、原理图引脚名/类型、X/Y、格位、外形尺寸、孔径、图层、点位类别 |
| 网络名（如 `/HUSB_DP`） | [网络反查 CSV](data/net-index.csv) | 同网全部唯一 `位号.引脚号`，以及实体焊盘数量 |
| 元件或区域（如 `TP8`） | [全部元件位置 CSV](data/footprint-locations.csv)、[板面地图](BOARD-MAP.zh-CN.md) | 原点坐标、旋转、正反面、实际是否打印位号 |
| 板面字符（如 `B61`、`SYS`） | [丝印文本 CSV](data/silkscreen-text.csv)、[标识说明](BOARD-MAP.zh-CN.md#如何读丝印与识别标记) | 实际字符、位置、对应功能和图案文字 |

例如：查 `U13.8`，原理图引脚名是 `UD+_8`，网络 `/HUSB_DP`，实际 CAD 焊盘中心为 `(117.925,69.45)` mm。再查 `/HUSB_DP` 的网络索引，能找到关联 J1 接触点，并在原理图和板面图中理解这条信号路径。这是阅读设计的方式，不是测量、注入信号或接线步骤。

### 全板覆盖与交叉核验

| 统计项 | 实际 CAD 结果 |
| --- | ---: |
| 元件记录（含机械孔、DNP、测试点、焊线盘） | 184 |
| 全部焊盘对象 | 638 |
| 有编号的实体焊盘对象 | 612 |
| 原理图和 PCB 中的唯一 `(位号, 引脚号)` | 595 |
| 重复编号的额外实体焊盘（散热盘、屏蔽及重复触点） | 17 |
| 无编号仅钢网开口对象 / 非镀通孔 | 20 / 6 |
| 普通命名网的有编号对象 / 显式 NC 网对象 | 565 / 47 |
| 非空网络名总数（包括 NC） | 163（116 个其它网络 + 47 个显式 NC） |
| 原理图与 PCB 编号缺失、额外、网络不符 | 0 / 0 / 0 |
| 与原 `pads.csv` 的有编号焊盘网络与坐标多重集差异 | 0 / 612 |

DFM 报告中的 **632** 项指排除 6 个 NPTH 的焊盘对象，即 612 有编号对象加 20 仅钢网开口对象，与 595 个原理图唯一引脚不是同一概念。例如 U1.95 有九个实体实例，J1.SH 有四个，U10.11 有五个；CSV `pad_instance` 为提取后的区分编号，不是新的引脚号。

`explicit_nc` 是 KiCad 明确标为 `unconnected-(...)` 的网络，即有实体焊盘但设计有意不连接；不能据此把它当作可用备用信号。`no_electrical_net` 是无编号的钢网或机械对象。`symbol_pin_name`、`symbol_pin_type` 保留实际原理图导出的名称与类型，不代表器件原厂方向、电压或耐受性。例如 `IO2_6` 中 IO2 是 GPIO 名，6 是模块引脚。图层字段表示六层 PCB 的相应铜层集合及阻焊/钢网层归属，不能当作实物截面测量。普通元件焊盘即使开阻焊，也不是指定测试点。

## 车端固定尾线焊盘区

以下是**板侧**定义，来自原理图及[冻结线束资料](../../integration/candidates/I4-E5-M4/DFM/harness/loom-e5.csv)，不是所有车辆通用的 DLC 接线图。J101–J116 各只有编号 `1` 的焊盘；表中的 1–16 数字是本项目接口侧腔位映射。设计是 13 芯固定尾线，3 孔空置，不是可直接使用的通用十六芯线。实际车型、线束、极性及接口必须独立验收；展示图中的连接器外壳不能作为接线证据。

| 腔位 | PCB 焊盘 | 印刷标识 | PCB 网络 | 固定尾芯 | 本设计中的用途 |
| ---: | --- | --- | --- | --- | --- |
| 1 | J101.1 | KEY | `/KEY_IN` | 有 | 键控适配器身份检测 |
| 2 | J102.1 | CAN-B | `/B2` | 有 | B 通道物理总线端 |
| 3 | J103.1 | ETH RX | `/D3` | 有 | 车端以太网接收差分对成员 |
| 4 | J104.1 | CHASSIS | `/CHASSIS` | **无** | 底盘相关焊盘，不配置固定尾芯 |
| 5 | J105.1 | SIG GND | `/VGND` | 有 | 车端信号参考地 |
| 6 | J106.1 | CAN-A | `/AH` | 有 | A 通道高侧总线端 |
| 7 | J107.1 | K | `/K7` | 有 | K 线 |
| 8 | J108.1 | ACT | `/ACT8` | 有 | 受门控的特定配置激活路径，不是通用电源或 GPIO |
| 9 | J109.1 | NC | `unconnected-(J109-Pad1)` | **无** | 有意不连接 |
| 10 | J110.1 | CAN-B | `/B10` | 有 | B 通道差分对另一端 |
| 11 | J111.1 | ETH RX | `/D11` | 有 | 接收对另一成员 |
| 12 | J112.1 | ETH TX | `/D12` | 有 | 发送对成员 |
| 13 | J113.1 | ETH TX | `/D13` | 有 | 发送对另一成员 |
| 14 | J114.1 | CAN-A | `/AL` | 有 | A 通道低侧总线端 |
| 15 | J115.1 | NC | `unconnected-(J115-Pad1)` | **无** | 有意不连接 |
| 16 | J116.1 | BAT | `/BAT` | 有 | 车辆电池供电输入的设计节点 |

正面 CAD 视图中两行中心 X 为 82.5–117.5 mm、间隔 5 mm；1–8 行 Y=117.95 mm，9–16 行 Y=114.5 mm。翻到背面后左右次序镜像。不要混淆后部布线视图与插合面视图。精确坐标请使用 CSV；本节只是板面识读，不是车辆在线接线指南。

## 主机端 USB-C J1

J1 是选用 GCT USB4105-GF-A-120 的 USB 2.0 Type-C 接座设计。包含 16 个触点实体焊盘、4 个 `SH` 外壳焊盘、2 个无编号非镀定位孔。本板未布置 SuperSpeed 数据对；Type-C 外形本身不代表 USB3、USB-PD、电气能力或实物枚举结果。

| J1 引脚 | PCB 网络 | 功能 |
| --- | --- | --- |
| A1、A12、B1、B12；SH ×4 | `/GND_USB` | 主机端隔离岛地与外壳焊盘 |
| A4、A9、B4、B9 | `/VBUS` | 主机端总线供电 |
| A5 | `/CCA` | CC1 侧网络 |
| B5 | `/CCB` | CC2 侧网络 |
| A6、B6 | `/HUSB_DP` | 主机端 USB 数据正成员 |
| A7、B7 | `/HUSB_DM` | 主机端 USB 数据负成员 |
| A8、B8 | 各自 `unconnected-(J1-Pad...)` | 两个独立显式 NC |
| 两处无编号非镀孔 | 无网络 | 机械定位，不是触点 |

信号经过 U13 ISOUSB211：`J1.A6/B6 → /HUSB_DP → U13.8 (UD+)`；`J1.A7/B7 → /HUSB_DM → U13.7 (UD−)`。板侧数据则为 `U13.21 (DD+) → /USB_DP → U1.40` 和 `U13.22 (DD−) → /USB_DM → U1.41`。`GND_USB` 与 `GND` 是两个不同的命名电气域；这是**功能隔离**，不代表已认证保护隔离，不得用仪器跨域短接或改变隔离定义。查阅 [ISOUSB211 数据手册引脚表](https://www.ti.com/lit/ds/symlink/isousb211.pdf)、[USB4105 系列](https://gct.co/connector/usb4105)及冻结原理图。

## 指定的内部测试点

9 个 TP 均在正面。实际文字是 KiCad PCB 冻结文件中的板级文本；生成器曾尝试 TX/GND 标注，但这两个字符不在最终板级文字里。元件焊盘、尾线焊盘、ENIG 标志、钢网对象或非镀孔都不算新增测试点。TP 属于内部工程维护识读用途；本参考不提供通电、注入信号、解除门控或非授权调试步骤。实物检验必须依照隔离的受控台架与工程验收要求。

| 测试点 | 网络 | 中心 X,Y (mm) | 实际丝印 | 电路识别 |
| --- | --- | --- | --- | --- |
| TP1.1 | `/BOOT61` | 114, 52 | B61 | U1 模块配置脚 71 |
| TP2.1 | `/BOOT60` | 114, 53.6 | B60 | U1 模块配置脚 70 |
| TP3.1 | `/UART_RX` | 114, 55.2 | RX | U1 串行接收（模块 69） |
| TP4.1 | `/UART_TX` | 114, 56.8 | 无 | U1 串行发送（模块 68） |
| TP5.1 | `/GND` | 114, 58.4 | 无 | 板侧参考地 |
| TP6.1 | `/EN` | 83, 54 | 附近 EN | 模块使能（模块 5） |
| TP7.1 | `/VDD33` | 83, 55.6 | 附近 3V3 | 板上 3.3 V 电源域，不是外接供电输入 |
| TP8.1 | `/USB_SJ_DN` | 109, 73.65 | JTAG 一对 | USB Serial/JTAG 数据负成员（U1.42） |
| TP9.1 | `/USB_SJ_DP` | 110.6, 73.65 | JTAG / + | USB Serial/JTAG 数据正成员（U1.43） |

**历史注释辨析：** [`vl_session.h`](../../integration/candidates/I4-E5-M4/hostlink/core/vl_session.h) 旧注释将有线调试控制台指向 TP8/TP9，但这不是 UART 接线依据。实际 UART 为 TP3/TP4，TP8/TP9 是 USB Serial/JTAG 差分对。旧 [pins-check 证据](../../integration/candidates/I4-E5-M4/hostlink/evidence/pins-check.txt) 也包含 E4 时期 ADC/VBUS 和直连 J1 的记录。上表以当前 r19 原理图和 PCB 的互相核验为准；本手册不会修改冻结固件或历史记录。

## U1 模块信号组索引

U1 使用 99 引脚 ESP32-S31-WROOM-3 设计模块。因 95 号接地盘重复为九个实体盘，PCB footprint 有 107 个有编号对象。模块引脚号、芯片裸封装引脚号、GPIO 号是不同概念。每个模块引脚可直接查 CSV 内的原理图引脚名和网络，并用原厂手册校核，而非凭网络名推测功能。

| 功能组 | U1 模块引脚 → 实际原理图网络 |
| --- | --- |
| 电源及使能 | 3/4 `/VDD33`，5 `/EN`；其余地与 NC 逐项见 CSV |
| 双 CAN 与待机 | 6 `/TWAI0_TX`，7 `/TWAI0_RX`，10 `/TWAI1_TX`，11 `/TWAI1_RX`，12 `/STB_A`，13 `/STB_B` |
| RMII 数据及管理 | 14 `/txd0`，15 `/txd1`，16 `/MDC`，17 `/MDIO`，18 `/tx_en`，19 `/clki`，20 `/PHY_RESET_N`，21 `/crs_dv`，24 `/rxd1`，25 `/rxd0` |
| 两组独立 USB | 40 `/USB_DP`，41 `/USB_DM`；42 `/USB_SJ_DN`，43 `/USB_SJ_DP` |
| K 线 | 49 `/K_TX`，50 `/K_RX` |
| 控制和状态采集 | 9 `/WD_KICK`，22 `/PWR_ST`，51 `/ACT_EN`，52 `/ID_ADC`，53 `/VIN_ADC`，54 `/LED`，55 `/ACT_ADC`，56 `/INHIBIT`，57 `/V1OK`，59 `/K_BLOCK` |
| 内部串行及配置脚 | 68 `/UART_TX`，69 `/UART_RX`，70 `/BOOT60`，71 `/BOOT61` |

查阅 [ESP32-S31-WROOM-3 模块数据手册](https://documentation.espressif.com/esp32-s31-wroom-3_wroom-3u_datasheet_en.pdf)、[ESP32-S31 原理图设计指南](https://docs.espressif.com/projects/esp-hardware-design-guidelines/en/latest/esp32s31/schematic-checklist.html)及 [LAN8742A 原厂资料](https://www.microchip.com/en-us/product/LAN8742A)。[hostlink 板级定义](../../integration/candidates/I4-E5-M4/hostlink/firmware/main/board.h) 中 r18 对应电气基线，不是另一块需要生产的物理板；原理图的 `bidirectional` 等电气类型也不保证实物功能或电压容限。

## 可复现校核

[提取器](../../tools/export_reference_pinmap.py) 使用 KiCad 10、`pcbnew` Python 模块与 `kicad-cli` 临时导出 XML 网表，逐个核验编号键、网络，并按坐标转换与原 `pads.csv` 612 行多重集对照。生成的 CSV、矢量图和[核对报告 JSON](data/pinmap-audit.json) 可重复再生，整个过程中不保存 CAD。已实际用 KiCad 10.0.8 验证；需要逐字节复现时使用相同版本。

```bash
# 在仓库根目录使用含 pcbnew 模块的 Python
/usr/bin/python3 tools/export_reference_pinmap.py --check
```

PCB 哈希 `bfe6cb254f51b77f799079a970da4653c1c5bde7725cd220cd322ca711eafb30`；原理图哈希 `0e03d7aadbacbc8c8a547843b9c94f9e2d25737e936d8f4db50bd684f787d439`。有关工艺与实物验收要求，见[制板要求](../../integration/candidates/I4-E5-M4/DFM/FAB-NOTES.md)和[验证记录](../VALIDATION.md)。
