<h1 align="center">Autonomous-VCI</h1>
<p align="center"><strong>One interface. Multiple vehicle buses. A local-first diagnostic engineering workspace.</strong></p>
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
  <a href="README.zh-CN.md">简体中文</a> ·
  <a href="#hardware">Hardware</a> ·
  <a href="#software--workflow">Software</a> ·
  <a href="#try-it-locally">Try the simulator</a> ·
  <a href="#comparison--engineering-focus">Comparison</a> ·
  <a href="docs/reference/README.md">Hardware reference</a> ·
  <a href="#engineering-resources">Developer resources</a> ·
  <a href="LICENSE.md">Licensing</a>
</p>

<p align="center"><img src="docs/media/r19-exploded.jpg" alt="Exploded r19 electronics, M4 housing, 13-core tail and interface envelope" width="100%"></p>
<p align="center"><sub>I4-E5 r19 · M4 exploded assembly, real populated PCB, silkscreen and 13-core tail. The detailed connector bodies are independently rendered visual envelopes; exploded spacing is illustrative. <a href="docs/media/README.md">Media provenance</a>.</sub></p>

Autonomous-VCI is a source-available automotive diagnostics and vehicle communication interface (VCI) engineering project. Its compact six-layer ESP32-S31 design combines CAN FD, K-line and automotive Ethernet with USB-C and local Wi-Fi host connectivity, plus a responsive browser dashboard. It gives developers an inspectable starting point for diagnostic tooling, embedded protocol work, adapter engineering and controlled bench validation.

The current engineering sample design is **I4-E5 r19 / hostlink 0.4.0**, with editable KiCad sources and a functioning offline host simulator. Design and simulation evidence, and the remaining physical-validation gates, are documented in the [validation record](docs/VALIDATION.md).

## What it brings together

| Multi-bus hardware | Local host experience | Developer workflow |
| :--- | :--- | :--- |
| Dual CAN FD, K-line and automotive Ethernet on one board | USB-C network interface or local Wi-Fi access to the same web dashboard | Shared C protocol core, synthetic diagnostic data and repeatable host-side tests |
| Dedicated electrical supervision and functional USB isolation | Device and link status, diagnostics workspace and responsive layouts | Editable PCB, schematic, BOM, DFM evidence, firmware and agent workflows |

## Hardware

<img src="docs/media/r19-connected.jpg" alt="M4 enclosure with vehicle-side cable and wired USB-C host link" width="100%">

<sub>The closed M4 housing with vehicle-side adapter and USB-C cable in their modeled positions. External cable routing is illustrative.</sub>

### Platform specifications

| Specification | Engineering design |
| --- | --- |
| MCU module | Espressif ESP32-S31-WROOM-3-N16R16V · 16 MB Flash + 16 MB PSRAM |
| CAN | 2 × CAN FD via dedicated transceivers |
| K-line | Dedicated automotive K-line transceiver |
| Ethernet | 100BASE-TX diagnostic transport design |
| Host network | USB-C CDC-NCM or 2.4 GHz local Wi-Fi SoftAP, controlled by the power policy |
| Power topology | Vehicle-priority supply, USB backup, functional USB isolation |
| PCB | 72.2 × 60 mm · six copper layers · black solder mask · ENIG |
| Vehicle-side harness | 13-core fixed-tail design with independent interface envelopes |
| Software baseline | hostlink 0.4.0 · shared portable C core and embedded local web UI |

### Board identity and populated design

<p align="center"><img src="docs/media/r19-hero-front.jpg" alt="Original r19 populated board render, real component positions, authentic module and PCB silkscreen" width="100%"></p>
<p align="center"><img src="docs/media/r19-hero-back.jpg" alt="Original r19 rear board with designed logo, ENIG mark, land labels and engineer attribution" width="100%"></p>

<p align="center">
  <img src="docs/media/r19-board-top.jpg" alt="Top orthographic KiCad board view" width="46%">
  <img src="docs/media/r19-board-bottom.jpg" alt="Bottom orthographic KiCad board view" width="46%">
</p>
<p align="center"><sub>Original M2 product imagery and KiCad orthographic views of the frozen r19 layout: black LPI, white legend and ENIG. CAD renders, not photographs.</sub></p>

### Components and design roles

| Device | Role |
| --- | --- |
| ESP32-S31 | Embedded compute, local networking and host protocol controller |
| TCAN1044A × 2 | Physical CAN FD interfaces |
| L9637 | K-line physical interface |
| LAN8742A + magnetics | Ethernet PHY and coupling design |
| ISOUSB211 | Functional USB High-Speed isolation |
| UCC33420 | Isolated 5 V supply for the USB island |
| TPS2121 | Vehicle-priority / USB-backup power selection |
| Hardware inhibit + watchdog | Fail-silent supervision and gated interface access |

