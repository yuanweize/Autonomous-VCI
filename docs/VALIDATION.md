# Validation and release gates

## 2026-12-28 · [M4-U p7](../integration/candidates/I4-E5-M4/M4U/) · HOLD

The p7 pair keeps the lower slot open and moves the straight edge of the lid down 0.59 mm at J1. The 9.48 mm opening leaves a nominal 0.275 mm above the socket. Keep both halves together. No change to r19 routing, mounts, firmware or TAIL13-r1. [Current tests](../integration/candidates/I4-E5-M4/M4U/VALIDATION.md) cover CAD, slicing, offline builds and simulation. The public host and bilingual preview were exercised locally. The target rebuild and CAM comparisons were performed on the corresponding frozen engineering inputs. [Physical acceptance](../integration/candidates/I4-E5-M4/M4U/review/acceptance.csv) remains 0/50. Use [A-b](../integration/candidates/I4-E5-M4/M4U/review/A-b.csv) for 5 bare boards and 2 assemblies with 3 sets supplied. Historical 7-set quantities refer to a different build. [Gate list](../integration/candidates/I4-E5-M4/M4U/BLOCKERS.md).

## Earlier records

**Artifact state: HOLD.** No board has been manufactured, powered, enumerated, RF tested, platform tested or connected to a vehicle. Do not treat this publication snapshot as fabrication release or authorization to connect. The selected manufacturer CAM outputs are design-review artifacts.

| Evidence level | Historical result (r19 / electrical r18) |
|---|---|
| KiCad CAD | ERC/DRC/unconnected/consistency 0 at recorded checked configuration; strict-mode exceptions documented |
| Geometry | 0.60 mm minimum functional isolation clearance; 13-core envelope fit simulated, not measured |
| CAM | Six copper layers; 332 Type VII fill/cap vias (5 pad vias) and 586 stencil openings; independent parse passed |
| Circuit calculations | 181 fault scenarios, 0 violations; supply switching 256/256 in strategy range; startup transient remains under review |
| Firmware build | Two same-source builds historically byte-identical; frozen binary is not distributed in this source-only snapshot |
| Host simulation | 61 core, 63 policy, 50,984 vehicle-link checks; 69 pin, 72 USB descriptor and 82 browser E2E checks previously recorded |
| Mutation testing | 9/11 caught, two surviving guards identified as redundant |
| Physical and vehicle | Not performed |

Actual reproduced host-run results for this public export, when present, are separate at the end of the development record. Original retained evidence is found in the candidate subfolder; omitted private raw logs stay in the internal project. Public integrity manifest covers only the curated export, not the p4 archive.

## Remaining gates

- Critical part supply (ESP32-S31 module, UCC33420 isolated converter), customer-supplied component acceptance; supplier inventory is time-sensitive.
- Boardhouse stack-up, impedance, filled/capped via, finishing and process confirmation; assembly quote/part verification.
- Board designation, first-article inspection, independent electrical safety, power-transient, isolation, EMC/radio and USB platform tests.
- Verify each actual vehicle adapter/harness and electrical interface with dedicated safe fixtures and an authorized qualified engineer, starting with physical lab gates; never bypass acceptance or authentication.
- Regulatory, product and market suitability review before making any production or compatibility claims.

No fabricated physical evidence, manufacturer endorsement, CE marking or award claim is implied. Functional isolation in the design is **not established safety isolation**.
