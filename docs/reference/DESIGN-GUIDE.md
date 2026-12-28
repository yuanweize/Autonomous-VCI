# Hardware design guide

[M4-U p7 · HOLD](../../integration/candidates/I4-E5-M4/M4U/) · [TAIL13-r1](../../integration/candidates/I4-E5-M4/M4U/HARNESS.md) · [r19-b A-b](../../integration/candidates/I4-E5-M4/M4U/review/A-b.csv) · Board and pin map frozen. Unpowered dry fit only.

**Autonomous-VCI · I4-E5 r19 / hostlink 0.4.0**  
[简体中文](DESIGN-GUIDE.zh-CN.md) · [Component reference](COMPONENT-ATLAS.md) · [Pin & net reference](PIN-NET-REFERENCE.md) · [Board map](BOARD-MAP.md)

This guide explains the engineering of a vehicle communication interface (VCI): follow the power, signals and control decisions from each connector through the circuit and into the software. It is intended for hardware engineers, embedded developers and newcomers reading their first multi-bus automotive schematic. The companion references provide the exhaustive part and pad lookup.

> **Engineering scope.** This is the frozen r19 design, not an installed or validated vehicle adapter. The published package remains **HOLD** pending supplier, first-article and physical tests. All voltages, timing and performance examples below are design facts, calculations or simulation results—not measurements from built hardware. Use the offline simulator to explore the system; see [validation and release gates](../VALIDATION.md) before considering hardware work.

<img src="../media/r19-hero-front.jpg" alt="Populated Autonomous-VCI r19 PCB with the module and real component placement" width="100%">

## 01 · System architecture

A VCI is an interface between a diagnostic application and the electrical communication links used by vehicle control units. It is not itself an ECU programmer, a universal vehicle protocol decoder or a vehicle controller. The design separates **vehicle transport**, **embedded policy**, **host transport**, and **power domains**.

```mermaid
flowchart LR
  subgraph V["Vehicle-facing domain · GND"]
    direction TB
    H["13-core fixed-tail / profiled adapter"]
    CA["U2 · CAN A PHY"]
    CB["U3 · CAN B PHY"]
    K["U5 · K-line PHY"]
    E["T1 + U6 · Ethernet PHY"]
    H <--> CA
    H <--> CB
    H <--> K
    H <--> E
  end
  subgraph B["Embedded board · GND"]
    direction TB
    G["U4 / U9 · hardware TX gating"]
    M["U1 · ESP32-S31<br/>CAN / UART / Ethernet MAC"]
    S["Session supervisor<br/>Electrical and client state"]
    P["Protocol / service policy"]
    I["Local API + dashboard"]
    W["Wi-Fi SoftAP"]
    G <--> M
    M <--> S <--> P <--> I
    I <--> W
    U["U10 · independent watchdog"] -.-> M
    S -.-> G
    S -.-> E
  end
  subgraph HST["Host-facing USB island · GND_USB"]
    direction TB
    USB["J1 · USB-C USB 2.0"]
  end
  CA <--> G
  CB <--> G
  K <--> G
  E <--> M
  USB <-->|Data across isolation barrier| ISO["U13 · USB isolator"]
  ISO <--> M
  W <--> Client["Local browser or host app"]
  USB <--> Client
```

*Logical signal diagram, not a wiring specification. Receive paths go directly to U1; the U4/U9 gating applies to transmit logic. The actual netlist, footprint and hardware source determine connectivity.*

| Design decision | Why it matters | Engineering consequence |
| --- | --- | --- |
| One compute module, separate physical transceivers | Reuse software while respecting each bus's electrical behavior | CAN FD, K-line and Ethernet are distinct circuits; a protocol cannot be added by changing a UI label |
| Profiled fixed-tail adapter | Vehicle connector assignments differ between applications | The adapter identity and released harness documentation must agree; the connector image is not a pinout |
| Functional USB isolation | Limit unintended host–vehicle ground paths | Isolate data **and** backup power; PCB geometry and grounding determine the assembly result |
| Two alternate local host links | One local UI with a physically wired or wireless connection | Firmware power policy makes the configured USB network and Wi-Fi alternatives rather than unrestricted simultaneous links |
| Fail-silent hardware defaults | A software crash or reset should not automatically enable a vehicle output | Pull resistors, logic gates, transceiver standby and independent watchdog complement session policy |
| Shared portable C core | Develop and test policy independently of electronics | Use the host simulation before attempting a target change; simulation is not physical validation |

