# Component atlas · I4-E5 r19

[M4-U p6 · HOLD](../../integration/candidates/I4-E5-M4/M4U/) · [TAIL13-r1](../../integration/candidates/I4-E5-M4/M4U/HARNESS.md) · [r19-b A-b](../../integration/candidates/I4-E5-M4/M4U/review/A-b.csv) · Board and pin map frozen. Unpowered dry fit only.

[English](COMPONENT-ATLAS.md) · [简体中文](COMPONENT-ATLAS.zh-CN.md) · [CSV](component-atlas.csv)

This atlas covers **all 184 PCB references** in the frozen public r19 CAD (electrical baseline r18). A designator is not necessarily a placed part. Functional descriptions are engineering interpretations of the recorded circuit and component class, not claims of measured operation. Procurement classes describe the r19-b BOM, not real-time stock or a factory commitment.

![Actual r19 populated PCB CAD rendering](../media/r19-hero-front.jpg)

> Start with a reference → check its assembly state, specified part and design role → use the CSV for the exact footprint, center coordinates, named pad/signal/net mapping → cross-probe the native schematic and PCB. The frozen design takes precedence over this interpretive reference.

| Class | Count | Meaning |
|---|---:|---|
| FIT | 154 | Intended component placement; includes 5 consigned references |
| LOOM | 16 | Bare-board tail-wire land positions; bound 13-core tail leaves positions 4, 9 and 15 empty |
| FEATURE | 13 | Board features: 4 mounting holes and 9 probe lands |
| DNP | 1 | R5 deliberately unpopulated, so this footprint does not connect CHASSIS to GND |

The latest r19-b procurement groups contain 90 JLC_BASIC, 59 JLC_EXT and 5 CONSIGN references (154 total). Consigned references are U1, L1, U10, U13 and U14. The older BOM-E5.csv sourcing status must not replace the grouped r19-b procurement inputs.

The machine data carries all 612 named pad records, 565 non-NC and 47 NC. Physical lands sharing a pad number are counted rather than silently discarded. KiCad 10.0.8 independently reads 26 additional unnamed mechanical/paste pads, for 638 pad objects. This is not a pin count or placement count. NC means the pad is unconnected in the recorded design.

### CAD value versus procured MPN

The value field and the currently specified r19-b procurement MPN are separate facts. Notable items to review:

- U7: CAD value LM5164QDDARQ1; r19-b MPN LM5164DDAR. TI lists LM5164 as Catalog and LM5164-Q1 as Automotive; do not transfer the Q1 qualification to the BOM part.
- Y1: CAD value Abracon ABM8-25.000MHZ-10-D1G-T; r19-b specifies NDK NX3225SA-25MHz-STD-CSR-6. A crystal cannot be substituted on frequency alone; review load capacitance, ESR, tolerance and footprint.
- L2: CAD value SRN4018-2R2M; r19-b MPN SRN4018TA-2R2M. Review the exact series, current ratings, thermal behavior and dimensions.
- This reference neither changes the BOM nor authorizes fabrication. Review differences, physical assembly and acceptance under the existing HOLD gates.

## 1. Controller and reset

The controller uses the VDD33 logic rail. C1/C2 serve different decoupling roles; R1/C3 bias and filter EN. The schematic names the wires, not the firmware pin policy.

| Reference | Value / specified MPN | State | Design role | Connected nets |
|---|---|---|---|---|
| `C1` | 22u / `CL21A226MAQNNNE` | FIT | VDD33 bulk reservoir near U1 | GND; VDD33 |
| `C2` | 100n / `CC0603KRX7R9BB104` | FIT | VDD33 high-frequency local bypass near U1 | GND; VDD33 |
| `C3` | 1u / `CL10A105KA8NNNC` | FIT | EN-to-ground timing/filter capacitor | EN; GND |
| `R1` | 10k / `0603WAF1002T5E` | FIT | EN bias toward VDD33 | EN; VDD33 |
| `U1` | ESP32-S31-WROOM-3-N16R16V | FIT · CONSIGN | ESP32-S31 module; local control, networking and MCU-side interfaces | ACT_ADC; ACT_EN; BOOT60; BOOT61; EN; GND; ID_ADC; INHIBIT; K_BLOCK; K_RX; K_TX; LED; MDC; MDIO; NC; PHY_RESET_N; PWR_ST; STB_A; STB_B; TWAI0_RX; TWAI0_TX; TWAI1_RX; TWAI1_TX; UART_RX; UART_TX; USB_DM; USB_DP; USB_SJ_DN; USB_SJ_DP; V1OK; VDD33; VIN_ADC; WD_KICK; clki; crs_dv; rxd0; rxd1; tx_en; txd0; txd1 |

