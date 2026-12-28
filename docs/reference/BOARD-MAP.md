# r19 board identification and location atlas

[M4-U p6 · HOLD](../../integration/candidates/I4-E5-M4/M4U/) · [TAIL13-r1](../../integration/candidates/I4-E5-M4/M4U/HARNESS.md) · [r19-b A-b](../../integration/candidates/I4-E5-M4/M4U/review/A-b.csv) · Board and pin map frozen. Unpowered dry fit only.

[简体中文](BOARD-MAP.zh-CN.md) · [Pin and net reference](PIN-NET-REFERENCE.md) · [Component atlas](COMPONENT-ATLAS.md)

## Orientation first

![Exact CAD-derived location map, top and physically flipped back](images/board-location-map.svg)

[Open the scalable location map](images/board-location-map.svg) · [All 184 footprint locations](data/footprint-locations.csv) · [All 638 pad objects](data/pad-map.csv)

| Front (component side) | Back (physically flipped view) |
| --- | --- |
| ![Actual r19 front CAD view](../media/r19-board-top.jpg) | ![Actual r19 rear CAD view](../media/r19-board-bottom.jpg) |

The SVG is a **location annotation** derived from the exact 14 Edge.Cuts segments and pad centres of the frozen `i4.kicad_pcb`. It is not a PCB artwork plot, drill drawing, photo, component-sized drawing or electrical test record. Marker sizes and documentation labels differ from physical pad copper/production legend. The complete CSV is authoritative for crowded components whose labels cannot fit the overview. The imagery above is the actual board render; [media provenance](../media/README.md) explains the model scope.

Put the antenna edge at the top. In the front (component) view, the USB-C receptacle J1 is on the right, and the 16-land fixed-tail bank is across the bottom. The back view is physically flipped about the vertical axis: USB edge moves to the left, while the antenna remains at the top. There are no back-side populated bodies; all 184 footprint records are front-side, including mechanical holes and special footprints. The nominal outline is 60.0 mm wide by 72.2 mm long, with a local J1 recess, not a rectangle to be filled in.

### Coordinate system and lookup grid

- Native KiCad X increases to the right, Y increases down, in mm. The outline centre lines span X=70–130 and Y=47.8–120.0. Positions are reported to 0.000001 mm where present in the source; this is CAD resolution, not production accuracy.
- The original board `pads.csv` uses a design origin at native `(100,100)` and a Y-up convention. Therefore `native_x = 100 + design_x`, `native_y = 100 - design_y`. The extraction validates this relationship for all 612 numbered physical pad objects.
- Documentation grid A–F divides X into 10 mm bands (A=70–<80, B=80–<90, C=90–<100, D=100–<110, E=110–<120, F=120–130). Rows 1–8 run from Y=47.8 downward in 10 mm bands; the final row is shorter. Grid addresses are assigned from each footprint origin or pad centre, not whole component extents. They are document references, not PCB silk.
- The grid sticks to the physical coordinates when flipped; in the back view columns read F–A left-to-right. The `kicad_rotation_deg` field is native KiCad orientation. Use CAD pad centres and footprint outlines rather than eyeballing a photograph.

For a first design review, find U1 using the component origin (`100,60` mm), J1 using the connector origin (`126.325,76` mm), then TP8 (`109,73.65` mm). Inspect the symbol's pad/position in KiCad, and check its net in the [pin/net reference](PIN-NET-REFERENCE.md) before considering any physical inspection.

## Reading the markings

The `silkscreen-text.csv` lists 29 **board-level stroke text objects plus 27 actually visible footprint reference texts**. Other labels/logos were drawn as vector polygon graphics rather than `PCB_TEXT`; 347 board-level silk shapes were counted. The [identity generator](../../integration/candidates/I4-E5-M4/src/identity/identity-e5.py), [legend truth audit](../../integration/candidates/I4-E5-M4/evidence/legend-audit-r19.txt) and actual render document these graphics. A missing printed refdes does not mean a missing component. Part designators are recovered from the footprint and full index.

### Functional front markings

