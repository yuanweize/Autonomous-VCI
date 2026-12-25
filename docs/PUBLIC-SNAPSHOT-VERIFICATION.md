# Public snapshot verification

A fresh host-only test was executed on 2026-12-25 against the curated source copied from the frozen candidate. It passed core 61, policy 63 and vehicle-link 50,984 checks; the synthetic dataset SHA-256 matched. The test binary was moved out of the public tree. The original project was not modified.

The exact r19 CAD, r18 electrical baseline, schematic and 2,628-item fingerprint were independently checked. The public file manifest verifies this snapshot only. Full target compile, CAM re-export, browser E2E, hardware and vehicle tests were not repeated as part of this publication preparation; historical results and limitations are in the validation record.

Private procurement source columns were removed from the public BOM tables; the engineering part IDs, quantities and footprints are retained. The official license texts are unmodified upstream downloads; see LICENSE.md for scopes.

A later independent local rerun of the same host suites and frozen CAD checks is recorded in [host check evidence](HOST-CHECKS-2026-12-25.md). The latest host-only bilingual browser suite (43 checks) and raw application captures are documented in [preview evidence](media/simulator/PREVIEW.md).
