# Licensing and commercial permissions / 许可及商业授权

Copyright © 2026 Weize Yuan.

Autonomous-VCI adopts a **source-available, noncommercial-first** model for new original material, so individual developers can study, experiment and collaborate under the applicable license. Commercial use outside the applicable license permissions requires a separate written authorization from the relevant rights holder. Noncommercial restrictions are not OSI-approved open-source terms.

## Scope of new original material

| Material | License and full text |
|---|---|
| Hardware design and manufacturing source, original CAD, engineering and fabrication evidence | [TAPR Noncommercial Hardware License 1.0](LICENSES/TAPR-NCL-1.0.pdf) (SPDX LicenseRef-TAPR-NCL-1.0) |
| Project-owned firmware, code, UI, host simulator, software tests and standalone engineering scripts | [PolyForm Noncommercial 1.0.0](LICENSES/PolyForm-Noncommercial-1.0.0.txt) |
| Project-owned narrative documentation, presentation media and synthetic data | [CC BY-NC 4.0](LICENSES/CC-BY-NC-4.0.txt) |
| Identified KiCad-derived footprints | [CC BY-SA 4.0](LICENSES/CC-BY-SA-4.0.txt), with the [KiCad library design exception](https://www.kicad.org/libraries/license/) |
| Source Sans 3 font and derived glyph resources | [OFL-1.1](LICENSES/OFL-1.1.txt) |
| External referenced projects and data | Respective upstream licenses and rights; no additional grant or restriction |

## Earlier grants remain valid

The repository previously published an open-licensed snapshot at [45469d5](https://github.com/yuanweize/Autonomous-VCI/tree/45469d5fa8f5445039bdcd38c7f2792301a46ef3), where original hardware was CERN-OHL-S-2.0, original software Apache-2.0 and original documentation/media CC BY 4.0. Those grants remain valid for the material made available under them, including unchanged files in the current tree. The retained complete license texts are [CERN-OHL-S-2.0](LICENSES/CERN-OHL-S-2.0.txt), [Apache-2.0](LICENSES/Apache-2.0.txt) and [CC BY 4.0](LICENSES/CC-BY-4.0.txt). Recipients may continue to rely on the earlier grants subject to their terms; this change does not retroactively revoke commercial rights or impose new restrictions on that material.

The [REUSE.toml](REUSE.toml) path map identifies previously licensed original files as open-license **OR** noncommercial-license alternatives, and new/updated original documentation as noncommercial. The original, unchanged portions of an updated file retain their earlier rights. New separate contributions and modifications from this point forward use the applicable new scope unless otherwise noted. The new hardware reference documentation, tables and location annotations use the new scope for their original expression and arrangement; they do not withdraw any prior license on underlying CAD or any rights in extracted facts. The full license texts and applicable third-party notices control.

## Hardware and commercial authorization

The TAPR NCL permits noncommercial manufacture under its terms, including a ten-unit limit in any twelve-month period unless a written exception is granted; distribution conditions include non-profit/at-cost and documentation obligations. It allows legal use of products without limitation and does not apply to software or firmware. It is not a blanket ban on commercial use of lawfully obtained products. No patent ownership, product certification, or guarantee of fitness for a vehicle is asserted.

For rights beyond the applicable licenses (e.g. commercial manufacture or distribution under the NCL, or commercial reuse of newly restricted software or media), contact [Weize Yuan on GitHub](https://github.com/yuanweize) about a separate written license; no confidential details should be posted publicly. No fee, permission or exclusivity is granted by an inquiry.

## Third-party materials and provenance

The five KiCad-derived local footprints `DCU.kicad_mod`, `DGK.kicad_mod`, `DNP0603.kicad_mod`, `USB4105_E2.kicad_mod` and `USB4105_E5.kicad_mod` retain CC BY-SA 4.0, attribution and the KiCad library design exception. Applicable design outputs may use the project license as permitted by the exception. Separate derived library files are not relicensed.

The Espressif S31 surface model used in specified CAD presentation renders is covered by its official library [CC BY-SA 4.0 with electronic-design/generated-file exception](https://github.com/espressif/kicad-libraries/blob/main/LICENSE.md). The source model is not bundled. The project grants rights only to its own material; supplier CAD, third-party firmware, and other dependencies remain subject to their original terms. See [NOTICE.md](NOTICE.md) and [media provenance](docs/media/README.md).

## 中文简述

从本次许可更新起，新原创硬件、软件和文档分别采用 TAPR NCL、PolyForm Noncommercial 与 CC BY-NC。个人学习和非商业开发可依相应条款开展；超出许可允许范围的商业用途请联系作者另行获得书面授权。此前已依 CERN-OHL-S、Apache-2.0、CC BY 4.0 发布的材料，其原许可授予继续有效，不能追溯撤回。KiCad、Espressif、OFL 等第三方材料仍遵循各自原许可。TAPR NCL 不限制合法取得实物产品的合法使用。以上为说明，具体以完整许可文本为准。