<p align="center">
  <img src="docs/media/r19-detail-s31.jpg" width="49%" alt="ESP32-S31 module and r19 PCB identity">
  <img src="docs/media/r19-detail-usb.jpg" width="49%" alt="USB-C isolation island and components">
</p>
<p align="center"><img src="docs/media/r19-detail-tail.jpg" width="100%" alt="13-core fixed-tail geometry, conductors and labeled solder lands"></p>
<p align="center"><sub>Controller module, functional isolation island and fixed-tail entry from the same engineering CAD.</sub></p>

<p align="center"><img src="docs/media/r19-connector-detail.jpg" width="100%" alt="Detailed independently modelled vehicle-interface connector shroud, two contact rows and retaining features"></p>
<p align="center"><sub>Vehicle-side mating interface and recessed contacts. The shell, contact faces and retention details are illustrative, independently created geometry, not an Aptiv model or pin-map reference.</sub></p>

### Six-layer routing

<p align="center"><img src="docs/media/r19-copper-layers-grid.jpg" width="100%" alt="Actual r19 KiCad copper artwork: L1 signal USB MDI, L2 ground, L3 3.3V and signal, L4 power and signal, L5 ground, L6 bottom signals"></p>
<p align="center"><sub>Six individually readable layers from the frozen r19 KiCad layout, in the original high-contrast color presentation. <a href="docs/media/r19-copper-layers-grid.jpg">Full-resolution artwork</a> · <a href="docs/media/stackup-purple-red.png">Exploded copper-layer view</a>.</sub></p>

## Software & workflow

```mermaid
flowchart LR
    V["CAN FD · K-line · Ethernet<br/>Vehicle-side design"] <--> D["Transport drivers"]
    D <--> C["Shared protocol core<br/>Session & service policies"]
    C <--> H["Local API / Web UI"]
    H <--> U["USB-C CDC-NCM"]
    H <--> W["Local Wi-Fi SoftAP"]
    S["Synthetic data & host simulator"] -.-> C
```

The embedded and simulated implementations share their protocol core. The local browser dashboard is designed around the connection state, live session policy, interface access and diagnostic information. It is not a cloud-dependent interface.

<p align="center"><img src="docs/media/simulator/en/desktop-overview.png" alt="English host simulator overview with synthetic telemetry and connection states" width="100%"></p>
<p align="center"><img src="docs/media/simulator/en/desktop-diagnostics.png" alt="English host simulator diagnostic workspace and actual synthetic responses" width="100%"></p>
<p align="center"><sub>Actual local Chromium captures of the host-only preview. USB and vehicle states are emulated; no device or vehicle was connected. <a href="docs/media/simulator/en/mobile-overview.png">Wi-Fi phone-size capture (full page)</a>.</sub></p>

The host-only preview supports English and Simplified Chinese, defaults to the browser’s supported language, and remembers an explicit language choice. The original frozen firmware web UI remains unchanged.

| Workflow | Example use |
| --- | --- |
| Explore | Inspect the local dashboard, transport state and diagnostic-data presentations |
| Develop | Implement and test protocol changes against the shared C core and synthetic dataset |
| Design review | Trace a component or interface from schematic → PCB → CAM → BOM |
| Prepare bench verification | Review first-article procedures and acceptance gates before any real hardware work |

## Comparison & engineering focus

The r19 design approaches vehicle communication as an integrated hardware, local networking and reusable host-software problem. These are complementary references, not a head-to-head performance benchmark.