## 2. Vehicle power and input sensing

F1, D1 and D2 provide the protected input network for U7; the switching stage produces CAR5. Its feedback, timing and ripple network determine the design behavior. F2 is in the return path, not a bypass around USB isolation.

| Reference | Value / specified MPN | State | Design role | Connected nets |
|---|---|---|---|---|
| `C65` | 2n2 / `0603B222K500NT` | FIT | BST-to-SW5 bootstrap capacitor | BST; SW5 |
| `C67` | 1n / `CL10B102KB8NNNC` | FIT | AC coupling from RIP node to CAR5 in the ripple network | CAR5; RIP |
| `C68` | 10n / `0603B103K500NT` | FIT | Coupling capacitor from ripple node to FB5 | FB5; RIP |
| `C70` | 2u2 100V / `C1206X225K101T` | FIT | PROT input supply bypass | GND; PROT |
| `C71` | 22u / `CL31A226KAHNNNE` | FIT | CAR5 output reservoir/filter capacitors | CAR5; GND |
| `C72` | 22u / `CL31A226KAHNNNE` | FIT | CAR5 output reservoir/filter capacitors | CAR5; GND |
| `D1` | SMBJ24CA / `SMBJ24CA-E3/52` | FIT | Shunt TVS on FUSED to board GND | FUSED; GND |
| `D2` | ES1D / `ES1D-E3/61T` | FIT | Series reverse-polarity protection path FUSED to PROT | FUSED; PROT |
| `F1` | 0466001.NRHF | FIT | Vehicle input series fuse, BAT to FUSED | BAT; FUSED |
| `F2` | MF-MSMF075/33X / `MF-MSMF075/33X-2` | FIT | Resettable PTC in VGND-to-board-GND return path | GND; VGND |
| `L1` | XAL7050-473MEC | FIT · CONSIGN | SW5-to-CAR5 buck energy-storage inductor | CAR5; SW5 |
| `R60` | 402k / `RC0603FR-07402KL` | FIT | Upper UV sensing resistor from PROT | PROT; UV |
| `R61` | 100k / `0603WAF1003T5E` | FIT | Lower UV sensing resistor to GND | GND; UV |
| `R62` | 31k6 / `0603WAF3162T5E` | FIT | RON timing/programming resistor | GND; RON |
| `R63` | 31k6 / `0603WAF3162T5E` | FIT | Upper CAR5 feedback-divider resistor | CAR5; FB5 |
| `R64` | 10k / `0603WAF1002T5E` | FIT | Lower CAR5 feedback-divider resistor | FB5; GND |
| `R66` | 453k / `FRC0603F4533TS` | FIT | Switch-node leg of the feedback ripple-injection network | RIP; SW5 |
| `R100` | 150k / `0402WGF1503TCE` | FIT | Upper VIN_ADC sensing-divider resistor | PROT; VIN_ADC |
| `R101` | 10k / `0402WGF1002TCE` | FIT | Lower VIN_ADC sensing-divider resistor | GND; VIN_ADC |
| `U7` | LM5164QDDARQ1 / `LM5164DDAR` | FIT | Vehicle-side synchronous buck regulator, PROT to CAR5 | BST; FB5; GND; NC; PROT; RON; SW5; UV |

## 3. Host USB-C and eFuse

J1 exposes USB 2.0 data and power. R2/R3 identify a sink on the two CC pins. D20/D21 protect the two high-speed signal lines. U11 protects the input power domain before it feeds VBUS_P.

| Reference | Value / specified MPN | State | Design role | Connected nets |
|---|---|---|---|---|
| `C114` | 1u 25V / `CL05A105KA5NQNC` | FIT | eFuse input bypass on VBUS | GND_USB; VBUS |
| `C115` | 1u / `CL05A105KA5NQNC` | FIT | eFuse output bypass on VBUS_P | GND_USB; VBUS_P |
| `D20` | PESD5V0U1UL | FIT | ESD shunt for HUSB_DP | GND_USB; HUSB_DP |
| `D21` | PESD5V0U1UL | FIT | ESD shunt for HUSB_DM | GND_USB; HUSB_DM |
| `J1` | USB4105-GF-A-120 | FIT | USB-C receptacle; host power and USB data on isolated side | CCA; CCB; GND_USB; HUSB_DM; HUSB_DP; NC; VBUS |
| `R2` | 5k1 / `0402WGF5101TCE` | FIT | CCA sink-identification pull-down to GND_USB | CCA; GND_USB |
| `R3` | 5k1 / `0402WGF5101TCE` | FIT | CCB sink-identification pull-down to GND_USB | CCB; GND_USB |
| `R114` | 100k / `0402WGF1003TCE` | FIT | USB_EN divider upper leg from VBUS | USB_EN; VBUS |
| `R115` | 47k / `0402WGF4702TCE` | FIT | USB_EN divider lower leg to GND_USB | GND_USB; USB_EN |
| `R116` | 150k 1% / `0402WGF1503TCE` | FIT | eFuse current-limit setting resistor | GND_USB; ILIM |
| `U11` | TPS25200DRVR | FIT | USB-side eFuse, VBUS to VBUS_P | GND_USB; ILIM; NC; USB_EN; VBUS; VBUS_P |

