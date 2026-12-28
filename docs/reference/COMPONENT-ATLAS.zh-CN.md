# 器件参考图谱 · I4-E5 r19

[M4-U p6 · HOLD](../../integration/candidates/I4-E5-M4/M4U/) · [TAIL13-r1](../../integration/candidates/I4-E5-M4/M4U/HARNESS.md) · [r19-b A-b](../../integration/candidates/I4-E5-M4/M4U/review/A-b.csv) · 板位及引脚冻结。仅断电试装。

[English](COMPONENT-ATLAS.md) · [简体中文](COMPONENT-ATLAS.zh-CN.md) · [CSV](component-atlas.csv)

本页以冻结的公开 r19 CAD（电气基线 r18）为依据，从功能区查找全部 PCB 位号。**184 个位号**均逐一列出；这不等于 184 个贴装元件。元件用途由原理图连接与器件类型解读，供设计审查和学习参考，不代表实物已经验证。供货状态只是 r19-b BOM 的采购分类，不是实时库存或厂方承诺。

![真实 r19 板面 CAD 渲染](../media/r19-hero-front.jpg)

> 使用方式：找到位号 → 确认该行装配状态、料号与用途 → 在 CSV 查看准确封装、中心坐标及每个命名焊盘／信号／网络 → 打开对应 KiCad 原理图和 PCB 交叉定位。电气事实以冻结源文件为准，而不是本页对设计作用的解释。

| 分类 | 数量 | 含义 |
|---|---:|---|
| FIT | 154 | 计划贴装；包含 5 个客供位号 |
| LOOM | 16 | 裸板尾线焊孔；实际设计绑定 13 芯，4、9、15 不装线 |
| FEATURE | 13 | PCB 自身结构：4 个安装孔、9 个探针测试焊盘 |
| DNP | 1 | R5 不装；CHASSIS 与 GND 不通过此位置短接 |

最新 r19-b 贴装分类：90 个 JLC_BASIC、59 个 JLC_EXT、5 个 CONSIGN，合计 154。客供位号为 U1、L1、U10、U13、U14。旧 BOM-E5.csv 中的供货分类不应替代 r19-b 分组采购表。

机器数据包含 612 个命名焊盘记录的逐位号映射，其中 565 个非 NC、47 个 NC（重复焊盘编号按物理焊盘次数记录）。直接读取 KiCad 10.0.8 PCB，另有 26 个无编号结构／钢网焊盘，总计 638 个物理 pad 对象。638 不是引脚数，也不是装配数。NC 表示工程中该焊盘未连接。

### CAD 标称值与采购料号

表格分别列出原理图／板上的标称值与当前 r19-b 指定采购料号，二者可能不同。特别需要审查：

- U7：CAD 为 LM5164QDDARQ1；r19-b BOM 为 LM5164DDAR。TI 将 LM5164 列为 Catalog 产品、LM5164-Q1 列为 Automotive 产品。不得将 Q1 资质自动归于 BOM 产品。
- Y1：CAD 为 Abracon ABM8-25.000MHZ-10-D1G-T；r19-b BOM 指定 NDK NX3225SA-25MHz-STD-CSR-6。晶体并非只按频率互换，须审查准确负载电容、ESR、容差与封装。
- L2：CAD 为 SRN4018-2R2M；r19-b BOM 为 SRN4018TA-2R2M。须审查确切系列及电流、温升、尺寸条件。
- 这不是更新采购表或放行打样的指令。所有替代差异、实物装配及验收仍需按既有 HOLD 门槛审核。

## 1. 主控与复位

主控使用 VDD33 逻辑电源。C1/C2 承担不同的去耦作用；R1/C3 对 EN 偏置和滤波。原理图给出连接关系，而固件另行规定引脚使用策略。

| 位号 | 标称值 / MPN | 状态 | 用途 | 连接网络 |
|---|---|---|---|---|
| `C1` | 22u / `CL21A226MAQNNNE` | FIT | U1 附近 VDD33 电源储能滤波 | GND; VDD33 |
| `C2` | 100n / `CC0603KRX7R9BB104` | FIT | U1 附近 VDD33 高频去耦 | GND; VDD33 |
| `C3` | 1u / `CL10A105KA8NNNC` | FIT | EN 对地时序／滤波电容 | EN; GND |
| `R1` | 10k / `0603WAF1002T5E` | FIT | EN 上拉至 VDD33 | EN; VDD33 |
| `U1` | ESP32-S31-WROOM-3-N16R16V | FIT · CONSIGN | ESP32-S31 主控模块；本地控制、联网及微控制器侧接口 | ACT_ADC; ACT_EN; BOOT60; BOOT61; EN; GND; ID_ADC; INHIBIT; K_BLOCK; K_RX; K_TX; LED; MDC; MDIO; NC; PHY_RESET_N; PWR_ST; STB_A; STB_B; TWAI0_RX; TWAI0_TX; TWAI1_RX; TWAI1_TX; UART_RX; UART_TX; USB_DM; USB_DP; USB_SJ_DN; USB_SJ_DP; V1OK; VDD33; VIN_ADC; WD_KICK; clki; crs_dv; rxd0; rxd1; tx_en; txd0; txd1 |

