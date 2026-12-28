# Public snapshot verification

## 2026-12-28 · [M4-U p7](../integration/candidates/I4-E5-M4/M4U/) · HOLD

The p7 pair keeps the lower slot open and moves the straight edge of the lid down 0.59 mm at J1. The 9.48 mm opening leaves a nominal 0.275 mm above the socket. Keep both halves together. No change to r19 routing, mounts, firmware or TAIL13-r1. [Current tests](../integration/candidates/I4-E5-M4/M4U/VALIDATION.md) cover CAD, slicing, offline builds and simulation. The public host and bilingual preview were exercised locally. The target rebuild and CAM comparisons were performed on the corresponding frozen engineering inputs. [Physical acceptance](../integration/candidates/I4-E5-M4/M4U/review/acceptance.csv) remains 0/50. Use [A-b](../integration/candidates/I4-E5-M4/M4U/review/A-b.csv) for 5 bare boards and 2 assemblies with 3 sets supplied. Historical 7-set quantities refer to a different build. [Gate list](../integration/candidates/I4-E5-M4/M4U/BLOCKERS.md).

## Earlier records

A fresh host-only test was executed on 2026-12-25 against the curated source copied from the frozen candidate. It passed core 61, policy 63 and vehicle-link 50,984 checks; the synthetic dataset SHA-256 matched. The test binary was moved out of the public tree. The original project was not modified.

The exact r19 CAD, r18 electrical baseline, schematic and 2,628-item fingerprint were independently checked. The public file manifest verifies this snapshot only. Full target compile, CAM re-export, browser E2E, hardware and vehicle tests were not repeated as part of this publication preparation; historical results and limitations are in the validation record.

Private procurement source columns were removed from the public BOM tables; the engineering part IDs, quantities and footprints are retained. The official license texts are unmodified upstream downloads; see LICENSE.md for scopes.

A later independent local rerun of the same host suites and frozen CAD checks is recorded in [host check evidence](HOST-CHECKS-2026-12-25.md). The latest host-only bilingual browser suite (43 checks) and raw application captures are documented in [preview evidence](media/simulator/PREVIEW.md).
