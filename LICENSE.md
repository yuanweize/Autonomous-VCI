# Open-source licensing

Copyright © 2026 Weize Yuan.

Autonomous-VCI uses three standard open licences for original project material. Commercial use is permitted, subject to the applicable terms. This is a scope map, not an extra restriction or a single blanket licence. The full licence texts control.

| Original project material | SPDX identifier and licence text |
|---|---|
| Hardware design (editable PCB/schematic, original hardware library entries and envelopes, CAD and manufacturing/design source, hardware evidence and engineering data) | [CERN-OHL-S-2.0](LICENSES/CERN-OHL-S-2.0.txt) — CERN Open Hardware Licence Version 2, strongly reciprocal |
| Firmware, host simulator, portable core, UI, software tests, build and engineering scripts | [Apache-2.0](LICENSES/Apache-2.0.txt) — Apache License, Version 2.0 |
| Narrative documentation, original presentation images and media, and synthetic diagnostic datasets | [CC-BY-4.0](LICENSES/CC-BY-4.0.txt) — Creative Commons Attribution 4.0 International |
| Identified KiCad-derived library footprints | [CC-BY-SA-4.0](LICENSES/CC-BY-SA-4.0.txt) with the upstream [KiCad library design exception](https://www.kicad.org/libraries/license/) |
| Source Sans 3 font and derived glyph resources | [OFL-1.1](LICENSES/OFL-1.1.txt); original font and upstream notice remain together |
| External referenced projects and data | Respective upstream licences and rights; no new licence grant here |

The [REUSE.toml](REUSE.toml) file provides the path-level SPDX scope mapping without changing frozen CAD/firmware bytes. If a third-party notice applies, it takes precedence over any project scope declaration for the corresponding third-party material. See [NOTICE.md](NOTICE.md).

## Hardware source and commercial use

**Source Location:** https://github.com/yuanweize/Autonomous-VCI

CERN-OHL-S-2.0 allows use, modification, manufacture, sale and distribution, subject to its conditions. When conveying modified Covered Source or Products, comply with its strongly reciprocal source obligations, including retaining notices and making the required Complete Source available under its terms. The Complete Source requirements and Available Component exceptions are defined in the actual licence, particularly sections 1, 3 and 4. The separately published original software is under Apache-2.0; this does not remove a product distributor's CERN-OHL-S obligations. The public engineering snapshot is not a claim that every external tool, supplier part or mechanical source needed to manufacture a finished product is included.

Software under Apache-2.0 may be used, modified and distributed commercially with the required licence/notice and modification information; its patent terms also apply. Documentation and original presentation media under CC BY 4.0 may be reused commercially with appropriate attribution, a licence reference and indication of changes where required. Independent third-party rights, exclusions and upstream terms remain in effect. No trademark licence, certification, or guarantee of fitness for a vehicle is implied.

## Third-party materials and provenance

The five KiCad-derived local footprints `DCU.kicad_mod`, `DGK.kicad_mod`, `DNP0603.kicad_mod`, `USB4105_E2.kicad_mod` and `USB4105_E5.kicad_mod` retain the CC BY-SA 4.0 licence, attribution and KiCad library design exception. The electronic design using these libraries and its generated outputs can use the project licence as allowed by that exception; it does not relicense separate derivative library files.

The Espressif S31 surface model used in specified CAD presentation renders is covered by its official library [CC BY-SA 4.0 with electronic-design/generated-file exception](https://github.com/espressif/kicad-libraries/blob/main/LICENSE.md). Its upstream model file is not bundled. The project grants rights only to its own material and retains notices for any dependencies or render inputs; see [media provenance](docs/media/README.md).

The three primary licence texts are unmodified SPDX reference texts aligned with the published [CERN](https://cern-ohl.web.cern.ch/), [Apache](https://www.apache.org/licenses/LICENSE-2.0) and [Creative Commons](https://creativecommons.org/licenses/by/4.0/legalcode) licences. This licensing update applies to the current source tree; historical snapshots keep their historical notices. It does not publish private procurement records, third-party supplier meshes or new hardware evidence.