## 2. 车端电源与输入采样

F1、D1、D2 构成 U7 前级输入保护网络；开关降压级生成 CAR5。反馈、时序及纹波网络共同决定设计行为。F2 位于返回路径，不是绕过 USB 隔离的连接。

| 位号 | 标称值 / MPN | 状态 | 用途 | 连接网络 |
|---|---|---|---|---|
| `C65` | 2n2 / `0603B222K500NT` | FIT | BST 至 SW5 自举电容 | BST; SW5 |
| `C67` | 1n / `CL10B102KB8NNNC` | FIT | RIP 至 CAR5 纹波网络交流耦合 | CAR5; RIP |
| `C68` | 10n / `0603B103K500NT` | FIT | 纹波节点至 FB5 耦合电容 | FB5; RIP |
| `C70` | 2u2 100V / `C1206X225K101T` | FIT | PROT 输入电源旁路滤波 | GND; PROT |
| `C71` | 22u / `CL31A226KAHNNNE` | FIT | CAR5 输出储能／滤波电容 | CAR5; GND |
| `C72` | 22u / `CL31A226KAHNNNE` | FIT | CAR5 输出储能／滤波电容 | CAR5; GND |
| `D1` | SMBJ24CA / `SMBJ24CA-E3/52` | FIT | 车端 FUSED 对板侧 GND 的并联瞬态抑制 | FUSED; GND |
| `D2` | ES1D / `ES1D-E3/61T` | FIT | FUSED 至 PROT 串联反极性保护通路 | FUSED; PROT |
| `F1` | 0466001.NRHF | FIT | 车端输入串联保险丝，BAT 至 FUSED | BAT; FUSED |
| `F2` | MF-MSMF075/33X / `MF-MSMF075/33X-2` | FIT | VGND 至板侧 GND 返回通路可恢复保险丝 | GND; VGND |
| `L1` | XAL7050-473MEC | FIT · CONSIGN | SW5 至 CAR5 降压储能电感 | CAR5; SW5 |
| `R60` | 402k / `RC0603FR-07402KL` | FIT | PROT 至 UV 的上臂欠压检测电阻 | PROT; UV |
| `R61` | 100k / `0603WAF1003T5E` | FIT | UV 至 GND 的下臂欠压检测电阻 | GND; UV |
| `R62` | 31k6 / `0603WAF3162T5E` | FIT | RON 导通时间配置电阻 | GND; RON |
| `R63` | 31k6 / `0603WAF3162T5E` | FIT | CAR5 反馈分压上臂 | CAR5; FB5 |
| `R64` | 10k / `0603WAF1002T5E` | FIT | CAR5 反馈分压下臂 | FB5; GND |
| `R66` | 453k / `FRC0603F4533TS` | FIT | 反馈纹波注入网络的开关节点支路 | RIP; SW5 |
| `R100` | 150k / `0402WGF1503TCE` | FIT | VIN_ADC 电压采样分压上臂 | PROT; VIN_ADC |
| `R101` | 10k / `0402WGF1002TCE` | FIT | VIN_ADC 电压采样分压下臂 | GND; VIN_ADC |
| `U7` | LM5164QDDARQ1 / `LM5164DDAR` | FIT | 车端同步降压稳压器，PROT 至 CAR5 | BST; FB5; GND; NC; PROT; RON; SW5; UV |

## 3. 主机 USB-C 与电子保险丝

J1 提供 USB 2.0 数据与电源；R2/R3 分别用于两个 CC 引脚的受电端识别；D20/D21 保护高速差分信号线；U11 在 VBUS_P 前对输入供电进行保护。

| 位号 | 标称值 / MPN | 状态 | 用途 | 连接网络 |
|---|---|---|---|---|
| `C114` | 1u 25V / `CL05A105KA5NQNC` | FIT | 电子保险丝 VBUS 输入旁路 | GND_USB; VBUS |
| `C115` | 1u / `CL05A105KA5NQNC` | FIT | 电子保险丝 VBUS_P 输出旁路 | GND_USB; VBUS_P |
| `D20` | PESD5V0U1UL | FIT | HUSB_DP 对隔离地的静电防护 | GND_USB; HUSB_DP |
| `D21` | PESD5V0U1UL | FIT | HUSB_DM 对隔离地的静电防护 | GND_USB; HUSB_DM |
| `J1` | USB4105-GF-A-120 | FIT | USB-C 母座；隔离侧主机电源与 USB 数据 | CCA; CCB; GND_USB; HUSB_DM; HUSB_DP; NC; VBUS |
| `R2` | 5k1 / `0402WGF5101TCE` | FIT | CCA 对 GND_USB 的受电端识别下拉 | CCA; GND_USB |
| `R3` | 5k1 / `0402WGF5101TCE` | FIT | CCB 对 GND_USB 的受电端识别下拉 | CCB; GND_USB |
| `R114` | 100k / `0402WGF1003TCE` | FIT | USB_EN 分压配置上臂（VBUS） | USB_EN; VBUS |
| `R115` | 47k / `0402WGF4702TCE` | FIT | USB_EN 分压配置下臂（GND_USB） | GND_USB; USB_EN |
| `R116` | 150k 1% / `0402WGF1503TCE` | FIT | 电子保险丝限流设置电阻 | GND_USB; ILIM |
| `U11` | TPS25200DRVR | FIT | USB 侧电子保险丝，VBUS 至 VBUS_P | GND_USB; ILIM; NC; USB_EN; VBUS; VBUS_P |

