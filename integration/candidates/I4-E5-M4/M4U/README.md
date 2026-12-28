# Autonomous-VCI · M4-U p7 · HOLD

I4-E5 r19 · electrical r18 · assembly BOM r19-b · TAIL13-r1 · hostlink 0.4.0

**只允许断电试装和离线模拟。** 0/50 physical checks. No fabrication, power, vehicle, programming or production release.

| 用途 / Task | 文件 / Files |
|---|---|
| 先印两件，各一件 / Print one each | [下壳 Back ↑](PRINT/Back.3mf) · [上盖 Deck 已翻转](PRINT/Deck.3mf) · [STL 备选](PRINT/) |
| 试装 / Dry assembly | [装配、方向、尺寸与公差](BUILD.md) · [其余打印件](PRINT/) · [外购件](review/kit.csv) · [爆炸图](media/assembly.jpg) |
| 修改 / Edit | [FreeCAD](CAD/M4U.FCStd) · [壳体](CAD/Case.step) · [分件 STEP](CAD/) · [公开装配](CAD/Core.step) |
| 线束 / Loom | [接线与防误插](HARNESS.md) · [F11](review/F11.csv) · [独立 BENCH](review/BENCH.csv) |
| 电路 / Software | [r19 PCB](../integration/board/i4.kicad_pcb) · [电路图](../integration/board/i4.kicad_sch) · [固件及离线模拟](../hostlink/) |
| 验收 / Evidence | [验证范围](VALIDATION.md) · [P0–P17](review/acceptance.csv) · [阻塞](BLOCKERS.md) · [A-b 数量](review/A-b.csv) · [SHA-256](release/BINDING.json) |

**p7 成对使用 FitBack 和 FitDeck。** 白盖直边下移 0.59 mm。USB-C 中段宽 9.48 mm，侧向名义各 0.27 mm，上方 0.275 mm，插座内收 0.58 mm。不可混用 p6。后端对插件暂停选购。

Use both p7 halves together. The straight lid edge sits 0.59 mm lower at J1. The socket and PCB stay fixed. [Compare with p6](media/compare.jpg) · [Local section data](review/sections.json) · [Rollback as a pair](https://github.com/yuanweize/Autonomous-VCI/releases/tag/v0.4.0-m4u-p6)

![M4-U · design render](media/product.jpg)
![Original Back, revised Back and closed joint](media/usb.jpg)

原 M4 外轮廓、分件线主体、板位、孔位、颜色及表面设计保留。下壳 USB-C 孔顶随盖取走，盖内局部加厚。编辑 FreeCAD 中的局部切除与加料特征，历史基体为内嵌实体。尾线导向试件是独立的断电工装。两壳之外需 Seat ×4、Spine 和 Lens 各一件，试排线加 TrialBoot ×1，另备独立托夹。请勿叠加 Stop。手合壳前先读装配卡。

The M4 shell retains its exterior and board mounting. The local USB split is editable on embedded solids. The closed CAD view, [open assembly](media/case-open-board.jpg), [J1 open](media/usb-open-board.jpg), [J1 closed](media/usb-board.jpg) and [tail detail](media/detail-tail-board.jpg) illustrate nominal geometry. Core includes the r19 board model, original case parts and tail geometry. Supplier insert and detailed module sources are excluded. The family J1 model has corrected stake length in STEP. Real plug, contact, latch and boot qualifications remain open. No mock mating connector is fitted. The [wiring drawing](media/harness.jpg) is a schematic. All product images are CAD, all UI captures are simulation. No prototype photographs.

Public source and license notices are in the [tagged tree](https://github.com/yuanweize/Autonomous-VCI/tree/v0.4.0-m4u-p7). The previous p4 binding describes the frozen electronics and historical kit. Use only this folder for mechanical prints.