## 4. Functional USB isolation

U13 carries USB data across the intended functional isolation boundary; U14 provides isolated backup power. GND_USB and GND are different domains. A component isolation rating is not a board-level safety certification.

| Reference | Value / specified MPN | State | Design role | Connected nets |
|---|---|---|---|---|
| `C130` | 1u / `CL05A105KA5NQNC` | FIT | U13 side-1 local VBUS_P bypass | GND_USB; VBUS_P |
| `C131` | 1u / `CL05A105KA5NQNC` | FIT | U13 side-1 V3P3V1 regulator bypass | GND_USB; V3P3V1 |
| `C132` | 2u2 / `TMK105CBJ225KV-F` | FIT | U13 side-1 V1P8V1 bulk bypass network | GND_USB; V1P8V1 |
| `C133` | 100n / `CL05B104KB54PNC` | FIT | U13 side-1 V1P8V1 high-frequency bypass network | GND_USB; V1P8V1 |
| `C134` | 100n / `CL05B104KB54PNC` | FIT | U13 side-1 V1P8V1 high-frequency bypass network | GND_USB; V1P8V1 |
| `C135` | 2u2 / `TMK105CBJ225KV-F` | FIT | U13 side-1 V1P8V1 bulk bypass network | GND_USB; V1P8V1 |
| `C136` | 1u / `CL05A105KA5NQNC` | FIT | U13 board-side VDD33 bypass network | GND; VDD33 |
| `C137` | 2u2 / `TMK105CBJ225KV-F` | FIT | U13 board-side V1P8V2 bulk bypass network | GND; V1P8V2 |
| `C138` | 100n / `CL05B104KB54PNC` | FIT | U13 board-side VDD33 bypass network | GND; VDD33 |
| `C140` | 15n / `GRM155R71E153KA61D` | FIT | U14 input high-frequency bypass on VBUS_P | GND_USB; VBUS_P |
| `C141` | 10u 10V / `CL10A106MA8NRNC` | FIT | U14 input reservoir on VBUS_P | GND_USB; VBUS_P |
| `C142` | 15n / `GRM155R71E153KA61D` | FIT | U14 isolated output high-frequency bypass on USB_ISO | GND; USB_ISO |
| `C143` | 22u 25V X5R / `CL21A226MAQNNNE` | FIT | U14 isolated output reservoir on USB_ISO | GND; USB_ISO |
| `C144` | 100n / `CL05B104KB54PNC` | FIT | U13 board-side V1P8V2 high-frequency bypass | GND; V1P8V2 |
| `C145` | 2u2 / `TMK105CBJ225KV-F` | FIT | U13 board-side V1P8V2 bulk bypass network | GND; V1P8V2 |
| `R123` | 47k / `0402WGF4702TCE` | FIT | U14 ISO_EN bias toward VBUS_P | ISO_EN; VBUS_P |
| `U13` | ISOUSB211DPR | FIT · CONSIGN | USB 2.0 data repeater between GND_USB and board GND domains | GND; GND_USB; HUSB_DM; HUSB_DP; NC; USB_DM; USB_DP; V1OK; V1P8V1; V1P8V2; V3P3V1; VBUS_P; VDD33 |
| `U14` | UCC33420QRAQRQ1 | FIT · CONSIGN | Isolated DC/DC power module, VBUS_P to USB_ISO | GND; GND_USB; ISO_EN; USB_ISO; VBUS_P |

## 5. Power-path selection

U12 combines CAR5 and USB_ISO into SYSIN using its configured priority, current-limit and soft-start network. The existing power budget and switchover records are calculations/simulations, not measured switching performance.