## 02 · Read the schematic like an engineer

The [editable schematic](../../integration/candidates/I4-E5-M4/integration/board/i4.kicad_sch), [PCB layout](../../integration/candidates/I4-E5-M4/integration/board/i4.kicad_pcb), [pad export](../../integration/candidates/I4-E5-M4/integration/board/pads.csv), [board BOM](../../integration/candidates/I4-E5-M4/integration/board/bom.csv) and [r19-b procurement BOM](../../integration/candidates/I4-E5-M4/DFM/assembly/JLC-BOM-r19-b.csv) answer different questions:

| Question | Correct source |
| --- | --- |
| What is electrically connected? | Schematic net and verified PCB pad association |
| Which exact package and part is planned? | Board footprint + current r19-b BOM; confirm MPN and sourcing |
| Where is the component? | PCB layout + [board map](BOARD-MAP.md), not just an illustrative render |
| Is the pin populated, NC, DNP or a mechanical land? | [Component reference](COMPONENT-ATLAS.md), [pin/net lookup](PIN-NET-REFERENCE.md), BOM and CAD |
| Is the hardware function validated? | [Validation](../VALIDATION.md), not the datasheet or a successful CAD export |

Open the KiCad project in an appropriate version (the recorded checks used 10.0.7). In the PCB Editor, select a net or isolate the relevant copper layer. In the Schematic Editor, locate its label and trace connected symbols. A reference such as **U2** identifies a component instance; **U2.7** identifies a pad within that instance. A label such as `AH` is a net name, not a voltage rating or a connector position. Pins on different symbols with the same named net are connected conceptually even if the schematic drawing separates them.

The companion audit reconciles **184 reference instances**: 154 intended fitted parts, 16 wire lands (13 actual tail cores), 13 design features, and one DNP. The 595 unique labeled reference/pin keys agree with the schematic; 612 numbered physical pads, 20 unnumbered paste features and six non-plated holes give 638 physical pad objects. These counts describe CAD objects, not a component order or the different 632 CAM network-attribute count recorded in FAB notes.

Refdes conventions: **U** integrated circuit or module, **R** resistor, **C** capacitor, **D** diode or LED, **Q** transistor, **L** inductor, **T** transformer, **F** fuse/protection, **Y** crystal, **J** connector or wire land, **TP** test point, **H** mechanical hole. DNP means deliberately not populated in the selected assembly. NC means no electrical connection assigned; neither is an invitation to bridge or repurpose the pad.

### Three source-tracing examples

1. **CAN A:** U2 pin 7 (CANH) is `AH` and pin 6 (CANL) is `AL`. The same nets reach wire lands J106/J114; D5 is connected to both nets and board GND for bus protection. U1's controller sends transmit logic through U4 (net `TXA` to U2.1), while U2.4 returns `TWAI0_RX` directly to U1. This demonstrates why a physical transceiver and a controller are different.
2. **USB data:** J1 contains duplicated Type-C orientations for D+/D−, connected to `HUSB_DP/HUSB_DM` on U13's host side. U13's device-side `USB_DP/USB_DM` go to the module. Identical-looking differential pairs do **not** make their respective grounds interchangeable.
3. **Voltage observation:** R100 = 150 kΩ and R101 = 10 kΩ form a divider between `PROT` and board `GND`; the midpoint is `VIN_ADC`, connected to U1's ADC. Ideally its voltage is PROT/16 (e.g. 12.0 V at PROT gives 0.75 V in the mathematical model). The firmware conversion and schematic use this ratio; real readings depend on tolerances, ADC characteristics and transients. It is not a measurement instruction.

