# Where Autonomous-VCI fits

[简体中文](COMPARISON.zh-CN.md) · [Project home](../README.md) · [Try the simulator](DEVELOPMENT.md)

Autonomous-VCI is an **open vehicle-interface engineering platform**, not a finished replacement for an existing scan tool. The current I4-E5 r19 design brings automotive buses, a local network dashboard, electrical supervision and an offline host workflow into one inspectable project. The following references are useful engineering benchmarks, with different strengths.

## Compare the approaches

| Project / product | Intended use | Vehicle-side interface | Host / application | Design visibility and maturity |
| :--- | :--- | :--- | :--- | :--- |
| **Autonomous-VCI r19** | Adapter and diagnostic engineering | Design: 2 × CAN FD, K-line, 100BASE-TX | USB-C CDC-NCM + local Wi-Fi SoftAP design; bilingual browser simulator | Editable KiCad, firmware and C core; host tests verified; engineering sample, physical acceptance pending |
| [CANable 2.0][canable] | Compact open CAN adapter | CAN / CAN FD | USB; serial or supported SocketCAN firmware; desktop CAN tools | Open-source adapter; documented hardware product |
| [Macchina M2][macchina] | Extensible open automotive interface | Dual CAN, single-wire CAN, LIN/K-line, standard OBD2 electrical interfaces including J1850 | USB device/host, SD card, XBee expansion | Open automotive hardware; documented development platform |
| [Waveshare USB-CAN-FD-B][waveshare] | Industrial CAN/CAN FD analysis | Two independent CAN/CAN FD channels | High-speed USB 2.0; Windows and supported Linux platforms; drivers/examples | Commercial hardware and published integration resources |
| [OBDLink MX+][obdlink] | Everyday OBD-II and enhanced diagnostic workflow | Legislated OBD-II protocols; additional Ford MS-CAN and GM SW-CAN | Bluetooth; iOS, Android and Windows apps | Commercial adapter with advertised vehicle/add-on coverage |

This matrix summarizes the manufacturers' own published feature descriptions, checked 2026-12-25. It does not imply a same-condition benchmark, third-party endorsement, measured performance, universal vehicle compatibility or licensing of their designs. An interface or protocol not listed is not a claim that a competitor lacks it.

## Distinctive engineering focus

- **Multi-bus architecture:** dual CAN FD, K-line and automotive Ethernet appear in the same board design. A 13-core fixed-tail adapter concept separates the board from individual vehicle connector variants.
- **Local-first host workflow:** a shared local API and bilingual browser UI allow controlled diagnostic experiments without a cloud account. The host simulator operates on synthetic values, independent of the physical buses.
- **Electrical supervision:** power-source policy, functional USB isolation, hardware inhibit and watchdog are designed into the circuit; the first-article validation record distinguishes design intent from physical evidence.
- **Reproducible review:** schematic, PCB, firmware, CAM, BOM, engineering records and host tests can be inspected together.

| If your task is… | A practical reference |
| --- | --- |
| Learn or analyze raw CAN/CAN FD over USB | CANable 2.0; Waveshare for a documented twin-channel industrial adapter |
| Build experiments around varied legacy automotive interfaces or expansion boards | Macchina M2 |
| Use an existing supported OBD-II/enhanced diagnostic app on a compatible car | OBDLink MX+ |
| Review and extend an integrated multi-bus VCI architecture before hardware validation | Autonomous-VCI r19 and its offline host simulator |

The open layout and host implementation support engineering review; they do not establish vehicle support, OEM software interoperability, J2534 certification or safe ECU programming. See [validation](VALIDATION.md) for what has actually been checked.

[canable]: https://canable.io/
[macchina]: https://docs.macchina.cc/product-documentation/m2-docs
[waveshare]: https://www.waveshare.com/wiki/USB-CAN-FD
[obdlink]: https://www.obdlink.com/products/obdlink-mxp/