## 4. USB 功能隔离

U13 跨越预期功能隔离边界传递 USB 数据；U14 提供隔离备用电源。GND_USB 与 GND 是不同的电气域。器件隔离耐压不能被视为本板安全认证。

| 位号 | 标称值 / MPN | 状态 | 用途 | 连接网络 |
|---|---|---|---|---|
| `C130` | 1u / `CL05A105KA5NQNC` | FIT | U13 第一侧 VBUS_P 本地旁路 | GND_USB; VBUS_P |
| `C131` | 1u / `CL05A105KA5NQNC` | FIT | U13 第一侧 V3P3V1 内部电源旁路 | GND_USB; V3P3V1 |
| `C132` | 2u2 / `TMK105CBJ225KV-F` | FIT | U13 第一侧 V1P8V1 储能去耦网络 | GND_USB; V1P8V1 |
| `C133` | 100n / `CL05B104KB54PNC` | FIT | U13 第一侧 V1P8V1 高频去耦网络 | GND_USB; V1P8V1 |
| `C134` | 100n / `CL05B104KB54PNC` | FIT | U13 第一侧 V1P8V1 高频去耦网络 | GND_USB; V1P8V1 |
| `C135` | 2u2 / `TMK105CBJ225KV-F` | FIT | U13 第一侧 V1P8V1 储能去耦网络 | GND_USB; V1P8V1 |
| `C136` | 1u / `CL05A105KA5NQNC` | FIT | U13 板侧 VDD33 去耦网络 | GND; VDD33 |
| `C137` | 2u2 / `TMK105CBJ225KV-F` | FIT | U13 板侧 V1P8V2 储能去耦网络 | GND; V1P8V2 |
| `C138` | 100n / `CL05B104KB54PNC` | FIT | U13 板侧 VDD33 去耦网络 | GND; VDD33 |
| `C140` | 15n / `GRM155R71E153KA61D` | FIT | U14 VBUS_P 输入高频旁路 | GND_USB; VBUS_P |
| `C141` | 10u 10V / `CL10A106MA8NRNC` | FIT | U14 VBUS_P 输入储能 | GND_USB; VBUS_P |
| `C142` | 15n / `GRM155R71E153KA61D` | FIT | U14 USB_ISO 隔离输出高频旁路 | GND; USB_ISO |
| `C143` | 22u 25V X5R / `CL21A226MAQNNNE` | FIT | U14 USB_ISO 隔离输出储能 | GND; USB_ISO |
| `C144` | 100n / `CL05B104KB54PNC` | FIT | U13 板侧 V1P8V2 高频去耦 | GND; V1P8V2 |
| `C145` | 2u2 / `TMK105CBJ225KV-F` | FIT | U13 板侧 V1P8V2 储能去耦网络 | GND; V1P8V2 |
| `R123` | 47k / `0402WGF4702TCE` | FIT | U14 ISO_EN 上拉至 VBUS_P | ISO_EN; VBUS_P |
| `U13` | ISOUSB211DPR | FIT · CONSIGN | 隔离 USB 地与板地两侧的 USB 2.0 数据中继 | GND; GND_USB; HUSB_DM; HUSB_DP; NC; USB_DM; USB_DP; V1OK; V1P8V1; V1P8V2; V3P3V1; VBUS_P; VDD33 |
| `U14` | UCC33420QRAQRQ1 | FIT · CONSIGN | 隔离 DC/DC 电源模块，VBUS_P 至 USB_ISO | GND; GND_USB; ISO_EN; USB_ISO; VBUS_P |

## 5. 电源路径选择

U12 根据已配置的优先级、限流及软启动网络选择 CAR5 或 USB_ISO 输出 SYSIN。现有功耗预算与切换记录是计算／模拟结果，不是实物测量。

| 位号 | 标称值 / MPN | 状态 | 用途 | 连接网络 |
|---|---|---|---|---|
| `C121` | 1u 10V / `CL05A105KA5NQNC` | FIT | CAR5 选择器输入旁路 | CAR5; GND |
| `C122` | 1u 10V / `CL05A105KA5NQNC` | FIT | USB_ISO 选择器输入旁路 | GND; USB_ISO |
| `C123` | 22u 10V / `0603X226M100NT` | FIT | SYSIN 选择器输出储能 | GND; SYSIN |
| `C124` | 100n / `CL05B104KB54PNC` | FIT | SS 软启动时序电容 | GND; SS |
| `R117` | 24k3 1% / `0402WGF2432TCE` | FIT | PR1 优先级检测分压上臂 | CAR5; PR1 |
| `R118` | 10k 1% / `0402WGF1002TCE` | FIT | PR1 优先级检测分压下臂 | GND; PR1 |
| `R119` | 16k2 1% / `0402WGF1622TCE` | FIT | CP2 比较／参考分压上臂 | CP2; VDD33 |
| `R120` | 10k 1% / `0402WGF1002TCE` | FIT | CP2 比较／参考分压下臂 | CP2; GND |
| `R121` | 10k / `0402WGF1002TCE` | FIT | PWR_ST 状态上拉电阻 | PWR_ST; VDD33 |
| `R122` | 80k6 1% / `0402WGF8062TCE` | FIT | ILM 限流设置电阻 | GND; ILM |
| `R139` | 270k 1% / `0402WGF2703TCE` | FIT | 电源优先级网络 PWR_ST 至 PR1 反馈电阻 | PR1; PWR_ST |
| `U12` | TPS2121RUXR | FIT | 双路电源选择器，CAR5 或 USB_ISO 至 SYSIN | CAR5; CP2; GND; ILM; PR1; PWR_ST; SS; SYSIN; USB_ISO |

