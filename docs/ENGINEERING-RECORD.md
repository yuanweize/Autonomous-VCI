# Engineering record

## 2026-12-28 · [M4-U p7](../integration/candidates/I4-E5-M4/M4U/) · HOLD

The p7 pair keeps the lower slot open and moves the straight edge of the lid down 0.59 mm at J1. The 9.48 mm opening leaves a nominal 0.275 mm above the socket. Keep both halves together. No change to r19 routing, mounts, firmware or TAIL13-r1. [Current tests](../integration/candidates/I4-E5-M4/M4U/VALIDATION.md) cover CAD, slicing, offline builds and simulation. The public host and bilingual preview were exercised locally. The target rebuild and CAM comparisons were performed on the corresponding frozen engineering inputs. [Physical acceptance](../integration/candidates/I4-E5-M4/M4U/review/acceptance.csv) remains 0/50. Use [A-b](../integration/candidates/I4-E5-M4/M4U/review/A-b.csv) for 5 bare boards and 2 assemblies with 3 sets supplied. Historical 7-set quantities refer to a different build. [Gate list](../integration/candidates/I4-E5-M4/M4U/BLOCKERS.md).

## Earlier records

This curated record captures findings, decisions and verification evidence. It is not a transcript of private conversations and does not include raw supplier quotations or internal context.

| Version | Material change |
|---|---|
| E5 r11 → r18 | Corrections to switching behavior, USB supply budget, guarded activation design, component-footprint/BOM consistency, and current-source test gates |
| r18 → r19 | Non-electrical identity/legend update, back mask ENIG mark, stack-up and finish metadata, original component envelopes |
| Package p2 | 13-core fixed-tail and connector envelope, version binding, CAD media methodology |
| Package p3 | Supply and DFM procurement review; no PCB or firmware change |
| Package p4 | Component sourcing variant r19-b; frozen PCB, copper, CAM, placements and firmware unchanged |

The r18 electrical baseline and r19 fab revision are intentionally distinct. Original on-disk hashes are retained and verified. The historical firmware app SHA is recorded, not redistributed. The r19 non-legend fingerprint has 2,628 entries and matches r18.

## Method

1. Preserve a frozen known baseline and record a change as design, electrical, mechanical, documentation or supplier-only.
2. Maintain source/target binding; isolate layout changes from legend-only industrial design.
3. Generate and independently inspect CAM, drills, via filling and stencil data; compare layer geometry and record tool/version details.
4. Distinguish CAD, calculation, compile, simulation, bench and real-world evidence; keep failed findings and limitations.
5. Produce a new revision for substantive change. Do not overwrite or silently promote a HOLD artifact.

See [Validation](VALIDATION.md), [Agent workflow](../AGENTS.md), [skills](../skills/), and the original source/evidence tree. Private vendor geometry, procurement records, screenshots of supplier sites, binaries and archive history were intentionally excluded from this publication review.