| Reference | Value / specified MPN | State | Design role | Connected nets |
|---|---|---|---|---|
| `C121` | 1u 10V / `CL05A105KA5NQNC` | FIT | CAR5 mux input bypass | CAR5; GND |
| `C122` | 1u 10V / `CL05A105KA5NQNC` | FIT | USB_ISO mux input bypass | GND; USB_ISO |
| `C123` | 22u 10V / `0603X226M100NT` | FIT | SYSIN mux output reservoir | GND; SYSIN |
| `C124` | 100n / `CL05B104KB54PNC` | FIT | SS soft-start timing capacitor | GND; SS |
| `R117` | 24k3 1% / `0402WGF2432TCE` | FIT | PR1 priority sensing upper resistor | CAR5; PR1 |
| `R118` | 10k 1% / `0402WGF1002TCE` | FIT | PR1 priority sensing lower resistor | GND; PR1 |
| `R119` | 16k2 1% / `0402WGF1622TCE` | FIT | CP2 comparison/reference sensing upper resistor | CP2; VDD33 |
| `R120` | 10k 1% / `0402WGF1002TCE` | FIT | CP2 comparison/reference sensing lower resistor | CP2; GND |
| `R121` | 10k / `0402WGF1002TCE` | FIT | PWR_ST status pull-up | PWR_ST; VDD33 |
| `R122` | 80k6 1% / `0402WGF8062TCE` | FIT | ILM current-limit setting resistor | GND; ILM |
| `R139` | 270k 1% / `0402WGF2703TCE` | FIT | PWR_ST-to-PR1 feedback resistor in source-priority network | PR1; PWR_ST |
| `U12` | TPS2121RUXR | FIT | Dual-input power multiplexer, CAR5 or USB_ISO to SYSIN | CAR5; CP2; GND; ILM; PR1; PWR_ST; SS; SYSIN; USB_ISO |

## 6. 3.3 V logic supply

U8 converts SYSIN to VDD33 through L2. Feedback resistors and input/output capacitors serve distinct functions. The output set-point does not establish a guaranteed measured rail.

| Reference | Value / specified MPN | State | Design role | Connected nets |
|---|---|---|---|---|
| `C82` | 22u 25V X5R / `CL21A226MAQNNNE` | FIT | SYSIN buck input reservoir | GND; SYSIN |
| `C83` | 22u / `CL21A226MAQNNNE` | FIT | VDD33 output reservoir | GND; VDD33 |
| `L2` | SRN4018-2R2M / `SRN4018TA-2R2M` | FIT | SW3-to-VDD33 buck energy-storage inductor | SW3; VDD33 |
| `R80` | 316k 1% / `RS-05K3163FT` | FIT | Upper VDD33 feedback-divider resistor | FB3; VDD33 |
| `R81` | 100k / `0805W8F1003T5E` | FIT | Lower VDD33 feedback-divider resistor | FB3; GND |
| `U8` | TPS62160DGKR | FIT | Synchronous buck regulator, SYSIN to VDD33 | FB3; GND; NC; SW3; SYSIN; VDD33 |

## 7. Dual CAN FD physical layers

U2/U3 handle vehicle-side differential buses; U4 and the bias resistors support the designed transmit inhibit and standby defaults. D5/D6 protect their differential pairs. These are hardware design features, not validated vehicle compatibility.

| Reference | Value / specified MPN | State | Design role | Connected nets |
|---|---|---|---|---|
| `C12` | 100n / `CC0603KRX7R9BB104` | FIT | CAN A CAR5 supply bypass | CAR5; GND |
| `C13` | 100n / `CC0603KRX7R9BB104` | FIT | CAN A VDD33 I/O supply bypass | GND; VDD33 |
| `C16` | 100n / `CC0603KRX7R9BB104` | FIT | CAN B CAR5 supply bypass | CAR5; GND |
| `C17` | 100n / `CC0603KRX7R9BB104` | FIT | CAN B VDD33 I/O supply bypass | GND; VDD33 |
| `C19` | 100n / `CC0603KRX7R9BB104` | FIT | U4 VDD33 bypass | GND; VDD33 |
| `D5` | ESD2CANFD24DBZRQ1 | FIT | ESD protection for AH/AL pair | AH; AL; GND |
| `D6` | ESD2CANFD24DBZRQ1 | FIT | ESD protection for BH/BL pair | BH; BL; GND |
| `R10` | 10k / `0603WAF1002T5E` | FIT | STB_A standby-state pull-up | STB_A; VDD33 |
| `R11` | 10k / `0603WAF1002T5E` | FIT | TXA transmit-idle pull-up | TXA; VDD33 |
| `R14` | 10k / `0603WAF1002T5E` | FIT | STB_B standby-state pull-up | STB_B; VDD33 |
| `R15` | 10k / `0603WAF1002T5E` | FIT | TXB transmit-idle pull-up | TXB; VDD33 |
| `R18` | 4k7 / `0603WAF4701T5E` | FIT | Shared INHIBIT default-state pull-up | INHIBIT; VDD33 |
| `R22` | 0R / `0603WAF0000T5E` | FIT | Zero-ohm series routing link BH to B2 | B2; BH |
| `R23` | 0R / `0603WAF0000T5E` | FIT | Zero-ohm series routing link BL to B10 | B10; BL |
| `U2` | TCAN1044AVDRQ1 | FIT | CAN A transceiver: board logic and AH/AL physical bus | AH; AL; CAR5; GND; STB_A; TWAI0_RX; TXA; VDD33 |
| `U3` | TCAN1044AVDRQ1 | FIT | CAN B transceiver: board logic and BH/BL physical bus | BH; BL; CAR5; GND; STB_B; TWAI1_RX; TXB; VDD33 |
| `U4` | SN74LVC2G32QDCURQ1 | FIT | Dual transmit gating logic shared by both CAN channels | GND; INHIBIT; TWAI0_TX; TWAI1_TX; TXA; TXB; VDD33 |