## 6. 3.3 V 逻辑电源

U8 经 L2 将 SYSIN 降压至 VDD33。反馈电阻与输入／输出电容各有不同用途。设计设定值并不等于已验证的实测电压。

| 位号 | 标称值 / MPN | 状态 | 用途 | 连接网络 |
|---|---|---|---|---|
| `C82` | 22u 25V X5R / `CL21A226MAQNNNE` | FIT | SYSIN 降压输入储能 | GND; SYSIN |
| `C83` | 22u / `CL21A226MAQNNNE` | FIT | VDD33 输出储能 | GND; VDD33 |
| `L2` | SRN4018-2R2M / `SRN4018TA-2R2M` | FIT | SW3 至 VDD33 降压储能电感 | SW3; VDD33 |
| `R80` | 316k 1% / `RS-05K3163FT` | FIT | VDD33 反馈分压上臂 | FB3; VDD33 |
| `R81` | 100k / `0805W8F1003T5E` | FIT | VDD33 反馈分压下臂 | FB3; GND |
| `U8` | TPS62160DGKR | FIT | 同步降压稳压器，SYSIN 至 VDD33 | FB3; GND; NC; SW3; SYSIN; VDD33 |

## 7. 双路 CAN FD 物理层

U2/U3 负责车侧差分总线；U4 与偏置电阻支持设计中的发送禁止及待机默认状态。D5/D6 对差分线进行保护。以上是硬件设计功能，不代表已验证车辆兼容性。

| 位号 | 标称值 / MPN | 状态 | 用途 | 连接网络 |
|---|---|---|---|---|
| `C12` | 100n / `CC0603KRX7R9BB104` | FIT | CAN A 的 CAR5 电源旁路 | CAR5; GND |
| `C13` | 100n / `CC0603KRX7R9BB104` | FIT | CAN A 的 VDD33 IO 电源旁路 | GND; VDD33 |
| `C16` | 100n / `CC0603KRX7R9BB104` | FIT | CAN B 的 CAR5 电源旁路 | CAR5; GND |
| `C17` | 100n / `CC0603KRX7R9BB104` | FIT | CAN B 的 VDD33 IO 电源旁路 | GND; VDD33 |
| `C19` | 100n / `CC0603KRX7R9BB104` | FIT | U4 的 VDD33 电源旁路 | GND; VDD33 |
| `D5` | ESD2CANFD24DBZRQ1 | FIT | AH/AL 差分线静电防护 | AH; AL; GND |
| `D6` | ESD2CANFD24DBZRQ1 | FIT | BH/BL 差分线静电防护 | BH; BL; GND |
| `R10` | 10k / `0603WAF1002T5E` | FIT | STB_A 待机状态上拉 | STB_A; VDD33 |
| `R11` | 10k / `0603WAF1002T5E` | FIT | TXA 发送空闲状态上拉 | TXA; VDD33 |
| `R14` | 10k / `0603WAF1002T5E` | FIT | STB_B 待机状态上拉 | STB_B; VDD33 |
| `R15` | 10k / `0603WAF1002T5E` | FIT | TXB 发送空闲状态上拉 | TXB; VDD33 |
| `R18` | 4k7 / `0603WAF4701T5E` | FIT | 共享 INHIBIT 默认状态上拉 | INHIBIT; VDD33 |
| `R22` | 0R / `0603WAF0000T5E` | FIT | BH 至 B2 的零欧串联布线连接 | B2; BH |
| `R23` | 0R / `0603WAF0000T5E` | FIT | BL 至 B10 的零欧串联布线连接 | B10; BL |
| `U2` | TCAN1044AVDRQ1 | FIT | CAN A 收发器；板侧逻辑与 AH/AL 物理总线 | AH; AL; CAR5; GND; STB_A; TWAI0_RX; TXA; VDD33 |
| `U3` | TCAN1044AVDRQ1 | FIT | CAN B 收发器；板侧逻辑与 BH/BL 物理总线 | BH; BL; CAR5; GND; STB_B; TWAI1_RX; TXB; VDD33 |
| `U4` | SN74LVC2G32QDCURQ1 | FIT | 双路 CAN 共用的发送门控逻辑 | GND; INHIBIT; TWAI0_TX; TWAI1_TX; TXA; TXB; VDD33 |

## 8. K-line 物理层

U5 是物理层收发器。U9 与周边偏置网络实现预期的门控。K_VS 二极管通路和旁路电容独立于主控逻辑供电；相关限制参见已保留的故障分析。