**Document erratum:** the historical comment in [vl_session.h](../../integration/candidates/I4-E5-M4/hostlink/core/vl_session.h) mentions TP8/TP9 as wired debug-console points. The frozen r19 [pad export](../../integration/candidates/I4-E5-M4/integration/board/pads.csv) instead identifies TP3 = `UART_RX`, TP4 = `UART_TX`, TP8 = `USB_SJ_DN` and TP9 = `USB_SJ_DP`. The schematic/PCB are authoritative; this guide does not change frozen firmware. Do not treat the old comment as a probing instruction. Debug access and any physical connection belong to the qualified bench process.

## 03 · Power architecture and protection

Two nominal 5 V sources feed a single board supply. The host USB island has its own ground, but the main board always uses its board-side ground. In this design a USB cable may power the electronics across an isolated converter without making it a vehicle-power source.

```mermaid
flowchart TB
  V["Vehicle side · BAT"] --> F["F1 fuse · FUSED"]
  F --> D["D2 series reverse-polarity diode · PROT"]
  F -.-> TVS["D1 transient suppressor → GND"]
  D --> BUCK["U7 LM5164 + L1 · 5 V CAR5"]
  VG["Harness VGND"] --> RET["F2 · board GND"]
  USB["J1 · nominal 5 V VBUS · GND_USB"] --> EF["U11 eFuse · VBUS_P"]
  EF --> IS["U14 UCC33420 · isolated DC/DC"]
  IS -->|Across barrier| IU["USB_ISO · board-side 5 V"]
  BUCK --> MUX["U12 TPS2121 · source priority"]
  IU --> MUX
  MUX --> SYS["SYSIN"]
  SYS --> B3["U8 TPS62160 + L2"]
  B3 --> VDD["VDD33 · 3.3 V logic"]
  VDD --> LOAD["U1, logic and PHY logic domains"]
  BUCK --> CAN["CAR5 supplies CAN transceiver VCC"]
  MUX -.->|PWR_ST| MCU["U1 policy / observation"]
  D -.->|VIN_ADC divider| MCU
  EF -.->|U13 V1OK| MCU
```

| Block | Actual r19 components / nets | Purpose |
| --- | --- | --- |
| Vehicle input protection | F1, D1 SMBJ24CA, D2 ES1D, F2; `BAT/FUSED/PROT/VGND/GND` | Limit fault energy and reverse-current exposure; protect the power conversion path |
| Vehicle step-down | U7 LM5164, L1, input/output capacitors and feedback; `PROT → CAR5` | Produce the vehicle-side 5 V rail |
| USB VBUS protection | U11 TPS25200, R114–R116; `VBUS → VBUS_P` | Protected/current-limited host-side feed |
| Isolated backup conversion | U14 UCC33420; `VBUS_P → USB_ISO` | Transfer backup energy across the barrier without joining the two grounds |
| Selection | U12 TPS2121, threshold/status resistors; `CAR5 / USB_ISO → SYSIN` | Prefer vehicle supply when available, select USB backup under permitted conditions and report source state |
| Logic step-down | U8 TPS62160, L2, feedback/output capacitors; `SYSIN → VDD33` | Power the 3.3 V logic rail |

The two rail LEDs are wired from CAR5 (D10) and VDD33 (D11); the separate LED net drives D12. They indicate local circuit state, not evidence of bus compatibility or validated isolation.

R10/R14 provide standby defaults, R18/R26 default the transmit inhibits high, R49 holds the Ethernet PHY in reset and R133 keeps activation off. Input protection, power-path selection and fail-silent defaults are complementary, not interchangeable.

### Why power policy is in firmware

The U14 data-sheet power rating is up to 1.5 W under specified conditions. At 5 V, **1.5 W ÷ 5 V = 0.30 A**: this illustrates why the isolated backup is not an unlimited 5 V supply. The design calculation accounts for loss, temperature derating, the USB isolator and module radio load. [Power-budget evidence](../../integration/candidates/I4-E5-M4/evidence/power-budget-e5.txt) explicitly includes assumptions.

| State (design policy) | Host path / power consequence |
| --- | --- |
| Vehicle supply only | Wireless path available; the recorded image caps its RF power |
| USB present, network function not configured | SoftAP may be used, with USB-related power limits |
| USB present, Ethernet PHY active | Stricter Wi-Fi power cap applies to preserve backup-supply margin |
| USB network configured by the host | SoftAP off; the wired host link and Wi-Fi are not simultaneous |