## 8. K-line physical layer

U5 is the physical-layer transceiver. U9 and the surrounding bias network implement the intended gating. The K_VS diode network and bypass capacitor are separate from the MCU logic supply; the retained fault analysis describes its limits.

| Reference | Value / specified MPN | State | Design role | Connected nets |
|---|---|---|---|---|
| `C25` | 100n / `CC0603KRX7R9BB104` | FIT | U5 logic supply VDD33 bypass | GND; VDD33 |
| `C26` | 100n / `CC0603KRX7R9BB104` | FIT | U9 VDD33 bypass | GND; VDD33 |
| `C94` | 100n 100V / `FCC0603B104K101CT` | FIT | K_VS local bypass | GND; K_VS |
| `D7` | ESD2CANFD24DBZRQ1 | FIT | Shunt transient/ESD device on K7 | GND; K7 |
| `D30` | BAT46WS | FIT | Diode feed from PROT to K_VS | K_VS; PROT |
| `D31` | BAT46WS | FIT | Diode coupling from K_ISO to K_VS | K_ISO; K_VS |
| `R20` | 0R / `0603WAF0000T5E` | FIT | Zero-ohm series routing link K_ISO to K7 | K7; K_ISO |
| `R24` | 10k / `0603WAF1002T5E` | FIT | K_SAFE default-state pull-up | K_SAFE; VDD33 |
| `R25` | 10k / `0603WAF1002T5E` | FIT | K_RX logic-level pull-up | K_RX; VDD33 |
| `R26` | 4k7 / `0603WAF4701T5E` | FIT | K_BLOCK default-state pull-up | K_BLOCK; VDD33 |
| `U5` | L9637D / `E-L9637D013TR` | FIT | K-line physical-layer transceiver | GND; K_ISO; K_RX; K_SAFE; K_VS; NC; VDD33 |
| `U9` | SN74LVC2G32QDCURQ1 | FIT | Dual gate for K-line transmit inhibit/control logic | GND; INHIBIT; K_BLOCK; K_PRE; K_SAFE; K_TX; VDD33 |

## 9. Ethernet physical layer

U6 joins MCU RMII to analog PHY pairs, T1 couples the line-side pairs, and C90–C93 provide series AC coupling. Y1 and its load capacitors establish the PHY reference. Strap and bias networks define the circuit's intended operating conditions.

