# r19 pin and net reference

[M4-U p6 · HOLD](../../integration/candidates/I4-E5-M4/M4U/) · [TAIL13-r1](../../integration/candidates/I4-E5-M4/M4U/HARNESS.md) · [r19-b A-b](../../integration/candidates/I4-E5-M4/M4U/review/A-b.csv) · Board and pin map frozen. Unpowered dry fit only.

[简体中文](PIN-NET-REFERENCE.zh-CN.md) · [Board location map](BOARD-MAP.md) · [Component atlas](COMPONENT-ATLAS.md)

**Design binding:** I4-E5 r19, electrical baseline r18, hostlink 0.4.0. This is a reference for the published engineering design, not proof of electrical continuity or physical-car operation. The frozen [PCB](../../integration/candidates/I4-E5-M4/integration/board/i4.kicad_pcb), [schematic](../../integration/candidates/I4-E5-M4/integration/board/i4.kicad_sch) and [binding](../../integration/candidates/I4-E5-M4/release/BINDING.json) take precedence over prose, rendered connectors and historical notes.

## Find any pin in one minute

| If you know… | Start here | What you get |
| --- | --- | --- |
| Designator and pad number (`U13.8`) | [All pad objects (CSV)](data/pad-map.csv) | Net, schematic symbol name/type, native X/Y, grid, dimensions, drill, layer masks and intended locator class |
| Network (`/HUSB_DP`) | [Net index (CSV)](data/net-index.csv) | Every unique `reference.pad` on the same electrical net; physical pad-object count |
| A part or location (`TP8`, grid E3) | [Footprint locations (CSV)](data/footprint-locations.csv), [board map](BOARD-MAP.md) | Component origin, orientation, front/back, printed-reference presence |
| Printed marking (`B61`, `SYS`) | [Silkscreen text (CSV)](data/silkscreen-text.csv), [board marking guide](BOARD-MAP.md#reading-the-markings) | Exact text position and meaning, including markings that are actually graphics |

Example: find `U13.8`. Its schematic name is `UD+_8`, PCB net `/HUSB_DP`, physical pad centre `(117.925, 69.45)` mm. Look up `/HUSB_DP` in the net index to find the connected J1 contacts. Trace this relationship in the schematic and the real board image. This is a document-navigation exercise; it does not prescribe a probe, signal injection or electrical connection.

### Inventory and proof

| Quantity | Observed CAD result |
| --- | ---: |
| Footprint records, including mechanical/DNP/test/land footprints | 184 |
| All pad objects | 638 |
| Numbered physical pad objects | 612 |
| Unique `(reference, pad number)` pairs in both schematic and PCB | 595 |
| Additional repeated numbered pad instances (thermal, duplicated shell/contact lands) | 17 |
| Unnumbered paste-only objects / non-plated holes | 20 / 6 |
| Physical numbered pads on ordinary named nets / explicit NC nets | 565 / 47 |
| Distinct nonempty net names, including explicit NC names | 163 (116 other names + 47 NC names) |
| Schematic pin keys missing / extra / mismatched in PCB | 0 / 0 / 0 |
| Numbered-pad net and location multiset mismatches vs original `pads.csv` | 0 / 612 |

The DFM report's **632** pad objects exclude six NPTH mechanical holes: 612 numbered objects + 20 paste-only objects. Do not equate that count with 595 schematic pin keys. For example, U1.95 has nine physical instances on one net, J1.SH has four shield lands, and U10.11 has five instances. `pad_instance` disambiguates them in the CSV; it is an extraction index, not a component pin number.

`explicit_nc` means the schematic/PCB contains KiCad's `unconnected-(...)` net for that pin; a physical land may exist but must not be interpreted as a spare usable signal. `no_electrical_net` is used for unnamed paste-only or mechanical objects. `symbol_pin_name` and `symbol_pin_type` are exactly the schematic export's identifiers, not a guarantee of semiconductor direction or voltage tolerance. Numeric suffixes e.g. `IO2_6` are local symbol naming; `6` is the module pad, `IO2` the named GPIO. Layer sets list only the six implemented copper layers where applicable, plus mask and paste membership; they are not a measured copper cross-section. An ordinary component land is not a designated test point merely because the CAD exposes solder mask.

## Vehicle-side fixed-tail land bank

The **board-side** numbering matches the legend and [frozen loom design](../../integration/candidates/I4-E5-M4/DFM/harness/loom-e5.csv). It is **not a universal vehicle DLC pinout**. Each J10x/J11x reference has schematic pad `1`; the numeric cavity labels identify the board's defined host-side mapping. The intended keyed design has 13 populated tail cores with three empty cavities, not a direct generic 16-wire cable. A physical connector, vehicle harness, polarity and profile require the separate acceptance procedure; do not infer them from an illustrative connector render.

| Cavity | PCB pad | Printed map | PCB net | Fixed-tail core | Function in this design |
| ---: | --- | --- | --- | --- | --- | --- |
| 1 | J101.1 | KEY | `/KEY_IN` | Yes | Keyed adapter identity sense |
| 2 | J102.1 | CAN-B | `/B2` | Yes | Channel B physical bus connection |
| 3 | J103.1 | ETH RX | `/D3` | Yes | Vehicle Ethernet receive pair member |
| 4 | J104.1 | CHASSIS | `/CHASSIS` | **No** | Chassis-related land, no fixed-tail core |
| 5 | J105.1 | SIG GND | `/VGND` | Yes | Vehicle signal reference |
| 6 | J106.1 | CAN-A | `/AH` | Yes | Channel A bus high member |
| 7 | J107.1 | K | `/K7` | Yes | K-line connection |
| 8 | J108.1 | ACT | `/ACT8` | Yes | Gated profile-specific activation path; not a general supply or GPIO |
| 9 | J109.1 | NC | `unconnected-(J109-Pad1)` | **No** | Deliberately unconnected |
| 10 | J110.1 | CAN-B | `/B10` | Yes | Other member of channel B pair |
| 11 | J111.1 | ETH RX | `/D11` | Yes | Other receive pair member |
| 12 | J112.1 | ETH TX | `/D12` | Yes | Vehicle Ethernet transmit pair member |
| 13 | J113.1 | ETH TX | `/D13` | Yes | Other transmit pair member |
| 14 | J114.1 | CAN-A | `/AL` | Yes | Channel A bus low member |
| 15 | J115.1 | NC | `unconnected-(J115-Pad1)` | **No** | Deliberately unconnected |
| 16 | J116.1 | BAT | `/BAT` | Yes | Vehicle-side battery input design |

Land-centre X coordinates run from 82.5 to 117.5 mm in steps of 5 mm. In the front CAD view, cavities 1–8 are at Y=117.95 mm and 9–16 at Y=114.5 mm; flipping the board horizontally reverses their apparent order. Do not confuse a rear wiring view and a mating-face view. Exact coordinate values are indexed in the CSV. This bank, including NC and chassis lands, remains a design reference rather than a live wiring guide.

## Host-side USB-C J1

J1 is the GCT USB4105-GF-A-120 design footprint, a 16-contact USB 2.0 Type-C receptacle. The board contains 16 contact pad objects, 4 shell land objects named `SH`, and 2 unnumbered NPTH location holes. The local pin map uses GND_USB on the connector island. No SuperSpeed pairs are routed; Type-C shell shape alone does not establish USB3, USB-PD or enumeration support.

| J1 pad(s) | PCB net | Role |
| --- | --- | --- |
| A1, A12, B1, B12; SH ×4 | `/GND_USB` | Host-side ground and connector shell lands |
| A4, A9, B4, B9 | `/VBUS` | Host-side bus power |
| A5 | `/CCA` | CC1-side net |
| B5 | `/CCB` | CC2-side net |
| A6, B6 | `/HUSB_DP` | Host-side differential data positive member |
| A7, B7 | `/HUSB_DM` | Host-side differential data negative member |
| A8, B8 | `unconnected-(J1-PadA8/B8)` respectively | Explicit NC (two distinct net names) |
| Two unnamed NPTH objects | no net | Mechanical location holes, not contacts |

The isolation device is U13 ISOUSB211, not a direct short between host and board transceivers. `J1.A6/B6 → /HUSB_DP → U13.8 (UD+)`; `J1.A7/B7 → /HUSB_DM → U13.7 (UD−)`. Board-side `/USB_DP` is `U13.21 (DD+) → U1.40`; board-side `/USB_DM` is `U13.22 (DD−) → U1.41`. `GND_USB` and `GND` are separate named electrical domains. The design is **functional isolation**, not certified protective isolation. Do not bridge them with an instrument or change the defined isolation architecture. Source: local schematic/netlist, [ISOUSB211 datasheet, pin configuration](https://www.ti.com/lit/ds/symlink/isousb211.pdf), [USB4105 family](https://gct.co/connector/usb4105).

## Designated internal test points

Exactly nine TP footprints exist, all front-side. “Marked” is the actually printed board-level stroke text; TX and GND were intended by the generator but are not actual text in the frozen file. Component pins, tail lands, ENIG mark and unnumbered paste/NPTH objects are not additional TPs. Test pads are internal service/bench identification points; the map does not authorize energizing them, injecting signals, defeating interlocks, or connecting an unqualified debugger. Any inspection or measurement belongs to a verified disconnected controlled bench and the engineering acceptance instructions.

| Point | PCB net | Centre (X,Y mm) | Actual marking | Circuit identification |
| --- | --- | --- | --- | --- |
| TP1.1 | `/BOOT61` | 114, 52 | B61 | U1 strap signal (module pad 71) |
| TP2.1 | `/BOOT60` | 114, 53.6 | B60 | U1 strap signal (module pad 70) |
| TP3.1 | `/UART_RX` | 114, 55.2 | RX | U1 serial RX net (module pad 69) |
| TP4.1 | `/UART_TX` | 114, 56.8 | none | U1 serial TX net (module pad 68) |
| TP5.1 | `/GND` | 114, 58.4 | none | Board-side ground reference |
| TP6.1 | `/EN` | 83, 54 | EN nearby | Module enable net (module pad 5) |
| TP7.1 | `/VDD33` | 83, 55.6 | 3V3 nearby | Board 3.3 V rail, not an external supply input |
| TP8.1 | `/USB_SJ_DN` | 109, 73.65 | JTAG pair | USB Serial/JTAG negative member (U1.42) |
| TP9.1 | `/USB_SJ_DP` | 110.6, 73.65 | JTAG / + | USB Serial/JTAG positive member (U1.43) |

**Historical note:** the inherited [`vl_session.h`](../../integration/candidates/I4-E5-M4/hostlink/core/vl_session.h) comment associates a wired debug console with TP8/TP9. It must not be used as pinout evidence: UART RX/TX are TP3/TP4, whereas TP8/TP9 are the USB Serial/JTAG pair. The old [pins-check evidence](../../integration/candidates/I4-E5-M4/hostlink/evidence/pins-check.txt) also contains E4-only VBUS/ADC and direct-J1 observations. The r19 exported schematic and board agree with the table above. This correction documents the current CAD; it does not modify frozen firmware or historical evidence.

## U1 module: navigating signal groups

U1 is the 99-pin ESP32-S31-WROOM-3 design module, represented by 107 physical pads in this footprint because pad 95 is repeated nine times. Use the actual `symbol_pin_name` and `net` columns for every module pad and compare with the current manufacturer data sheet; the module package numbers are not the bare-chip QFN pin numbers or GPIO numbers. Below are the connected signal groups, exact board mapping, not new pin assignments.

| Group | U1 module pad → schematic net |
| --- | --- |
| Supply and enable | 3/4 `/VDD33`, 5 `/EN`; ground pads and explicit NC listed individually in CSV |
| CAN controllers and standby | 6 `/TWAI0_TX`, 7 `/TWAI0_RX`, 10 `/TWAI1_TX`, 11 `/TWAI1_RX`, 12 `/STB_A`, 13 `/STB_B` |
| RMII Ethernet data and management | 14 `/txd0`, 15 `/txd1`, 16 `/MDC`, 17 `/MDIO`, 18 `/tx_en`, 19 `/clki`, 20 `/PHY_RESET_N`, 21 `/crs_dv`, 24 `/rxd1`, 25 `/rxd0` |
| Separate USB interfaces | 40 `/USB_DP`, 41 `/USB_DM`; 42 `/USB_SJ_DN`, 43 `/USB_SJ_DP` |
| K-line | 49 `/K_TX`, 50 `/K_RX` |
| Supervisory signals | 9 `/WD_KICK`, 22 `/PWR_ST`, 51 `/ACT_EN`, 52 `/ID_ADC`, 53 `/VIN_ADC`, 54 `/LED`, 55 `/ACT_ADC`, 56 `/INHIBIT`, 57 `/V1OK`, 59 `/K_BLOCK` |
| Internal serial and strap nets | 68 `/UART_TX`, 69 `/UART_RX`, 70 `/BOOT60`, 71 `/BOOT61` |

For silicon-level capabilities see the [ESP32-S31-WROOM-3 module datasheet](https://documentation.espressif.com/esp32-s31-wroom-3_wroom-3u_datasheet_en.pdf), [ESP32-S31 schematic guidelines](https://docs.espressif.com/projects/esp-hardware-design-guidelines/en/latest/esp32s31/schematic-checklist.html) and [LAN8742A family](https://www.microchip.com/en-us/product/LAN8742A). The frozen [hostlink board header](../../integration/candidates/I4-E5-M4/hostlink/firmware/main/board.h) documents logical GPIO assignments; its r18 revision name refers to the electrical baseline, not a conflicting physical board revision. Do not mistake a schematic symbol's generic `bidirectional` type or an isolated NC for a verified external capability.

## Reproduction and review

The [exporter](../../tools/export_reference_pinmap.py) runs on KiCad 10 with its `pcbnew` Python binding and `kicad-cli`, exports a temporary XML netlist, compares every numbered key and its net, and checks all 612 numbered objects against original `pads.csv` using the documented origin transform. It writes deterministic CSVs, a vector locator and [audit JSON](data/pinmap-audit.json). It does not save either CAD file. Tested with KiCad 10.0.8; use the same release for byte-for-byte regeneration.

```bash
# Run from the repository root using the Python interpreter providing pcbnew.
/usr/bin/python3 tools/export_reference_pinmap.py --check
```

Hash binding: PCB SHA-256 `bfe6cb254f51b77f799079a970da4653c1c5bde7725cd220cd322ca711eafb30`; schematic SHA-256 `0e03d7aadbacbc8c8a547843b9c94f9e2d25737e936d8f4db50bd684f787d439`. Read [DFM requirements](../../integration/candidates/I4-E5-M4/DFM/FAB-NOTES.md) and [validation status](../VALIDATION.md) before interpreting the CAD as a build-ready electrical device. No bench or physical vehicle result is asserted here.