The [shared policy source](../../integration/candidates/I4-E5-M4/hostlink/core/vl_policy.c) and [power calculation](../../integration/candidates/I4-E5-M4/hostlink/docs/POWER.md) show how the electrical budget becomes a software restriction. The calculated M1 USB-only worst case is about 533 mA on the host side, already above a 500 mA USB 2.0 assumption. The calculated M3 crank switchover corner is about 604 mA, above the 590 mA minimum current-limit setting reported in the record. These are review items, not evidence that a different USB cable or port makes the board ready. The thermal and transient tests remain open. The 100 V rating of a regulator does not qualify the assembled interface for 24 V, 48 V or arbitrary transient operation.

### Isolation and ground domains

- **GND_USB:** J1 host shell/ground, U11 and the host side of U13/U14.
- **GND:** board supply return and vehicle-facing circuitry, including the board sides of U13/U14; the harness's VGND reaches this domain through F2.
- **CHASSIS:** J104's named land is a separately defined circuit location. R5 is DNP and J104 is not carried by the approved 13-core tail definition. Do not assume it is a second return conductor.
- U13 transfers USB signalling; U14 transfers energy. Neither authorizes adding a copper bridge between the ground domains.

The frozen [isolation audit](../../integration/candidates/I4-E5-M4/evidence/isolation-e5.txt) reports 0.60 mm minimum separation outside package bodies. This is **functional isolation geometry**, not safety isolation qualification. The chip isolation ratings alone do not establish assembly creepage, withstand, regulatory compliance, or user protection. The backside ENIG identity mark exposes board GND copper intentionally; it is not a test point.

## 04 · Vehicle-side physical interfaces

The [loom table](../../integration/candidates/I4-E5-M4/DFM/harness/loom-e5.csv) distinguishes 16 designed wire lands from 13 carried conductors. The mechanical shape and cavity positions in product renders are visual envelopes, not a connector wiring drawing. A harness/profile must be engineered for the relevant application; not all lines are carried into every vehicle connector.

### CAN A and CAN B

The ESP32-S31 has digital controller peripherals. U2/U3 TCAN1044AV transceivers translate those controller logic levels to physical differential CAN signalling. In r19 their VCC is CAR5 while VIO is VDD33; the V variant makes the 3.3 V logic interface possible. Their separate STB inputs support standby behavior. D5/D6 protect their associated bus pairs; the B channel reaches B2/B10 via R22/R23. The two CAN channels are independent hardware paths.

CAN and CAN FD differ at the data link layer; a CAN FD transceiver's specification is not a guarantee of application-level support for every vehicle, baud rate or conformance profile. An attached network also has a termination architecture: changing it blindly can affect the entire bus. The project keeps fixture and vehicle policy separate. [TI TCAN1044A-Q1 family](https://www.ti.com/product/TCAN1044A-Q1) describes the device capabilities.

### K-line

U5 L9637 is an automotive single-wire serial transceiver. Its logic domain uses VDD33; the bus-side supply is `K_VS`. U9 gates the transmit request before `K_SAFE` reaches U5. R20 links K_ISO to the vehicle-facing K7 land and D7 supplies suppression. The D30/D31 supply-clamp network relates K_VS to both PROT and the bus-side K_ISO potential; the [fault record](../../integration/candidates/I4-E5-M4/evidence/faults-e5.txt) documents why maintaining the bus-pin-to-supply relationship matters. L9637's separate LI is tied to ground and LO is NC in this design: it is **not** a separately implemented L-line transmitter. [ST L9637 device information](https://www.st.com/en/automotive-analog-and-power/l9637.html).

### Ethernet