| Reference | Value / specified MPN | State | Design role | Connected nets |
|---|---|---|---|---|
| `C30` | 15p / `CL10C150JB8NNNC` | FIT | XI crystal load capacitor | GND; XI |
| `C31` | 15p / `CL10C150JB8NNNC` | FIT | XO crystal load capacitor | GND; XO |
| `C32` | 1u / `CL10A105KA8NNNC` | FIT | VCR / PHY regulator-node bypass network | GND; VCR |
| `C33` | 100n / `CC0603KRX7R9BB104` | FIT | PHY VDD33 bypass network | GND; VDD33 |
| `C34` | 100n / `CC0603KRX7R9BB104` | FIT | PHY VDD33 bypass network | GND; VDD33 |
| `C35` | 100n / `CC0603KRX7R9BB104` | FIT | PHY VDD33 bypass network | GND; VDD33 |
| `C36` | 100n / `CC0603KRX7R9BB104` | FIT | PHY VDD33 bypass network | GND; VDD33 |
| `C37` | 22n / `CL10B223KB8NNNC` | FIT | PHY VDD33 bypass network | GND; VDD33 |
| `C38` | 470p / `TCC0603COG471J500CT` | FIT | VCR / PHY regulator-node bypass network | GND; VCR |
| `C90` | 100n 100V / `FCC0603B104K101CT` | FIT | Series AC-coupling capacitor PP to D3 | D3; PP |
| `C91` | 100n 100V / `FCC0603B104K101CT` | FIT | Series AC-coupling capacitor PN to D11 | D11; PN |
| `C92` | 100n 100V / `FCC0603B104K101CT` | FIT | Series AC-coupling capacitor MP to D12 | D12; MP |
| `C93` | 100n 100V / `FCC0603B104K101CT` | FIT | Series AC-coupling capacitor MN to D13 | D13; MN |
| `R40` | 49R9 / `0603WAF499JT5E` | FIT | TP-to-VDD33 PHY analog termination resistor | TP; VDD33 |
| `R41` | 49R9 / `0603WAF499JT5E` | FIT | TN-to-VDD33 PHY analog termination resistor | TN; VDD33 |
| `R42` | 49R9 / `0603WAF499JT5E` | FIT | RP-to-VDD33 PHY analog termination resistor | RP; VDD33 |
| `R43` | 49R9 / `0603WAF499JT5E` | FIT | RN-to-VDD33 PHY analog termination resistor | RN; VDD33 |
| `R44` | 10k / `0603WAF1002T5E` | FIT | INTSEL configuration pull-down | GND; INTSEL |
| `R45` | 10k / `0603WAF1002T5E` | FIT | REGOFF configuration pull-down | GND; REGOFF |
| `R46` | 10k / `0603WAF1002T5E` | FIT | RXER/PHY address strap pull-down | GND; RXER |
| `R47` | 1k5 / `0603WAF1501T5E` | FIT | MDIO management-bus pull-up | MDIO; VDD33 |
| `R48` | 12k1 1% / `RMS06FT1212` | FIT | RBIAS precision bias-setting resistor | GND; RBIAS |
| `R49` | 10k / `0603WAF1002T5E` | FIT | PHY_RESET_N default-state pull-down | GND; PHY_RESET_N |
| `R50` | 10k / `0603WAF1002T5E` | FIT | rxd0 logic strap/pull-up | VDD33; rxd0 |
| `R51` | 10k / `0603WAF1002T5E` | FIT | rxd1 logic strap/pull-up | VDD33; rxd1 |
| `R52` | 10k / `0603WAF1002T5E` | FIT | crs_dv logic strap/pull-up | VDD33; crs_dv |
| `R53` | 33R / `0603WAF330JT5E` | FIT | Series reference-clock damping resistor, CLK_SRC to clki | CLK_SRC; clki |
| `T1` | PT61017PEL | FIT | Ethernet magnetic coupling between PHY pairs and line-side pairs | MN; MP; NC; PN; PP; RN; RP; TN; TP; VDD33 |
| `U6` | LAN8742Ai-CZ-TR / `LAN8742AI-CZ-TR` | FIT | 10/100 Ethernet physical-layer transceiver with MCU-side RMII | CLK_SRC; GND; INTSEL; MDC; MDIO; PHY_RESET_N; RBIAS; REGOFF; RN; RP; RXER; TN; TP; VCR; VDD33; XI; XO; crs_dv; rxd0; rxd1; tx_en; txd0; txd1 |
| `Y1` | ABM8-25.000MHZ-10-D1G-T / `NX3225SA-25MHz-STD-CSR-6` | FIT | 25 MHz crystal reference for PHY | GND; XI; XO |

## 10. External supervision

The watchdog and default-state network support the design supervision strategy, not an independently established system safety rating.

| Reference | Value / specified MPN | State | Design role | Connected nets |
|---|---|---|---|---|
| `C110` | 100n / `CC0603KRX7R9BB104` | FIT | U10 VDD33 bypass | GND; VDD33 |
| `R110` | 10k / `0603WAF1002T5E` | FIT | WD_CWD configuration bias toward VDD33 | VDD33; WD_CWD |
| `R111` | 100k / `0603WAF1003T5E` | FIT | WD_KICK default-state pull-down | GND; WD_KICK |
| `U10` | TPS3430WQDRCRQ1 | FIT · CONSIGN | External window watchdog with reset connection to EN | EN; GND; INHIBIT; NC; VDD33; WD_CWD; WD_KICK |

## 11. Visual indicators

An indicator can represent intended rail or controller status; illumination alone cannot establish that the board or all interfaces work.

