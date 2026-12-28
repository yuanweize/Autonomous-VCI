# M4-U p7 · Verification record · 2026-12-28

**0/50 physical checks complete.** [Serial record](review/acceptance.csv) · [Gate owners and closure evidence](BLOCKERS.md). No board, vehicle, RF, thermal, enumeration or desktop/mobile hardware test. Only dry-fit printing and offline simulation are open. Record a separate copy per unit, preserving the blank template, raw paths, target vs read-back firmware identity, instruments, calibration, operator and independent review. Failed or missing checks block advancement.

## Mechanical evidence · FIT_ONLY

[Build and measurements](BUILD.md) · [FreeCAD changes](review/change.json) · [intersections](review/fit.json) · [height](review/limits.json) · [STL and 3MF](review/mesh.json) · [sliced paths](review/toolpath.json) · [slice statistics](slice.json). No real cable, latch, spring, contact, solder meniscus, screw preload, optical isolation, RF, thermal or printed sample evidence. All measurements in mm, volumes in mm³. Nominal fit and sampled limits only.

[Assembly sweep](review/motion.json) · STEP round-trip verified 349 public and 603 local solids. At Z offsets 0.25, 1, 3, 6, 12 and 25, the board group and lid cleared the tested mating parts in both checks, including a local run with the supplier insert. These are discrete samples. The maximum wire insulation and conductor transition share 0.013091 mm³. Verify strip length and real solder fillets. The insert to trial guide nominal gap is 0.20. No measured pull retention.

[Assembly reload](review/assembly.json) lists solid counts, STEP validity and volume deltas. [Window sweep](review/sections.json) covers ten heights, from 0 to 12 mm. [J1 failure samples](review/fit.json) bound this dry-fit trial. Use two physical cables under P12 before accepting the split. Earlier electronics, firmware, browser and unchanged accessory checks below apply by frozen input identity. The p7 package check repeats the public manifest, board identity, host build and harness tables locally.

## r19 fab / r18 electrical · 同版核查

KiCad 10.0.7. Re-ran ERC, zone refill, DRC, parity and opens with zero configured violations. The first netlist check passed after date normalization alone. A second isolated comparison also normalized the source path. [Strict mode](review/strict.txt) retains ten missing courtyards (U1 and nine probes) and two 0.025 mm VBUS_P via centering offsets. No waiver for manufacturing. r18/r19 shared non-legend fingerprint. Functional isolation minimum 0.60 mm. Six copper layers, 352 PTH, 6 NPTH, 332 Type VII including 5 via-in-pad and 586 stencil apertures. [CAM re-export](review/CAM.txt) matched 14 Gerber/drill files after metadata normalization, plus job comparison, identical CPL, via-fill and stencil tables. Same 154 designators in assembly BOM and placement. Preserve r19-b supplier changes at D5–8 and D20/21, never replace it with a regenerated base list. P0 pending ID-1, J1 review, supplier sign-off, incoming inspection, section, X-ray, continuity and isolation screens.

- P1–P4, P7, P9, P11 · 隔离、双源异常、反灌、启动、温度与端口电流、ADC、激活故障与地偏移均待受控台架。181 个静态故障模型无规则违反，12 个注入待审。沿用 r13 行为模型，策略内切换 256/256。超策略掉电 62/64，最低 2.962 V，启动 125/128，最低 2.939 V。比较器慢斜坡抖动和启动瞬态未关闭。M1 预算最坏 533 mA 超 500，M3 604 mA 超 590 下限。禁止从模型推导上电许可。
- P5, P6, P13, P14 · 测静默默认态、看门狗窗口、读回、休眠和唤醒，再按每台独立证据审查等级。TP3/TP4 为板 RX/TX，TP8/TP9 为 USB_SJ_DN/DP，固件选 USB Serial/JTAG 控制台，不能把 TP8/9 接成 UART。未验证控制台、未改变等级。P14 等级 1 需 P0–12 完成，等级 2 还需通信台架通过。P16 实车项必须独立授权，不能以验收命令代替试验。
- P10, P17 · USB 段差长 0.00/0.11 mm，PHY 侧 TP/RP 对差长 2.46/1.03 mm，CAN A/B 2.94/5.49 mm。跨层与回流、阻抗、USB HS 眼图、以太网 TDR、双 CAN FD 误码与 K 线初始化仍需测量。F11 线没有 K 线。

## hostlink 0.4.0 · 功能与证据

Target sources compiled and linked for ESP32-S31 on ESP-IDF 6.1.1. Build identity is embedded. The first isolated build lacked the original Git identity and differed, then an isolated rebuild using the frozen identity and same source digest reproduced the target application byte for byte. No flash, OTA, fuse or acceptance writes. No binary distributed. [Frozen UI](../hostlink/ui/index.html) and the separate bilingual public host preview have different presentation.

| Path | Implemented and compiled / 离线范围 | Still untested / 待实测 |
|---|---|---|
| J1 → ISOUSB211 → CDC-NCM → browser | Descriptor and simulated USB checks. 电脑 USB 配置成功后关热点 | P8 Win11/macOS 枚举、掉线恢复、P4 预算 |
| S31 SoftAP → browser | PC or phone via Wi-Fi only for phones. 手机视口模拟，USB 供电与 USB 已配置分开处理 | P8 iOS/Android、桌面、射频、切换和并发拒绝 |
| Pairing and session | 配对、持久化、重连、拒绝重放、单会话、拔线停会话、撤权、未验收禁用均有主机模拟 | P5、P7、P8、P14、P15 含错误适配线和物理无输出 |
| CAN → listen / SLCAN | Level 1, passive vehicle path. TCP 3333, vehicle TX rejection simulated | P10/P15 双路、无 ACK、静默与故障恢复 |
| D-CAN → diagnostics / ELM subset | Level 2. 合成 ECU、浏览器、TCP 35000、读数及拒绝策略 | P15 实台架、第三方 App、F11 地址和授权工具 |
| PHY → ENET / DoIP tooling | Level 2. L2 bridge, activation and policy logic only. 无 IP 转发或 NAT | P9/P10/P16 流量、掉线、DHCP 与链路本地寻址、授权工具发现。无链路本地回退实现 |
| K-line | Dedicated driver, BENCH only here | P10/P17 时序、异常退出与静默 |

Local regression on frozen candidate · 61 core, 63 policy, 50,984 vehicle checks, 69 pin, 72 USB descriptors, browser 82/82. Mutation 9/11 caught, TX and activation redundant guard mutants survived. Separate bilingual host preview 43 checks in Chrome 159. Synthetic data only. No F11 interoperability, J2534, programming or production claim. No vehicle-writing flow authorized.

## Unit record · 记录规则

Every limits field below is a design target for qualified review. Unknown results must stay blank. Do not apply high voltage, energize or connect a vehicle under this release. Acceptance level changes require independent evidence and authorization. The console mapping follows [target configuration](../hostlink/firmware/sdkconfig.defaults) and [implementation](../hostlink/firmware/main/main.c). J1 is a separate OTG data path.