| Actual marking | Where / scope | Meaning |
| --- | --- | --- |
| `AUTONOMOUS-VCI` and logo | identity strip below U1, vector artwork | Project identity |
| `I4-E5 R19` | front identity strip | Fab revision; electrical baseline remains r18 |
| `SYS` | D12, via R92 | System status LED design, `/LED` → `/IND2`; intended behaviour, not observed illumination |
| `3V3` beside D11 | D11, via R91 | `/VDD33` rail indicator via `/IND1` |
| `5V` | D10, via R90 | `/CAR5` rail indicator via `/IND0`, not all possible host supply states |
| `B61`, `B60`, `RX` | TP1, TP2, TP3 | Internal strap or UART RX net identification |
| `EN` and `3V3` beside TP6/TP7 | Near left of module | Enable and board-side rail testpad identifiers |
| `JTAG`, `+` | TP8/TP9 | USB Serial/JTAG pair, `+` identifies TP9 (not UART TX) |
| `1`, `9` | Front row starts | Fixed-tail land numbering; complete numbers on back |
| White dashed isolation boundaries | Front and back, where drawn | Visual copper-free functional-isolation boundary; not an electrical connection, not a protective isolation rating |

TP4 and TP5 exist in the CAD but do not have `TX` or `GND` stroke text in the frozen board; use the coordinates in the pin reference. The second `3V3` marking beside TP7 denotes a test point; the one beside D11 is an indicator. Do not mistake the letters `JTAG` for the UART pair or interpret `5V` as a user-accessible input pin.

### Back markings and artwork

| Back marking | Intended meaning |
| --- | --- |
| `AUTONOMOUS-VCI` / `VEHICLE COMMUNICATION INTERFACE` | Project name and descriptor |
| Gold logo / ENIG mark | GND copper exposure through B.Mask at native X=103.26–107.74, Y=50.80–56.20 mm, not a separate trace, logo electrical node or test pad |
| `I4-E5 R19` | Fabrication identity |
| `2 × CAN FD · K-LINE · 100BASE-TX` | Design interface types, not vehicle compatibility certification |
| `ISOLATED USB-C · ESP32-S31` | Functional USB isolation and design MCU/module |
| `ENGINEERING SAMPLE` | Project revision status |
| `S/N`, `QC` fields | Intended serial/inspection record fields; not a populated serial or quality stamp |
| `DESIGNED BY WEIZE YUAN · 2026` | Designer attribution |
| DLC map legends, numbers 1–16 | Host-side cavity mapping; see [pin reference](PIN-NET-REFERENCE.md#vehicle-side-fixed-tail-land-bank) for exact nets and absent cores 4, 9, 15 |
| `USB-C`, `ISOLATED` | Connector-side island labels |

The copper-exposed mark is documented in [DFM §10](../../integration/candidates/I4-E5-M4/DFM/FAB-NOTES.md#10-标识层r19-新增不影响电气). The six-layer PCB design includes front signal copper, inner ground/power/signal layers and bottom signal copper. The mark may visually resemble a contact but is not a test point. Mounting holes H1–H4 and two J1 locating holes are mechanical NPTH; they do not represent six electrical nodes.

## Designator vocabulary

| Prefix | Typical type in this board | How to locate |
| --- | --- | --- |
| `U` | Integrated circuits / module (e.g. U1 S31, U6 Ethernet PHY, U13 USB isolator) | Search component atlas and footprint index |
| `R`, `C`, `L` | Resistors, capacitors and inductors | Search the refdes; use actual two/other pad entries, not generic guesses about functions |
| `D`, `Q` | Diodes/LEDs and transistors | Read pin numbering, schematic and component datasheet |
| `F`, `T`, `Y` | Protection fuse, transformers/magnetics, crystal | Search exact footprint / component atlas |
| `J`, `TP`, `H` | Receptacle/tail land, internal service point, mechanical mount | [J and TP tables](PIN-NET-REFERENCE.md), location map |

`R5` is explicitly DNP in the frozen PCB data (`DNP chassis`); a footprint still exists in the PCB. “Not fitted” is not equivalent to “not present in CAD” or a spare point for modification. Use the as-built configuration and authorized acceptance process, not a guessed jumper or modification.

The [audit JSON](data/pinmap-audit.json) reports extraction counts and hashes; [reproduce/check](PIN-NET-REFERENCE.md#reproduction-and-review) documents the method. Physical probe accessibility with housing, fitted components and conformal materials has not been validated. Always distinguish a board reference from a certified test procedure.