| 位号 | 标称值 / MPN | 状态 | 用途 | 连接网络 |
|---|---|---|---|---|
| `C25` | 100n / `CC0603KRX7R9BB104` | FIT | U5 逻辑电源 VDD33 旁路 | GND; VDD33 |
| `C26` | 100n / `CC0603KRX7R9BB104` | FIT | U9 的 VDD33 电源旁路 | GND; VDD33 |
| `C94` | 100n 100V / `FCC0603B104K101CT` | FIT | K_VS 本地旁路滤波 | GND; K_VS |
| `D7` | ESD2CANFD24DBZRQ1 | FIT | K7 对地瞬态／静电保护器件 | GND; K7 |
| `D30` | BAT46WS | FIT | PROT 至 K_VS 二极管供电通路 | K_VS; PROT |
| `D31` | BAT46WS | FIT | K_ISO 至 K_VS 二极管耦合通路 | K_ISO; K_VS |
| `R20` | 0R / `0603WAF0000T5E` | FIT | K_ISO 至 K7 零欧串联布线连接 | K7; K_ISO |
| `R24` | 10k / `0603WAF1002T5E` | FIT | K_SAFE 默认状态上拉 | K_SAFE; VDD33 |
| `R25` | 10k / `0603WAF1002T5E` | FIT | K_RX 逻辑电平上拉 | K_RX; VDD33 |
| `R26` | 4k7 / `0603WAF4701T5E` | FIT | K_BLOCK 默认状态上拉 | K_BLOCK; VDD33 |
| `U5` | L9637D / `E-L9637D013TR` | FIT | K-line 物理层收发器 | GND; K_ISO; K_RX; K_SAFE; K_VS; NC; VDD33 |
| `U9` | SN74LVC2G32QDCURQ1 | FIT | K-line 发送抑制／控制的双门逻辑 | GND; INHIBIT; K_BLOCK; K_PRE; K_SAFE; K_TX; VDD33 |

## 9. 以太网物理层

U6 在主控 RMII 与 PHY 模拟差分线之间转换，T1 耦合线侧差分线，C90–C93 为串联交流耦合。Y1 与负载电容提供 PHY 晶体参考；配置和偏置网络确定预期工作条件。

| 位号 | 标称值 / MPN | 状态 | 用途 | 连接网络 |
|---|---|---|---|---|
| `C30` | 15p / `CL10C150JB8NNNC` | FIT | XI 晶体负载电容 | GND; XI |
| `C31` | 15p / `CL10C150JB8NNNC` | FIT | XO 晶体负载电容 | GND; XO |
| `C32` | 1u / `CL10A105KA8NNNC` | FIT | VCR／PHY 稳压节点旁路网络 | GND; VCR |
| `C33` | 100n / `CC0603KRX7R9BB104` | FIT | PHY VDD33 电源旁路网络 | GND; VDD33 |
| `C34` | 100n / `CC0603KRX7R9BB104` | FIT | PHY VDD33 电源旁路网络 | GND; VDD33 |
| `C35` | 100n / `CC0603KRX7R9BB104` | FIT | PHY VDD33 电源旁路网络 | GND; VDD33 |
| `C36` | 100n / `CC0603KRX7R9BB104` | FIT | PHY VDD33 电源旁路网络 | GND; VDD33 |
| `C37` | 22n / `CL10B223KB8NNNC` | FIT | PHY VDD33 电源旁路网络 | GND; VDD33 |
| `C38` | 470p / `TCC0603COG471J500CT` | FIT | VCR／PHY 稳压节点旁路网络 | GND; VCR |
| `C90` | 100n 100V / `FCC0603B104K101CT` | FIT | PP 至 D3 串联交流耦合电容 | D3; PP |
| `C91` | 100n 100V / `FCC0603B104K101CT` | FIT | PN 至 D11 串联交流耦合电容 | D11; PN |
| `C92` | 100n 100V / `FCC0603B104K101CT` | FIT | MP 至 D12 串联交流耦合电容 | D12; MP |
| `C93` | 100n 100V / `FCC0603B104K101CT` | FIT | MN 至 D13 串联交流耦合电容 | D13; MN |
| `R40` | 49R9 / `0603WAF499JT5E` | FIT | TP 至 VDD33 PHY 模拟端接电阻 | TP; VDD33 |
| `R41` | 49R9 / `0603WAF499JT5E` | FIT | TN 至 VDD33 PHY 模拟端接电阻 | TN; VDD33 |
| `R42` | 49R9 / `0603WAF499JT5E` | FIT | RP 至 VDD33 PHY 模拟端接电阻 | RP; VDD33 |
| `R43` | 49R9 / `0603WAF499JT5E` | FIT | RN 至 VDD33 PHY 模拟端接电阻 | RN; VDD33 |
| `R44` | 10k / `0603WAF1002T5E` | FIT | INTSEL 配置下拉 | GND; INTSEL |
| `R45` | 10k / `0603WAF1002T5E` | FIT | REGOFF 配置下拉 | GND; REGOFF |
| `R46` | 10k / `0603WAF1002T5E` | FIT | RXER／PHY 地址配置下拉 | GND; RXER |
| `R47` | 1k5 / `0603WAF1501T5E` | FIT | MDIO 管理总线上拉 | MDIO; VDD33 |
| `R48` | 12k1 1% / `RMS06FT1212` | FIT | RBIAS 精密偏置设置电阻 | GND; RBIAS |
| `R49` | 10k / `0603WAF1002T5E` | FIT | PHY_RESET_N 默认状态下拉 | GND; PHY_RESET_N |
| `R50` | 10k / `0603WAF1002T5E` | FIT | rxd0 逻辑配置／上拉 | VDD33; rxd0 |
| `R51` | 10k / `0603WAF1002T5E` | FIT | rxd1 逻辑配置／上拉 | VDD33; rxd1 |
| `R52` | 10k / `0603WAF1002T5E` | FIT | crs_dv 逻辑配置／上拉 | VDD33; crs_dv |
| `R53` | 33R / `0603WAF330JT5E` | FIT | CLK_SRC 至 clki 参考时钟串联阻尼电阻 | CLK_SRC; clki |
| `T1` | PT61017PEL | FIT | PHY 差分线与外部差分线之间的以太网磁性耦合 | MN; MP; NC; PN; PP; RN; RP; TN; TP; VDD33 |
| `U6` | LAN8742Ai-CZ-TR / `LAN8742AI-CZ-TR` | FIT | 10/100 以太网物理层收发器，MCU 侧 RMII | CLK_SRC; GND; INTSEL; MDC; MDIO; PHY_RESET_N; RBIAS; REGOFF; RN; RP; RXER; TN; TP; VCR; VDD33; XI; XO; crs_dv; rxd0; rxd1; tx_en; txd0; txd1 |
| `Y1` | ABM8-25.000MHZ-10-D1G-T / `NX3225SA-25MHz-STD-CSR-6` | FIT | PHY 的 25 MHz 晶体参考 | GND; XI; XO |

