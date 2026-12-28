# Media provenance

## Current · [M4-U p7](../../integration/candidates/I4-E5-M4/M4U/media/) · PCB bfe6cb254f51

Product, open, J1, tail and assembly images are Blender CAD views from M4-U case geometry and r19 engineering artwork. The insert is omitted. No external cable, contact or latch fit is implied. The p6/p7 detail compares the straight edges under identical lighting. The USB comparison shows the original M4, revised lower half and closed split. Sections are CAD measurements. Toolpaths are PrusaSlicer output. The harness illustration comes from TAIL13-r1 and the profile map. KiCad board views, copper, individual component details and software simulator captures stay on their original versions. No photos or on-car evidence. Earlier connected, connector and enclosure illustrations are historical only.

## Historical sources and unchanged r19 references

- `stackup-purple-red.png`: Blender render of six actual frozen r19 copper exports, recolored purple/red for legibility; layer spacing exaggerated. It includes no supplier case or ESP32 vendor model. Source image SHA-256 `001c23ea8866311712829d99a028b9522d62a29e3bc1ad95fc165ef41fa17f5d`; public PNG SHA-256 `50eea253e0ab570f55566ccfccb79b0e6a15aacb2a61f1b57507b231ad9b4373`. PNG metadata removed without changing pixel data.
- `stackup-six-layer.png`: original r19 copper-layer engineering illustration. Both show CAD geometry, not a photograph or measured physical result.
- `simulator/`: historical host-side synthetic-dataset E2E captures. The new `simulator/en/` and `simulator/zh-CN/` are actual bilingual host preview captures; [provenance and tests](simulator/PREVIEW.md). None show a real vehicle or mounted unit.

The earlier electrical-only images remain available as reference; the product overview uses the higher-fidelity r19/M4 images described below.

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


## Original r19 M2 presentation and complete M4 assembly

The original r19 M2 board render images are reused without changing their composition, merely resized and compressed as JPEG. These preserve the PCB identity, copper finish, actual component placement and silkscreen. The source board SHA-256 remains `bfe6cb254f51b77f799079a970da4653c1c5bde7725cd220cd322ca711eafb30`.

The S31 module model embedded in the original rendering GLB was independently verified byte-identical to Espressif's [official KiCad library ESP32-S31-WROOM-3_V1_1.STEP](https://github.com/espressif/kicad-libraries/blob/main/3dmodels/espressif.3dshapes/ESP32-S31-WROOM-3_V1_1.STEP), SHA-256 `a0178d5b0749b51f42d2999aefa6f89f19a8e1517054f4dd2d08f0c37ef81a5a`. Espressif publishes its library under [CC BY-SA 4.0 with the electronic-design/generated-file exception](https://github.com/espressif/kicad-libraries/blob/main/LICENSE.md). Other component models use KiCad library data under the [KiCad library design exception](https://www.kicad.org/libraries/license/) and original part models. No upstream module STEP or private GLB is bundled.

The M4 shell, spine, lens, fasteners, seat and cable boot are the original parametrically authored mechanical design geometry. The full-assembly JPEGs retain the original Blender M2 materials, lighting, camera and the native GLB/13-core tail. The supplier Delphi plug insert and derived receptacle mesh were excluded from the render: the connector bodies use independently authored chamfered visual envelopes in the coordinate frame documented by [FIT-INTERFACES.json](../../integration/candidates/I4-E5-M4/fit/harness/FIT-INTERFACES.json), with an open shroud, two contact rows, a distinct adapter receptacle, molded ribs and illustrative retention details. Nominal outer dimensions and 16-contact format are informed by the public [12110252 product specifications](https://www.mouser.com/en/ProductDetail/Aptiv-formerly-Delphi/12110252?qs=S4en3me2quj5ATjDtKZGbA%3D%3D); the 13-core design is documented by [FIT-TAIL13.json](../../integration/candidates/I4-E5-M4/fit/harness/FIT-TAIL13.json). No manufacturer drawings, STEP or proprietary model are bundled or loaded for these connector views. The contact geometry, retention features and cable routes are illustrative, not manufacturer CAD, a pin-map reference or connector-fit evidence. The model’s board position and original shell have not been changed.

The high-contrast six-panel artwork is the **exact** original image previously used in the author's project gallery: `r19-copper-layers-grid.jpg`, 1920 × 1660 px, SHA-256 `b254c72b03cf2cb396b868ddd24a3c7559338c8b746f4bc25c3b61d7b4aaee7a`. It is built from the six native r19 KiCad copper exports (F.Cu, In1.Cu, In2.Cu, In3.Cu, In4.Cu, B.Cu), with separate functional labels; only the presentation color changes, not actual conductor geometry. The earlier exploded stackup images remain available.

| Public image | Source |
|---|---|
| r19-hero-front.jpg | original M2 hero-front.png, SHA-256 `285bf855d2f70742c67dbf2881103b2b112e52fa84c81cf99cd3c64b5926a097` |
| r19-hero-back.jpg | original M2 hero-back.png, SHA-256 `7fd454dce0d6a35b6ccaf6603b4dc73b1dc852539bff9cec96f3b525ad50dd15` |
| r19-detail-s31.jpg | original M2 detail-s31.png, SHA-256 `d4f453199de53ac6f434ee8c65d3f328f98a8bb57a8e625a7991bf1b689ef2ee` |
| r19-detail-usb.jpg | original M2 detail-usb.png, SHA-256 `70b46167320e197cb0a32a4a71b3ebde7451dd27b3f397795decc99f19000113` |
| r19-detail-mark.jpg | original M2 detail-mark.png, SHA-256 `da0e0051e6adc34b0f9badf73f245a0dde4745be88b96e805bc28d72867fbb60` |
| r19-board-top.jpg | original r19 orthographic KiCad top, SHA-256 `05f8279b748521af050268a1182562fb9dcd0ff5b379a155caa0e7bfa5e8c3ea` |
| r19-board-bottom.jpg | original r19 orthographic KiCad bottom, SHA-256 `9d6a72a7ce84046f38a920ae5615292f6bb9d5f26796d3c50659d3fd71de032d` |
| r19-exploded.jpg | original M2 assembly geometry with newly detailed independent interface shell and recessed contacts |
| r19-connected.jpg | same, both USB-C and vehicle-side adapter cable shown |
| r19-detail-tail.jpg | same, actual tail and lands close-up |
| r19-connector-detail.jpg | new close-up of independently modelled interface shell, contact rows and illustrative retention detail |
| r19-copper-layers-grid.jpg | exact original high-contrast six-panel copper-layer artwork, SHA-256 above |

The design/CAD renders are for engineering illustration; see the [validation record](../VALIDATION.md) for physical and vehicle status. JPEG metadata is stripped; the public checksum manifest binds each exported image. New original design media use the project’s CC BY-NC documentation scope; earlier open-license grants for previously published material remain valid. Applicable third-party library exceptions and rights remain intact; see the [license map](../../LICENSE.md).