U6 LAN8742A connects the module's Ethernet MAC to the 10/100 Ethernet physical layer using RMII digital data/clock plus MDC/MDIO management. Y1 is a 25 MHz crystal in the board's PHY clock arrangement; REFCLKO supplies its reference clock path. On the cable side, T1 Bourns PT61017PEL provides the magnetics, with coupling capacitors and the four Ethernet tail nets. R40–R43 implement the PHY-side resistor network; the actual schematic establishes its topology. The target transport is 100BASE-TX. U6 remains reset until the supervisor permits the path. DoIP or another higher-level protocol is not the same thing as Ethernet; the project does not claim general protocol or OEM tool compatibility. [Microchip LAN8742A device information](https://www.microchip.com/en-us/product/LAN8742A).

### Sensing, adapter identity and gated auxiliary output

The KEY_IN divider feeds ID_ADC so software can compare an adapter identification value to a defined profile. The protected input is observed separately through VIN_ADC. Q30/Q31 form a gated auxiliary high-side output supervised with ACT_ADC feedback. The project requires an explicit matching authorized profile and session policy; level, load, readback and fault interlocks control it. An auxiliary output is not general-purpose power. Its defaults, faults and applicability remain bench-validation items. This guide deliberately does not provide energization, vehicle wake-up or programming procedures.

## 05 · Host-side communications and fail-silent control

USB-C is a connector form factor. J1 uses the USB 2.0 pair with two Type-C CC resistor paths (R2/R3); no USB-PD controller or SuperSpeed lanes are claimed. U13 ISOUSB211 supports High-Speed USB signalling; the USB network function is CDC-NCM. USB speed class, network throughput and operating-system driver support are separate questions; the project's device enumeration and platform tests remain open.

U1 ESP32-S31-WROOM-3-N16R16V provides the compute module and local Wi-Fi. Its hardware capabilities (including USB, CAN FD and Ethernet MAC) do not imply that every integrated peripheral is exposed or every device feature is used. The module memory selection is 16 MB Flash plus 16 MB PSRAM in the BOM. Refer to the [Espressif module datasheet](https://documentation.espressif.com/esp32-s31-wroom-3_wroom-3u_datasheet_en.pdf) and the [board firmware binding](../../integration/candidates/I4-E5-M4/hostlink/firmware/main/board.h).

The software stack keeps untrusted user requests away from direct GPIO commands:

| Layer | Responsibility |
| --- | --- |
| `hostlink/firmware/main` | GPIO and peripheral drivers, transport, USB network, Wi-Fi AP and HTTP |
| `hostlink/core` | Portable policy, session supervisor, transport framing, service classification |
| `hostlink/ui` | Frozen embedded UI and the modern separate host-preview UI |
| `hostlink/host` | Offline simulation, synthetic diagnostic data and reproducible host tests |

- U4's OR gates force both CAN transmit inputs recessive when INHIBIT is high. U9 cascades gates for the K-line transmit path.
- Standby pins and PHY reset restrict physical activity independently of the visible screen state.
- U10 TPS3430 window watchdog monitors the embedded control loop when applicable and can pull the module EN low. A reset returns to the hardware defaults rather than making an output active.
- Session software observes supply, adapter identity, client health, bus state and acceptance policy. A fault or mismatched state ends an authorized session.
- The portable core contains classified diagnostic service handling and distinct maintenance policy. Read-only inspection is the preferred learning path. The existence of a physical transport, Ethernet bridge or CAN controller is not permission to transmit unrestricted frames, defeat vehicle authorization, clear faults, code or flash ECUs.

The [session supervisor source](../../integration/candidates/I4-E5-M4/hostlink/core/vl_session.h) distinguishes acceptance levels and hardware-safe state. The [vehicle scope document](../../integration/candidates/I4-E5-M4/hostlink/docs/VEHICLES.md) enumerates design support/limits, not proven compatibility. The firmware remains bound to r18 electrically; r19's identity update does not change those nets.

## 06 · Six-layer PCB engineering

<img src="../media/r19-copper-layers-grid.jpg" alt="All six actual KiCad copper layers with distinct colors and their design functions" width="100%">

The compact 72.2 × 60 mm board separates signal routing, power distribution and return-current paths. The proposal in [FAB notes](../../integration/candidates/I4-E5-M4/DFM/FAB-NOTES.md) is not yet a boardhouse-approved stack-up.

| Layer | KiCad | Design role |
| --- | --- | --- |
| L1 | F.Cu | Component-side signals, differential USB and MDI sections |
| L2 | In1.Cu | Board GND plane and isolated GND_USB region |
| L3 | In2.Cu | VDD33 plane and some signal routing |
| L4 | In3.Cu | CAR5/USB_ISO planes and some signals |
| L5 | In4.Cu | Ground reference plane |
| L6 | B.Cu | Bottom-side signals, no mounted components |

A ground plane is a return path for signal current, not simply unused copper. High-frequency return currents seek their closest available reference. Changing the layer, splitting the reference or crossing a gap changes impedance and emissions. Proposed differential impedance targets are **90 Ω USB** and **100 Ω Ethernet**, not measured results; some internal Ethernet routing segments are specifically identified as uncontrolled and remain a review item. Do not alter fills or isolation keep-outs to make the copper pictures look tidier.

The layout is designed for 1.60 mm FR-4, external 35 µm copper, internal 17.5 µm copper, ENIG, black solder mask and white legend. The historical CAD/CAM audit reports 332 filled/capped via requirements (including five pad vias), and 586 stencil openings. Via-in-pad filling is a manufacturing requirement here, not a cosmetic preference. Boardhouse process limits, layer dimensions, impedance verification and assembly checks precede any fabrication approval. The logo, backside ENIG opening, and silkscreen do not define additional signals or test access.

### Procurement identity is a separate review gate

A selected supplier MPN is not automatically equivalent to the original CAD value. The r19-b records contain three material name differences to resolve before assembly, without altering the frozen design:

| Ref. | CAD designation | r19-b selected MPN | Review required |
| --- | --- | --- | --- |
| U7 | LM5164QDDARQ1 | LM5164DDAR | Confirm automotive-grade requirement and exact approved part; the two manufacturer orderable names are not interchangeable by inference |
| Y1 | ABM8-25.000MHZ-10-D1G-T | NX3225SA-25MHz-STD-CSR-6 | Confirm oscillator load capacitance, frequency tolerance, ESR and land pattern |
| L2 | SRN4018-2R2M | SRN4018TA-2R2M | Confirm selected series, current, saturation, thermal rating and mechanical fit |

See the [component reference](COMPONENT-ATLAS.md), [r19-b BOM](../../integration/candidates/I4-E5-M4/DFM/assembly/JLC-BOM-r19-b.csv), and manufacturer references: [TI LM5164](https://www.ti.com/product/LM5164) / [LM5164-Q1](https://www.ti.com/product/LM5164-Q1), [NDK NX3225SA](https://www.ndk.com/en/products/lineup/crystal-unit/NX3225SA-standard.html), [Bourns SRN4018TA](https://www.bourns.com/docs/product-datasheets/srn4018ta.pdf). These are review differences, not approval of component substitutions.

## 07 · Explore the actual software without hardware

The safest way to experience the design is the local synthetic-data preview. The [developer guide](../DEVELOPMENT.md) is the authoritative build entry point.

```bash
git clone https://github.com/yuanweize/Autonomous-VCI.git
cd Autonomous-VCI
H=integration/candidates/I4-E5-M4/hostlink
bash "$H/host/build.sh"
bash "$H/host/run-preview.sh"
```

Use the printed loopback address and fresh simulator PIN. With no board or vehicle connected:

1. Observe host and synthetic interface status. Toggle language and display size.
2. Open the diagnostics workspace, read the synthetic identification/status information and view sample diagnostic results.
3. Read the engineering comparison panel. Compare hardware links, policy and simulator boundaries rather than inferring real-vehicle support.
4. Stop the local process after inspection; no real control unit was addressed.

<img src="../media/simulator/en/desktop-diagnostics.png" alt="Actual English host simulator showing synthetic diagnostic output" width="100%">

The same logic uses both host tests and firmware code, but this modern preview is explicitly host-only; no target USB device or RF link is emulated as measured data. See [host checks](../HOST-CHECKS-2026-12-25.md), [preview provenance](../media/simulator/PREVIEW.md) and [system comparison](../COMPARISON.md).

## 08 · Design review checklist

A repeatable review goes from source identity to safety and verification. It does not go straight from a screenshot to a vehicle.

| Stage | Review output |
| --- | --- |
| Configuration | Confirm manifest, exact board revision, BOM variant and firmware relationship |
| Electrical | Review connected nets, part limits, power paths, pull defaults, protection, isolation and known modeled corner cases |
| Layout / DFM | Review reference planes, impedance targets, clearance, antenna keep-outs, drill/CAM/stencil consistency, actual supplier stack-up |
| Offline software | Reproduce documented host tests and report limitations separately |
| First article (future) | Qualified engineer follows the approved fixture/acceptance plan and records rail, transient, isolation, EMC, USB and hardware-safe-state evidence |
| Vehicle qualification (future) | Only after release gates and lawful authorization, confirm actual application compatibility under a documented safe procedure |

Read the [release gates](../VALIDATION.md), [acceptance evidence table](../../integration/candidates/I4-E5-M4/DFM/acceptance.csv), and [engineering record](../ENGINEERING-RECORD.md). The acceptance records are still untested; a vendor component specification, simulation, DRC/ERC result, local CI-style check or passing browser test cannot promote the artifact to production. Avoid attempting physical tests from this narrative guide.

## Glossary

| Term | Meaning in this project |
| --- | --- |
| VCI / ECU | Vehicle communication interface / electronic control unit |
| PHY / MAC | Physical-layer transceiver / media-access controller; digital and physical responsibilities differ |
| CAN / CAN FD | Controller Area Network protocols; CAN FD extends payload and data-phase capability |
| K-line | Single-wire automotive serial interface |
| RMII / MDI | Digital reduced media-independent MAC–PHY interface / cable-facing medium-dependent interface |
| USB CDC-NCM / SoftAP | USB network device class / local wireless access point |
| TVS / eFuse / DNP / NC | Transient voltage suppressor / electronic protection switch / not populated / no connection |
| MUX / buck / ADC | Selector / step-down power converter / analogue-to-digital converter |
| PCB / DRC / ERC / CAM | Printed circuit board / design-rule check / electrical-rule check / manufacturing artwork |
| Functional isolation | Designed separation of circuits to control ground paths, not a qualified safety barrier |
| HOLD / acceptance | Engineering-release state; physical evidence and approvals must precede further use |

## Source and further reading

The design is bound to the exact public r19 PCB SHA-256 `bfe6cb254f51b77f799079a970da4653c1c5bde7725cd220cd322ca711eafb30` and schematic SHA-256 `0e03d7aadbacbc8c8a547843b9c94f9e2d25737e936d8f4db50bd684f787d439`; both were independently matched against the public sources. The public engineering base used for this guide is [45469d5](https://github.com/yuanweize/Autonomous-VCI/commit/45469d5fa8f5445039bdcd38c7f2792301a46ef3).

Manufacturer references explain the parts, not the qualification of this assembly:

- [Espressif ESP32-S31-WROOM-3/3U module datasheet](https://documentation.espressif.com/esp32-s31-wroom-3_wroom-3u_datasheet_en.pdf)
- [TI TCAN1044A-Q1](https://www.ti.com/product/TCAN1044A-Q1), [SN74LVC2G32](https://www.ti.com/product/SN74LVC2G32), [TPS3430-Q1](https://www.ti.com/product/TPS3430-Q1)
- [ST L9637](https://www.st.com/en/automotive-analog-and-power/l9637.html), [Microchip LAN8742A](https://www.microchip.com/en-us/product/LAN8742A)
- [TI LM5164-Q1](https://www.ti.com/product/LM5164-Q1), [TPS62160](https://www.ti.com/product/TPS62160), [TPS25200](https://www.ti.com/product/TPS25200), [TPS2121](https://www.ti.com/product/TPS2121)
- [TI ISOUSB211](https://www.ti.com/product/ISOUSB211), [UCC33420-Q1](https://www.ti.com/product/UCC33420-Q1)
- [KiCad PCB Editor reference](https://docs.kicad.org/master/en/pcbnew/pcbnew.html)

[Component reference →](COMPONENT-ATLAS.md) · [Pin & net reference →](PIN-NET-REFERENCE.md) · [Board map →](BOARD-MAP.md) · [Project license map](../../LICENSE.md)