## 10. 外部监督

看门狗与默认状态网络用于设计监督；不能因存在看门狗就宣称整机具备已验证的功能安全等级。

| 位号 | 标称值 / MPN | 状态 | 用途 | 连接网络 |
|---|---|---|---|---|
| `C110` | 100n / `CC0603KRX7R9BB104` | FIT | U10 VDD33 电源旁路 | GND; VDD33 |
| `R110` | 10k / `0603WAF1002T5E` | FIT | WD_CWD 配置偏置至 VDD33 | VDD33; WD_CWD |
| `R111` | 100k / `0603WAF1003T5E` | FIT | WD_KICK 默认状态下拉 | GND; WD_KICK |
| `U10` | TPS3430WQDRCRQ1 | FIT · CONSIGN | 外部窗口看门狗，复位连接 EN | EN; GND; INHIBIT; NC; VDD33; WD_CWD; WD_KICK |

## 11. 状态指示

指示灯可用于观察预期电源或主控状态，但点亮不等于验证所有接口。

| 位号 | 标称值 / MPN | 状态 | 用途 | 连接网络 |
|---|---|---|---|---|
| `D10` | LTST-C190KSKT | FIT | CAR5 车端电源指示 LED | GND; IND0 |
| `D11` | LTST-C190KSKT | FIT | VDD33 电源指示 LED | GND; IND1 |
| `D12` | LTST-C190KSKT | FIT | 由主控 LED 信号驱动的状态 LED | GND; IND2 |
| `R90` | 2k2 / `0603WAF2201T5E` | FIT | D10 串联限流电阻 | CAR5; IND0 |
| `R91` | 1k / `0603WAF1001T5E` | FIT | D11 串联限流电阻 | IND1; VDD33 |
| `R92` | 1k / `0603WAF1001T5E` | FIT | D12 串联限流电阻 | IND2; LED |

## 12. 输入识别与监测辅助支路

识别分压与监测辅助支路属于硬件电路，不构成驾驶车辆或开启外部输出的授权，也不证明某适配器受支持。审查中的故障条件与策略限制见验证记录。

| 位号 | 标称值 / MPN | 状态 | 用途 | 连接网络 |
|---|---|---|---|---|
| `D8` | ESD2CANFD24DBZRQ1 | FIT | ACT8 对地瞬态／静电防护器件 | ACT8; GND |
| `Q30` | MMBT5401 / `MMBT5401LT1G` | FIT | ACT8 限流支路高边 PNP 三极管 | ACT_B; ACT_SW; PROT |
| `Q31` | MMBT3904 | FIT | Q30 驱动网络的 NPN 控制三极管 | ACT_G; ACT_PD; GND |
| `R104` | 100k / `0603WAF1003T5E` | FIT | KEY_IN 至 ID_ADC 识别采样分压上臂 | ID_ADC; KEY_IN |
| `R105` | 10k / `0603WAF1002T5E` | FIT | ID_ADC 识别采样分压下臂 | GND; ID_ADC |
| `R130` | 47k / `0402WGF4702TCE` | FIT | Q30 基极偏置至 PROT | ACT_B; PROT |
| `R131` | 22k / `0603WAF2202T5E` | FIT | ACT_PD 至 Q30 基极驱动电阻 | ACT_B; ACT_PD |
| `R132` | 10k / `0402WGF1002TCE` | FIT | ACT_EN 至 Q31 基极串联电阻 | ACT_EN; ACT_G |
| `R133` | 100k / `0402WGF1003TCE` | FIT | Q31 基极默认状态下拉 | ACT_G; GND |
| `R135` | 100k / `0402WGF1003TCE` | FIT | ACT_ADC 监测分压上臂 | ACT8; ACT_ADC |
| `R136` | 10k / `0402WGF1002TCE` | FIT | ACT_ADC 监测分压下臂 | ACT_ADC; GND |
| `R137` | 560R 0.5W ERJ-P06 / `ERJP06J561V` | FIT | ACT8 至 ACT_R 串联限流电阻 | ACT8; ACT_R |
| `R138` | 100R / `0805W8F1000T5E` | FIT | ACT_R 至 ACT_SW 附加串联电阻 | ACT_R; ACT_SW |

