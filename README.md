<h1 align="center">Autonomous-VCI</h1>
<p align="center"><b>A modular vehicle-communication interface for source-available diagnostic engineering.</b></p>
<p align="center"><a href="README.zh-CN.md">简体中文</a> · <a href="docs/ARCHITECTURE.md">Architecture</a> · <a href="docs/VALIDATION.md">Validation</a> · <a href="docs/DEVELOPMENT.md">Develop</a></p>

Autonomous-VCI brings the electronics, embedded transport layer and a responsive, local host dashboard into one inspectable engineering project. It is designed to help developers and diagnostic engineers study multi-bus communication, instrument a fixture, build adapters and reproduce decisions without hiding the electrical design behind a proprietary dongle.

**Engineering sample design** — I4-E5 r19, electrical baseline r18, hostlink 0.4.0, packaging revision p4. Design and simulation evidence are available; physical validation and release gates are documented in [Validation](docs/VALIDATION.md).

![Six-layer PCB artwork, generated from actual r19 copper geometry; vertical spacing exaggerated](docs/media/stackup-purple-red.png)

## What it is designed for

| Interface / function | Design |
|---|---|
| Embedded compute | ESP32-S31 module; 16 MB flash + 16 MB PSRAM in candidate BOM |
| Vehicle communication | Two CAN FD channels, K-line, 100BASE-TX automotive diagnostic transport design |
| Host access | Local USB-C CDC-NCM or 2.4 GHz SoftAP, no internet gateway/NAT |
| Power | Vehicle-priority supply with USB backup; functional USB isolation island |
| Hardware | 72.2 × 60 mm, six copper layers, ENIG; 13-core fixed-tail envelope |
| Software | Shared C protocol core, local web UI, driver integration, synthetic diagnostic simulator, acceptance state and session supervision |
| Use cases | Offline protocol development, dashboard experimentation, adapter design review and fixture-based verification |

These are implemented design targets, not claims of verified BMW/Tesla compatibility, certified safety isolation, production availability or real-vehicle operation. No security bypass, key extraction, ECU tuning or service-entitlement bypass is part of this project.

## Dashboard

The actual host-side simulator renders the same UI and shared protocol core using generated diagnostic data. No vehicle appears in these captures.

![Local USB dashboard in host simulation](docs/media/simulator/usb-1-online.png)
![Responsive phone-width simulator](docs/media/simulator/both-wifi-phone-viewport.png)
![Synthetic vehicle-diagnostics panel](docs/media/simulator/vehicle-diag.png)

## Repository tour

- [Editable KiCad project](integration/candidates/I4-E5-M4/integration/board/i4.kicad_pro), [design review CAM](integration/candidates/I4-E5-M4/DFM/CAM/) and [BOM](integration/candidates/I4-E5-M4/DFM/assembly/JLC-BOM-r19-b.csv).
- [Firmware and host simulator](integration/candidates/I4-E5-M4/hostlink/), with source and original validation artifacts.
- [Design methodology and decisions](docs/ENGINEERING-RECORD.md), [development guide](docs/DEVELOPMENT.md), [agent workflow](AGENTS.md) and [engineering skills](skills/).
- [Architecture and component roles](docs/ARCHITECTURE.md), [validation evidence and limitations](docs/VALIDATION.md), [security](SECURITY.md), [contributing](CONTRIBUTING.md), [third-party notices](NOTICE.md).

## Start with simulation

On a development machine with Clang, Python 3 and Bash, run:

```bash
bash integration/candidates/I4-E5-M4/hostlink/host/build.sh
python3 tools/verify_snapshot.py --board-only
```

This runs host-only tests; it does not flash, connect hardware or send traffic to a vehicle. See the [development guide](docs/DEVELOPMENT.md) for dashboard and optional toolchain requirements.

## License

Source-available for personal and noncommercial development. See [license terms and commercial licensing](LICENSE.md) and [third-party notices](NOTICE.md).
