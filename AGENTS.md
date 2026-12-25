# Agent workflow

Read [Architecture](docs/ARCHITECTURE.md), [Engineering record](docs/ENGINEERING-RECORD.md), [Validation](docs/VALIDATION.md) and relevant skill before editing.

- Use the editable r19 KiCad design and preserve r18 electrical reference. Never present a legend change as a new validated electrical design.
- Keep claims proportional to evidence, reproduce host-only tests, explicitly state skipped checks, and retain known failures.
- Do not flash, connect a real vehicle, bypass authorization or acceptance, place purchase orders or upload design files to third parties without explicit authorization.
- Preserve interlocks, session supervision and data provenance; avoid plaintext credentials, real VIN/vehicle data and private reference files.
- Verify dependency licenses and supplier CAD rights. Do not copy private models/files into public commits.
- Document changes in engineering decisions, update version/hash bindings and run focused tests. No production release without documented first-article and physical validation.