| Reference | Value / specified MPN | State | Design role | Connected nets |
|---|---|---|---|---|
| `D10` | LTST-C190KSKT | FIT | CAR5 rail indicator LED | GND; IND0 |
| `D11` | LTST-C190KSKT | FIT | VDD33 rail indicator LED | GND; IND1 |
| `D12` | LTST-C190KSKT | FIT | MCU LED signal indicator LED | GND; IND2 |
| `R90` | 2k2 / `0603WAF2201T5E` | FIT | D10 series current-limiting resistor | CAR5; IND0 |
| `R91` | 1k / `0603WAF1001T5E` | FIT | D11 series current-limiting resistor | IND1; VDD33 |
| `R92` | 1k / `0603WAF1001T5E` | FIT | D12 series current-limiting resistor | IND2; LED |

## 12. Input identification and monitored auxiliary branch

The identification divider and monitored auxiliary branch are hardware circuits, not permission to drive a vehicle or proof of a supported adapter. The reviewed fault conditions and policy limits are retained in the validation record.

| Reference | Value / specified MPN | State | Design role | Connected nets |
|---|---|---|---|---|
| `D8` | ESD2CANFD24DBZRQ1 | FIT | Shunt transient/ESD device on ACT8 | ACT8; GND |
| `Q30` | MMBT5401 / `MMBT5401LT1G` | FIT | PNP high-side transistor in current-limited ACT8 branch | ACT_B; ACT_SW; PROT |
| `Q31` | MMBT3904 | FIT | NPN control transistor for Q30 driver network | ACT_G; ACT_PD; GND |
| `R104` | 100k / `0603WAF1003T5E` | FIT | Upper ID_ADC sensing-divider resistor from KEY_IN | ID_ADC; KEY_IN |
| `R105` | 10k / `0603WAF1002T5E` | FIT | Lower ID_ADC sensing-divider resistor to GND | GND; ID_ADC |
| `R130` | 47k / `0402WGF4702TCE` | FIT | Q30 base bias to PROT | ACT_B; PROT |
| `R131` | 22k / `0603WAF2202T5E` | FIT | Q30 base drive resistor from ACT_PD | ACT_B; ACT_PD |
| `R132` | 10k / `0402WGF1002TCE` | FIT | Q31 base series resistor from ACT_EN | ACT_EN; ACT_G |
| `R133` | 100k / `0402WGF1003TCE` | FIT | Q31 base default-state pull-down | ACT_G; GND |
| `R135` | 100k / `0402WGF1003TCE` | FIT | Upper ACT_ADC sensing-divider resistor | ACT8; ACT_ADC |
| `R136` | 10k / `0402WGF1002TCE` | FIT | Lower ACT_ADC sensing-divider resistor | ACT_ADC; GND |
| `R137` | 560R 0.5W ERJ-P06 / `ERJP06J561V` | FIT | Series current-limiting resistor from ACT8 to ACT_R | ACT8; ACT_R |
| `R138` | 100R / `0805W8F1000T5E` | FIT | Additional series resistor between ACT_R and ACT_SW | ACT_R; ACT_SW |

## 13. Fixed-tail landing pattern

The board retains 16 landing positions, but the bound 13-core tail intentionally leaves positions 4, 9 and 15 empty. These design nets do not define a universal vehicle DLC pinout. Use the actual authorized adapter documentation for the specific fit.

| Reference | Value / specified MPN | State | Design role | Connected nets |
|---|---|---|---|---|
| `J101` | DLC1 | LOOM · tail wire | Fixed-tail land for design KEY_IN signal | KEY_IN |
| `J102` | DLC2 | LOOM · tail wire | Fixed-tail land B2 (CAN B routing link) | B2 |
| `J103` | DLC3 | LOOM · tail wire | Fixed-tail land D3 (Ethernet line-side coupling) | D3 |
| `J104` | DLC4 | LOOM · empty | CHASSIS land reserved; no installed r19 tail conductor | CHASSIS |
| `J105` | DLC5 | LOOM · tail wire | Fixed-tail land VGND (vehicle return) | VGND |
| `J106` | DLC6 | LOOM · tail wire | Fixed-tail land AH (CAN A high) | AH |
| `J107` | DLC7 | LOOM · tail wire | Fixed-tail land K7 (K-line branch) | K7 |
| `J108` | DLC8 | LOOM · tail wire | Fixed-tail land ACT8 (controlled sensing/activation branch) | ACT8 |
| `J109` | DLC9 | LOOM · empty | Unconnected reserved land; no installed r19 tail conductor | NC |
| `J110` | DLC10 | LOOM · tail wire | Fixed-tail land B10 (CAN B routing link) | B10 |
| `J111` | DLC11 | LOOM · tail wire | Fixed-tail land D11 (Ethernet line-side coupling) | D11 |
| `J112` | DLC12 | LOOM · tail wire | Fixed-tail land D12 (Ethernet line-side coupling) | D12 |
| `J113` | DLC13 | LOOM · tail wire | Fixed-tail land D13 (Ethernet line-side coupling) | D13 |
| `J114` | DLC14 | LOOM · tail wire | Fixed-tail land AL (CAN A low) | AL |
| `J115` | DLC15 | LOOM · empty | Unconnected reserved land; no installed r19 tail conductor | NC |
| `J116` | DLC16 | LOOM · tail wire | Fixed-tail land BAT (vehicle supply input) | BAT |
| `R5` | DNP chassis | DNP | Unpopulated CHASSIS-to-GND optional link; not a fitted connection | CHASSIS; GND |

