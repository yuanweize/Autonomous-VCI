# Hardware engineering reference

[M4-U p6 · HOLD](../../integration/candidates/I4-E5-M4/M4U/) · [TAIL13-r1](../../integration/candidates/I4-E5-M4/M4U/HARNESS.md) · [r19-b A-b](../../integration/candidates/I4-E5-M4/M4U/review/A-b.csv) · Board and pin map frozen. Unpowered dry fit only.

**Autonomous-VCI · I4-E5 r19 / hostlink 0.4.0**  
[简体中文](README.zh-CN.md) · [Project overview](../../README.md)

Explore how the hardware works, identify any component or pad, and understand the decisions behind the circuit. Each reference is derived from the exact published r19 source, not a fictional schematic or training board.

| Start here | Use it to answer |
| --- | --- |
| [01 · Design guide](DESIGN-GUIDE.md) | Why was each subsystem designed this way? Follow power, data and supervision with annotated diagrams and circuit examples. |
| [02 · Component atlas](COMPONENT-ATLAS.md) | What does this component do? Look up every reference, value, package, MPN, assembly state, location and connected network. |
| [03 · Pin and net reference](PIN-NET-REFERENCE.md) | What connects to a given pin, net, wire land or actual test point? Check logical pins and physical pad instances separately. |
| [04 · Board map](BOARD-MAP.md) | Where is a component or marking physically located? Relate the board orientation and position map to the native KiCad files. |
| [05 · Offline simulator and development](../DEVELOPMENT.md) | See the host-side software and synthetic diagnostic results without hardware. |

<img src="../media/r19-hero-front.jpg" alt="Actual native CAD populated r19 board view" width="100%">

## Reference coverage

| Extracted source inventory | Count |
| --- | ---: |
| PCB reference designators | 184 |
| Intended fitted components | 154 |
| Wire lands / actual populated tail conductors | 16 / 13 |
| Design features (mechanical / test) | 13 |
| DNP reference | 1 |
| Unique labeled logical pin keys | 595 |
| Physical numbered pads | 612 |
| Unnumbered paste features / non-plated holes | 20 / 6 |
| Total physical pad objects | 638 |
| Explicit NC net keys / other named nets | 47 / 116 |

The counts are based on the frozen source design and verified exports. CAM network-attribute counts are a different measure. CAD/source parity is not physical validation or a bill-of-materials part count.

## Downloadable engineering data

- [Component atlas CSV](component-atlas.csv) and [role catalogue TSV](component-roles.tsv) for filtering by subsystem and reference.
- [Physical pad map](data/pad-map.csv), [net index](data/net-index.csv), [footprint locations](data/footprint-locations.csv), [silkscreen text](data/silkscreen-text.csv) and [pinmap audit](data/pinmap-audit.json).
- [Native-geometry board location map (SVG)](images/board-location-map.svg).
- Reproducible extraction tools: [component atlas generator](../../tools/generate_component_atlas.py), [pin/net/map exporter](../../tools/export_reference_pinmap.py).

Read the [release gates](../VALIDATION.md) before considering any physical work. This is an engineering HOLD design; CAD, source and host simulation do not constitute a real-vehicle or first-article result. The atlas and pin mapping also record document/BOM reconciliation issues. The source [license map](../../LICENSE.md) defines reuse rights, including preserved prior grants and separate third-party terms.