| Reference | Its strength | Autonomous-VCI's focus |
| --- | --- | --- |
| [CANable 2.0](https://canable.io/) | Open USB-to-CAN/CAN FD adapter | Multi-bus VCI architecture and local UI |
| [Macchina M2](https://docs.macchina.cc/product-documentation/m2-docs) | Open automotive interface and hardware expansion | CAN FD + automotive Ethernet + local network design |
| [Waveshare USB-CAN-FD-B](https://www.waveshare.com/wiki/USB-CAN-FD) | Commercial dual-channel CAN/CAN FD analyzer | Editable board, embedded policy and host development workflow |
| [OBDLink MX+](https://www.obdlink.com/products/obdlink-mxp/) | Commercial Bluetooth OBD-II and enhanced diagnostics | Inspectable interface implementation and synthetic development environment |

See the [full feature matrix and official sources](docs/COMPARISON.md) for precise differences and maturity. Expand the **Engineering features & comparisons** section in the local simulator to see the same overview ([actual demo capture](docs/media/simulator/en/desktop-comparison.png)).

## Try it locally

The offline host simulator requires Bash, Python 3 and Clang. It runs locally on your development computer without a board.

```bash
git clone https://github.com/yuanweize/Autonomous-VCI.git
cd Autonomous-VCI

H=integration/candidates/I4-E5-M4/hostlink
bash "$H/host/build.sh"

bash "$H/host/run-preview.sh"
```

Open [http://127.0.0.1:18071](http://127.0.0.1:18071) or [http://127.0.0.1:18041](http://127.0.0.1:18041) while the simulator is running. Use the fresh local demo PIN printed by the process. Both endpoints are loopback-only simulation; no physical device or vehicle is required. Stop with Ctrl+C. The launcher uses a temporary state file.

Verify the frozen CAD binding and the published snapshot:

```bash
python3 tools/verify_snapshot.py --board-only
python3 tools/verify_snapshot.py
```

The verified local host suites passed (61 core, 63 policy and 50,862 vehicle-link checks in the latest GCC run). See [local host checks](docs/HOST-CHECKS-2026-12-25.md), [43 bilingual preview browser checks and capture provenance](docs/media/simulator/PREVIEW.md), and [development instructions](docs/DEVELOPMENT.md). The separate GitHub Actions badge reports its live workflow status; local test evidence is not a hosted CI pass.

## Hardware engineering reference

Understand the electrical design, identify every component, and trace any connection using the actual frozen r19 CAD. A complete bilingual engineering reference is provided, with **184 reference designators, 595 unique logical pin keys and 638 physical pad objects**, separately indexed rather than inferred from a render.

| Reference | Contents |
| --- | --- |
| [Design guide](docs/reference/DESIGN-GUIDE.md) | Power and communication architecture, annotated block diagrams, control decisions and safe simulator exploration |
| [Component atlas](docs/reference/COMPONENT-ATLAS.md) | Every component and feature: role, value, package, MPN, assembly state, location and nets |
| [Pin & net reference](docs/reference/PIN-NET-REFERENCE.md) | Exhaustive logical/physical pin indexes, exact PCB networks, connector and test-point tables |
| [Board map](docs/reference/BOARD-MAP.md) | Scalable CAD-derived position atlas, real silk/identity markings and orientation |

[Open the hardware reference index](docs/reference/README.md) · [Data and reproduction tools](docs/reference/README.md#downloadable-engineering-data) · [简体中文](docs/reference/README.zh-CN.md)

## Engineering resources

| Resource | Start here |
| --- | --- |
| Architecture | [System architecture](docs/ARCHITECTURE.md) · [Complete hardware reference](docs/reference/README.md) |
| Hardware source | [KiCad project](integration/candidates/I4-E5-M4/integration/board/i4.kicad_pro) · [Editable PCB](integration/candidates/I4-E5-M4/integration/board/i4.kicad_pcb) · [Schematic](integration/candidates/I4-E5-M4/integration/board/i4.kicad_sch) · [Public populated STEP](integration/candidates/I4-E5-M4/fit/E5-r19-populated.step) |
| Fabrication review | [CAM outputs](integration/candidates/I4-E5-M4/DFM/CAM/) · [BOM](integration/candidates/I4-E5-M4/DFM/assembly/JLC-BOM-r19-b.csv) · [FAB notes](integration/candidates/I4-E5-M4/DFM/FAB-NOTES.md) |
| Embedded & host | [Firmware](integration/candidates/I4-E5-M4/hostlink/firmware/) · [Portable core](integration/candidates/I4-E5-M4/hostlink/core/) · [Host tests](integration/candidates/I4-E5-M4/hostlink/host/) · [Local UI](integration/candidates/I4-E5-M4/hostlink/ui/) |
| Engineering records | [Revision log and method](docs/ENGINEERING-RECORD.md) · [Validation and remaining gates](docs/VALIDATION.md) · [Media provenance](docs/media/README.md) |
| Agent development | [Agent instructions](AGENTS.md) · [Engineering skills](skills/) · [Contributing](CONTRIBUTING.md) |

## Contributing and licensing

Research, design review, protocol experiments and documentation contributions are welcome. Read [Contributing](CONTRIBUTING.md) and the [security policy](SECURITY.md) before submitting changes.

New original material is available for noncommercial development under [TAPR NCL 1.0](LICENSES/TAPR-NCL-1.0.pdf) (hardware), [PolyForm Noncommercial](LICENSES/PolyForm-Noncommercial-1.0.0.txt) (software) and [CC BY-NC 4.0](LICENSES/CC-BY-NC-4.0.txt) (documentation/media). Commercial permissions beyond the applicable terms are available by separate agreement. **Earlier open-license grants remain valid**, and third-party licenses are preserved. See [license map](LICENSE.md) and [notices](NOTICE.md). Independent project by [Weize Yuan](https://github.com/yuanweize).

## Acknowledgments

Thanks to the [KiCad contributors](https://www.kicad.org/), [Espressif ESP-IDF](https://github.com/espressif/esp-idf), [Espressif TinyUSB](https://github.com/espressif/esp-usb) and [Adobe Source Sans 3](https://github.com/adobe-fonts/source-sans) communities for the tools, libraries and typeface used in this project. The browser test tooling is [Playwright](https://playwright.dev/). See [third-party notices and credits](NOTICE.md) for source and license details.
