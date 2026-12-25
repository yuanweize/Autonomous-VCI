# Media provenance

- `stackup-purple-red.png`: Blender render of six actual frozen r19 copper exports, recolored purple/red for legibility; layer spacing exaggerated. It includes no supplier case or ESP32 vendor model. Source image SHA-256 `001c23ea8866311712829d99a028b9522d62a29e3bc1ad95fc165ef41fa17f5d`; public PNG SHA-256 `50eea253e0ab570f55566ccfccb79b0e6a15aacb2a61f1b57507b231ad9b4373`. PNG metadata removed without changing pixel data.
- `stackup-six-layer.png`: original r19 copper-layer engineering illustration. Both show CAD geometry, not a photograph or measured physical result.
- `simulator/`: captures from the recorded host-side synthetic-dataset E2E run. Not real vehicle data or a mounted unit.

The current enclosure/vendor module rendering assets are not included because redistribution terms remain unverified.

## Electrical and interface assembly (2026-12-25)

The three new images were rendered locally from the native public CAD, not generated from a prompt or a product photo. FreeCAD tessellated 308 solids (139,628 triangles) from the frozen populated r19 STEP; Blender uses the actual component positions and PCB outline. The existing original 13-core tail/strain-relief and USB-C envelope mesh exports were reused from the FIT engineering CAD. No supplier enclosure model or external module surface model was loaded. The original component envelopes, illustrative materials/wire colors and short 4 mm USB cable continuation are for clarity; the exploded animation offsets are not dimensions. The housing, donor connector shell and actual mating vehicle connector are intentionally not reconstructed.

- `interface-assembly-exploded.png`: constituent electrical/interface groups separated along Z and connector axes.
- `interface-assembly-connected.png`: the same geometry placed at its modeled fit position.
- `pcba-top.png`: whole populated PCBA, orthographic square view.

The frozen public PCB hash is `bfe6cb254f51b77f799079a970da4653c1c5bde7725cd220cd322ca711eafb30`. Source STEP hashes:
- `fit/E5-r19-populated.step`: `7d0268fa2756994a6968311aaf2a233af4de48bcbc43685465517173498067a6`
- `fit/harness/TAIL13-OD1.78.step`: `5c0c2d27e49ee78acff209517e376bd0d780e3ab2bf682fcbcfcade1fcee302f`
- `fit/harness/TAIL13-conductors.step`: `98e00497024edd7950f45d481251c6bad20c2b6636ec1510c72f5c4bccf28095`
- `fit/harness/TAIL13-strain-relief.step`: `a5d6106dbe8195dc8dc002068f7b515b553329890d516bdda75c4cd400f4eb5e`
- `fit/harness/USBC-PLUG-envelope.step`: `1132525b8713177a2ded1cb7655985e2de365bdb46858ae973d6dfdca8207a55`

All public render PNGs are covered by the repository integrity manifest. These views describe the native engineering geometry; physical and vehicle evidence are tracked separately in [validation](../VALIDATION.md).