## 13. 固定尾线焊孔

PCB 保留 16 个焊接位置，但绑定的 13 芯固定尾线明确不装编号 4、9、15 的导线。表中的设计网络名称不是通用车辆 DLC 定义；具体适配以经授权的实际线束资料为准。

| 位号 | 标称值 / MPN | 状态 | 用途 | 连接网络 |
|---|---|---|---|---|
| `J101` | DLC1 | LOOM · 已规划导线 | 设计 KEY_IN 信号的固定尾线焊孔 | KEY_IN |
| `J102` | DLC2 | LOOM · 已规划导线 | B2 固定尾线焊孔（CAN B 布线连接） | B2 |
| `J103` | DLC3 | LOOM · 已规划导线 | D3 固定尾线焊孔（以太网线侧耦合） | D3 |
| `J104` | DLC4 | LOOM · 空位 | 预留 CHASSIS 焊孔；r19 尾线未安装导线 | CHASSIS |
| `J105` | DLC5 | LOOM · 已规划导线 | VGND 固定尾线焊孔（车端返回路径） | VGND |
| `J106` | DLC6 | LOOM · 已规划导线 | AH 固定尾线焊孔（CAN A 高端） | AH |
| `J107` | DLC7 | LOOM · 已规划导线 | K7 固定尾线焊孔（K-line 支路） | K7 |
| `J108` | DLC8 | LOOM · 已规划导线 | ACT8 固定尾线焊孔（受控检测／激活支路） | ACT8 |
| `J109` | DLC9 | LOOM · 空位 | 未连接预留焊孔；r19 尾线未安装导线 | NC |
| `J110` | DLC10 | LOOM · 已规划导线 | B10 固定尾线焊孔（CAN B 布线连接） | B10 |
| `J111` | DLC11 | LOOM · 已规划导线 | D11 固定尾线焊孔（以太网线侧耦合） | D11 |
| `J112` | DLC12 | LOOM · 已规划导线 | D12 固定尾线焊孔（以太网线侧耦合） | D12 |
| `J113` | DLC13 | LOOM · 已规划导线 | D13 固定尾线焊孔（以太网线侧耦合） | D13 |
| `J114` | DLC14 | LOOM · 已规划导线 | AL 固定尾线焊孔（CAN A 低端） | AL |
| `J115` | DLC15 | LOOM · 空位 | 未连接预留焊孔；r19 尾线未安装导线 | NC |
| `J116` | DLC16 | LOOM · 已规划导线 | BAT 固定尾线焊孔（车端电源输入） | BAT |
| `R5` | DNP chassis | DNP | CHASSIS 至 GND 的未装可选连接位置；不是已接通通路 | CHASSIS; GND |

## 14. 机械结构位置

| 位号 | 标称值 / MPN | 状态 | 用途 | 连接网络 |
|---|---|---|---|---|
| `H1` | M2 | FEATURE | M2 机械安装位置，非镀铜安装孔 | — |
| `H2` | M2 | FEATURE | M2 机械安装位置，非镀铜安装孔 | — |
| `H3` | M2 | FEATURE | M2 机械安装位置，非镀铜安装孔 | — |
| `H4` | M2 | FEATURE | M2 机械安装位置，非镀铜安装孔 | — |

## 15. 测试焊盘

这些是 PCB 上命名的探针焊盘，不是外部接插件，也不是刷写授权。TP5 为板侧 GND，而非独立 GND_USB 域。

| 位号 | 标称值 / MPN | 状态 | 用途 | 连接网络 |
|---|---|---|---|---|
| `TP1` | BOOT61 | FEATURE | BOOT61 信号测试焊盘 | BOOT61 |
| `TP2` | BOOT60 | FEATURE | BOOT60 信号测试焊盘 | BOOT60 |
| `TP3` | UART_RX | FEATURE | UART_RX 信号测试焊盘 | UART_RX |
| `TP4` | UART_TX | FEATURE | UART_TX 信号测试焊盘 | UART_TX |
| `TP5` | GND | FEATURE | 板侧 GND 测试参考焊盘 | GND |
| `TP6` | EN | FEATURE | EN 信号测试焊盘 | EN |
| `TP7` | VDD33 | FEATURE | VDD33 电源测试焊盘 | VDD33 |
| `TP8` | USB_SJ_DN | FEATURE | USB_SJ_DN 信号测试焊盘 | USB_SJ_DN |
| `TP9` | USB_SJ_DP | FEATURE | USB_SJ_DP 信号测试焊盘 | USB_SJ_DP |

