# Licensing and commercial permissions

Copyright 2026 Weize Yuan.

Autonomous-VCI is **source-available, noncommercial**, not an OSI-approved open-source project. It is published for personal study, research, development, and noncommercial collaboration under the following distinct terms. The unmodified license texts control; this map is explanatory, not an additional restriction.

| Material | License |
|---|---|
| Original firmware, host simulator, portable core, UI, software tests, Python/shell/other scripts and agent workflow code | [PolyForm Noncommercial 1.0.0](LICENSES/PolyForm-Noncommercial-1.0.0.txt) |
| Original PCB and schematic design, original custom footprints and envelopes, CAM/manufacturing and design documentation, original hardware CAD and design evidence | [TAPR Noncommercial Hardware License 1.0](LICENSES/TAPR-NCL-1.0.pdf) (also provided in the hardware design folder) |
| Original narrative pages, project documentation and own media under `docs/` and root README | [CC BY-NC 4.0](LICENSES/CC-BY-NC-4.0.txt) |
| KiCad-derived library footprints named below and upstream library data where applicable | [CC BY-SA 4.0](LICENSES/CC-BY-SA-4.0.txt) with the upstream [KiCad library design exception](https://www.kicad.org/libraries/license/) |
| Source Sans 3 font and derived font resources | [SIL OFL 1.1](integration/candidates/I4-E5-M4/src/identity/font/LICENSE-OFL.txt); font/derived outline resources preserve applicable upstream terms |
| External referenced projects and data | Respective upstream licenses and rights; no new license grant here |

The KiCad-derived files in `integration/candidates/I4-E5-M4/integration/board/I4.pretty/` are `DCU.kicad_mod`, `DGK.kicad_mod`, `DNP0603.kicad_mod`, `USB4105_E2.kicad_mod` and `USB4105_E5.kicad_mod`. These retain the KiCad library license and attribution. They were modified for the candidate land geometry/placement. The electronic design using these libraries and its generated outputs benefit from KiCad's library design exception; it does not relicense the separate derivative library files.

The TAPR NCL limits making products to ten units in any twelve-month period unless a written exception is granted; distribution conditions include non-profit/at-cost and documentation obligations. Its terms allow use of products for legal purposes without limitation. PolyForm and CC BY-NC limit their respective licensed material under their own stated terms, including any express exceptions. Do not equate these licenses with a blanket ban on all commercial hardware use, nor infer patent ownership or product certification.

Commercial manufacture/distribution beyond TAPR permissions, commercial software use beyond PolyForm permissions, or commercial reuse beyond CC BY-NC permissions requires separate written agreement with the rights holder. For a commercial license inquiry, contact [the repository owner on GitHub](https://github.com/yuanweize) or open a licensing issue without including confidential business details. No commercial permission or pricing is granted by a public issue or this README.

Third-party notices are preserved in [NOTICE.md](NOTICE.md). No rights-unverified supplier geometry, data sheets, private logs, real vehicle data, or firmware binaries are distributed. Nothing in these licenses overrides applicable laws or constitutes physical validation.