## 14. Mechanical features

| Reference | Value / specified MPN | State | Design role | Connected nets |
|---|---|---|---|---|
| `H1` | M2 | FEATURE | M2 mounting feature, non-plated hole | — |
| `H2` | M2 | FEATURE | M2 mounting feature, non-plated hole | — |
| `H3` | M2 | FEATURE | M2 mounting feature, non-plated hole | — |
| `H4` | M2 | FEATURE | M2 mounting feature, non-plated hole | — |

## 15. Probe/test lands

These are named PCB probe lands, not connectors or authorization for flashing. TP5 is board GND, not the separate GND_USB domain.

| Reference | Value / specified MPN | State | Design role | Connected nets |
|---|---|---|---|---|
| `TP1` | BOOT61 | FEATURE | Probe land for BOOT61 signal | BOOT61 |
| `TP2` | BOOT60 | FEATURE | Probe land for BOOT60 signal | BOOT60 |
| `TP3` | UART_RX | FEATURE | Probe land for UART_RX signal | UART_RX |
| `TP4` | UART_TX | FEATURE | Probe land for UART_TX signal | UART_TX |
| `TP5` | GND | FEATURE | Board-side GND probe reference | GND |
| `TP6` | EN | FEATURE | Probe land for EN signal | EN |
| `TP7` | VDD33 | FEATURE | Probe land for VDD33 supply | VDD33 |
| `TP8` | USB_SJ_DN | FEATURE | Probe land for USB_SJ_DN signal | USB_SJ_DN |
| `TP9` | USB_SJ_DP | FEATURE | Probe land for USB_SJ_DP signal | USB_SJ_DP |

## Primary component documentation

Use the manufacturer documents to verify functions, pin definitions, ratings and ordering suffixes. Component characteristics are not system ratings.

| References | Manufacturer documentation |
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

## Sources and reproducibility

- [PCB / frozen electrical layout](../../integration/candidates/I4-E5-M4/integration/board/i4.kicad_pcb)
- [KiCad schematic](../../integration/candidates/I4-E5-M4/integration/board/i4.kicad_sch)
- [PCB design BOM](../../integration/candidates/I4-E5-M4/integration/board/bom.csv)
- [Named pad map](../../integration/candidates/I4-E5-M4/integration/board/pads.csv)
- [Assembly states and manufacturer data](../../integration/candidates/I4-E5-M4/DFM/assembly/BOM-E5.csv)
- [Current r19-b grouped procurement list](../../integration/candidates/I4-E5-M4/DFM/assembly/JLC-BOM-r19-b.csv)
- [Placement list](../../integration/candidates/I4-E5-M4/DFM/assembly/JLC-CPL.csv)
- [Harness bound mapping](../../integration/candidates/I4-E5-M4/DFM/harness/loom-e5.csv)
- [Frozen release binding](../../integration/candidates/I4-E5-M4/release/BINDING.json)
- [Board locator](BOARD-MAP.md) · [Pin and net reference](PIN-NET-REFERENCE.md) · [Validation state](../VALIDATION.md)

PCB SHA-256: `bfe6cb254f51b77f799079a970da4653c1c5bde7725cd220cd322ca711eafb30`  
Schematic SHA-256: `0e03d7aadbacbc8c8a547843b9c94f9e2d25737e936d8f4db50bd684f787d439`

~~~bash
python3 tools/generate_component_atlas.py --check
# KiCad Python / pcbnew available:
/usr/bin/python3 tools/generate_component_atlas.py --check --verify-pcb
~~~

CSV positions use absolute KiCad mm: x = 100 + design BOM x, y = 100 − design BOM y. Rotation is the KiCad angle; all 184 footprints were independently checked against those coordinates.

Engineering interpretations live in [component-roles.tsv](component-roles.tsv). The generator requires one description per real reference. Review the interpretation when the circuit changes, rather than only regenerating the table.