## 关键器件厂商资料

查阅以下厂家数据手册核对功能、引脚、额定值和具体订货后缀；不应把单个器件的额定值推广成整机额定值。

| 位号 | 原厂资料 |
|---|---|
| U1 | [Espressif ESP32-S31-WROOM-3 / WROOM-3U](https://documentation.espressif.com/esp32-s31-wroom-3_wroom-3u_datasheet_en.pdf) |
| U2, U3 | [TI TCAN1044A-Q1 / TCAN1044AV-Q1](https://www.ti.com/product/TCAN1044A-Q1) |
| U4, U9 | [TI SN74LVC2G32-Q1](https://www.ti.com/product/SN74LVC2G32-Q1) |
| U5 | [STMicroelectronics L9637](https://www.st.com/en/automotive-analog-and-power/l9637.html) |
| U6 | [Microchip LAN8742A/LAN8742Ai](https://www.microchip.com/en-us/product/LAN8742A) |
| U7 (CAD) | [TI LM5164-Q1](https://www.ti.com/product/LM5164-Q1) |
| U7 (r19-b BOM) | [TI LM5164DDAR](https://www.ti.com/product/LM5164/part-details/LM5164DDAR) |
| U8 | [TI TPS62160](https://www.ti.com/product/TPS62160) |
| U10 | [TI TPS3430-Q1](https://www.ti.com/product/TPS3430-Q1) |
| U11 | [TI TPS25200](https://www.ti.com/product/TPS25200) |
| U12 | [TI TPS2121](https://www.ti.com/product/TPS2121) |
| U13 | [TI ISOUSB211DPR](https://www.ti.com/product/ISOUSB211/part-details/ISOUSB211DPR) |
| U14 | [TI UCC33420-Q1](https://www.ti.com/product/UCC33420-Q1) |
| D5–D8 | [TI ESD2CANFD24-Q1](https://www.ti.com/product/ESD2CANFD24-Q1) |
| D20–D21 | [Nexperia PESD5V0U1UL](https://www.nexperia.com/product/PESD5V0U1UL) |
| J1 | [GCT USB4105](https://gct.co/connector/usb4105) |
| T1 | [Bourns PT61017PEL](https://www.bourns.com/docs/Product-Datasheets/pt61017pel.pdf) |
| L1 | [Coilcraft XAL7050-473MEC](https://www.coilcraft.com/en-us/products/power/shielded-inductors/molded-inductor/xal/xal7050/xal7050-473/) |
| F2 | [Bourns MF-MSMF](https://bourns.com/docs/product-datasheets/mf-msmf.pdf) |
| L2 (r19-b BOM) | [Bourns SRN4018TA](https://www.bourns.com/docs/product-datasheets/srn4018ta.pdf) |
| Y1 (r19-b BOM family) | [NDK NX3225SA Standard](https://www.ndk.com/en/products/lineup/crystal-unit/NX3225SA-standard.html) |

## 源文件与复现

- [PCB / frozen electrical layout](../../integration/candidates/I4-E5-M4/integration/board/i4.kicad_pcb)
- [KiCad schematic](../../integration/candidates/I4-E5-M4/integration/board/i4.kicad_sch)
- [PCB design BOM](../../integration/candidates/I4-E5-M4/integration/board/bom.csv)
- [Named pad map](../../integration/candidates/I4-E5-M4/integration/board/pads.csv)
- [Assembly states and manufacturer data](../../integration/candidates/I4-E5-M4/DFM/assembly/BOM-E5.csv)
- [Current r19-b grouped procurement list](../../integration/candidates/I4-E5-M4/DFM/assembly/JLC-BOM-r19-b.csv)
- [Placement list](../../integration/candidates/I4-E5-M4/DFM/assembly/JLC-CPL.csv)
- [Harness bound mapping](../../integration/candidates/I4-E5-M4/DFM/harness/loom-e5.csv)
- [Frozen release binding](../../integration/candidates/I4-E5-M4/release/BINDING.json)
- [设计版图定位](BOARD-MAP.md) · [引脚与网络参考](PIN-NET-REFERENCE.md) · [验证状态](../VALIDATION.md)

PCB SHA-256: `bfe6cb254f51b77f799079a970da4653c1c5bde7725cd220cd322ca711eafb30`  
Schematic SHA-256: `0e03d7aadbacbc8c8a547843b9c94f9e2d25737e936d8f4db50bd684f787d439`

~~~bash
python3 tools/generate_component_atlas.py --check
# KiCad Python / pcbnew available:
/usr/bin/python3 tools/generate_component_atlas.py --check --verify-pcb
~~~

CSV 坐标为 KiCad 绝对坐标（mm），x = 100 + 设计 BOM x，y = 100 − 设计 BOM y；角度取 KiCad 值。此关系与所有 184 个 PCB 封装的实际位置核对。

工程解释来自 [component-roles.tsv](component-roles.tsv)；此文件按每个实际位号给出审阅过的功能描述，生成器严格校验全覆盖。修改设计时应同步审查解释，而不仅仅重新生成表格。
