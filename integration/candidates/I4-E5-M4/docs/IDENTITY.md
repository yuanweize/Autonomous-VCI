# Autonomous-VCI · PCB identity guide (r19)

For: engineers and agents who change the board legend, the mark or the product media. Source of truth is the generator
`src/identity/identity-e5.py`; this page explains the rules it enforces. Never hand-edit legend in the KiCad GUI on a
release board: change the script, run it on the frozen electrical baseline, and re-run the r19 checks (§6).

## 1. Mark
- **Construction**: the board's own Edge.Cuts silhouette (USB notch omitted) as a ring; inside, one differential pair
  rising from the bottom edge (where the DLC lands are) to a common apex, forming an "A"; one via as the crossbar.
  Silhouette units: legs from (6, 72.2) and (54, 72.2) to the apex (30, 14); via at (30, 56); outline 60 × 72.2.
- **Sizes in use**: 5.4 mm ENIG (track 0.30, gap 0.30, ring 0.32, via r 0.25) on the bottom; 3.4 mm white legend
  (0.16 / 0.20 / 0.16 / r 0.16) on the front. `place_mark()` refuses any size whose web or line falls below 0.15 / 0.153 mm.
- **ENIG version** is a B.Mask aperture over solid GND pour. It may only sit where the script proves: fully inside the
  /GND fill, ≥ 0.20 mm from every track, via and pad, outside the antenna keep-out. Never over a split, a signal or
  the isolated island.
- Do not outline, shadow, rotate, recolour, or put text inside the mark. Minimum clear space: 1 mm.

## 2. Typography
| Tier | Use | Face | Size | Notes |
|---|---|---|---|---|
| Identity | wordmark, descriptor, spec lines, S/N/QC labels, engineer mark, DLC map | Source Sans 3 Semibold (600) / Bold (700, revision only), caps | wordmark 1.9 mm cap (bottom), 1.2 mm (front); text 1.0 mm cap | polygons from `glyphs-ss3.json`; tracking 0.05–0.16 em |
| Functional | refdes, LED, test point, JTAG, DLC land numbers | KiCad stroke font, caps | 1.0 mm high × 0.7–0.8 mm wide, 0.17 mm stroke | one size for every functional label |
Font: `src/identity/font/SourceSans3-wght.ttf` (Adobe, SIL OFL 1.1, SHA-256 042fe2cc…c7b9). Regenerate the atlas with
`PYTHONPATH=<fonttools+skia-pathops> python3 -I src/identity/glyphs.py` (overlaps removed, holes kept).

## 3. Colour, finish, process
Black LPI solder mask both sides, white legend both sides, ENIG (2 µin at JLC 6-layer default). No gold ink, no
coloured legend, no matte-black requirement (not a confirmed standard option). Legend ≥ 0.16 mm line, ≥ 1.0 mm text,
≥ 0.15 mm to any mask opening, ≥ 0.40 mm from the board edge, ≥ 2.6 mm from M2 hole centres.

## 4. Content rules
- Front: function first. Refdes only for ICs, connectors, magnetics, fuses, diodes and the crystal, and only where the
  label is nearer its own part than any other. Everything else lives in the assembly drawing and `locator.html`.
- Bottom: the identity face. Hierarchy top → bottom: mark, wordmark, descriptor; engineering block (revision, interfaces,
  ENGINEERING SAMPLE) and S/N + QC fields; engineer mark; DLC map; land numbers.
- Truth only: no certification, award or third-party logos; no ratings that the board has not passed (e.g. the
  isolator's 5.7 kV is a device rating, not a board result); no "HOLD" on copper or legend.
- The engineer mark `DESIGNED BY WEIZE YUAN · 2026` stays the same size as other 1.0 mm identity text.

## 5. Media
- Every image carries "CAD RENDER - NOT A PHOTO", revision and PCB hash on the image (`src/identity/media-r19.sh`).
- Vendor CAD (ESP32-S31 STEP) is bound only on the private copy `.refs/i4-e5-r19/board`; nothing exported from it is
  packaged. Confirm model and image rights and get the owner's agreement before any publication.
- Keep cameras fixed (`render-r19.py` VIEWS) so later revisions can be compared like for like.

## 6. Changing the identity layer
1. Edit `src/identity/identity-e5.py` (input is always `logs/e5-r18/i4.kicad_pcb` until the copper changes).
2. `KP src/identity/identity-e5.py logs/<new run>`: it aborts if any non-legend item changes and lists every refused item.
3. `src/final-e5.sh <run>-final`, `src/dfm-e5r19.sh` (with the new frozen copy), `compare-r18-r19.py` → must PASS.
4. New revision number on the board (`REV` in the script), new package name; old packages are never overwritten.
If the copper changes, this is no longer an identity revision: run the full E5 chain (run-e5.sh, final, sim, DFM, envelope).
