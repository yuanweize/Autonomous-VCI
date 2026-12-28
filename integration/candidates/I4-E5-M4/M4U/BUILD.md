# M4-U p6 · 断电试装卡 / Dry fit only

[打印件](PRINT/) · [购买样件规格](review/kit.csv) · [变更实体](CAD/M4U.FCStd) · [标称总装](CAD/Core.step) · [P0–P17](review/acceptance.csv)

## 01　先打印两件壳

| 文件 · mm，已摆正 | 数量 | 工艺和检查 |
|---|---:|---|
| [Back](PRINT/Back.3mf) | 1 | 外底向下，开口向上。检查 U 形槽两肩、底唇和四个支承面。 |
| [Deck](PRINT/Deck.3mf) | 1 | 外面朝下，已绕 X 翻转 180°。检查上沿、灯窗和螺柱。 |
| [Seat](PRINT/Seat.3mf) | 4 | 试配环。实测板厚后选配绝缘垫，不能靠螺钉拉平。 |
| [Spine](PRINT/Spine.3mf) / [Lens](PRINT/Lens.3mf) | 各 1 | 饰面和透明窗试形，薄件单独打印。透明度、遮光及保持未验证。 |
| [TrialBoot](PRINT/TrialBoot.3mf) | 1 | 仅排线样件，孔轴竖直，内端面贴床。自带止挡，替代包覆体、止挡及内灌封三者，禁止叠装。 |
| [Stop](PRINT/Stop.3mf) | 可选 1 | 单独检查止挡轮廓用。生产结构依赖专用低压包覆工艺。 |

Each 3MF contains one part, with the same geometry in STL. Use one format per part. Dry, dimensionally calibrated PLA for cool bench samples only. No vehicle exposure. Use the [profile](src/print.ini) as a geometry study and configure the actual printer and material separately. No machine G-code included.

0.4 mm 喷嘴，0.45 线宽，0.10 层高，首层 0.20，象脚补偿 0.15，4 周壁，实心，40° 阈值，仅平台支撑，接触距 0.20，3 层界面。最大高度由尾部决定，两壳大面仍需支撑，接触面可能留痕。不要直接放平壳体大面截掉尾部。先校准流量、XY 收缩、孔径和 Z，检查翘曲。0.3% 收缩会使 65 mm 跨距变化约 0.20 mm，已接近局部公差。不要统一缩放补孔。首层远离 USB，仍需检查垫片和定位孔。若侧壁断线、变形或夹座，停装并保留失败件，禁止剪梁、扩孔或胶补。

![Same-camera split](media/usb.jpg)
![Vertical lines through exact solids](media/sections.png)
![PrusaSlicer extrusion vectors](media/toolpath.png)

## 02　USB-C 与公差

Same M4 body, bosses, split outside J1, finish and pose. Only the Back cut and an internal Deck land change. Original M4 solid at Y24, X30.22 / 30.50 / 30.57 had 0.4694 / 0.3188 / 0.2765 of roof. The cut is 10.10 wide, Y18.95–29.05. Zero remaining material above Z3.255 within the cut. Deck owns the top at Z5.76. Wall at Y24 Z6.2 is 1.20 thick. Existing Back wall at Y18.75 is only 0.35 at Z1 and 0.39 at Z3.255, near one extrusion. Inspect the cheek for continuity and strength. No global minimum thickness or mould qualification claimed.

- [Slice audit](review/toolpath.json) counts bridge paths even below J1. The Back bridge is at bed Z5.1 and Deck bridges at 7.4 and 8.3. The former roof would have been at bed Z15.43–15.90. No support paths found in the sampled opening above bed 11.8. The rest of the shell still uses support. [STL/3MF checks](review/mesh.json) compare five vertical intercepts per half against the B-rep, maximum deviation under 0.002 mm.
- J1 [USB4105-GF-A-120](https://gct.co/connector/usb4105) model is an engineering adaptation of the KiCad USB4105 family. The assembly STEP extends four 0.95 mm stakes to the 1.20 option. Same housing and position. The hidden stake ends in the older GLB and PCB library remain at 0.95. Confirm the full variant against an exact supplier revision and samples. No solder, spring travel or contact-force validation.
- [Sweep](review/fit.json) gives overlap mm³ for Back and Deck by width, height, symmetric extra margin per side, and shoulder X. Analytical gauges only, no plug proxies in the assembly. Straight ±X on axis Y24 Z3.255. The two orientations of a symmetric rectangle coincide. Mouth X30, outer land X30.58. A shoulder at X31 has 0.42 nominal axial margin. Widths × heights 10×5.6, 12.35×6.5, 14×7.5 and 15×8 clear at X31 and X30.75, all collide at X30.55. A centered 8.25×2.40 nose clears, +0.25 per side gives trace corner contact and +0.40 interferes. Rounded real plugs may differ. These results exclude universal fit.
- P12 量两种实物数据线的外露长度、肩宽、肩高和护套偏心。以裸板插到底位置为基准，合盖后两个方向都应达到同一深度，肩部留正间隙，侧载时不能顶壳或带动焊脚。每款每方向至少 50 次，记录力、位移、白化、焊点和插座变形，拆壳复查。未选定实物线及其 STEP，兼容性待定。

## 03　装配顺序与返修

1. Inspect loose parts and clean support away from mating surfaces. Seat the opaque spine and transparent lens from their respective recesses, verify clearance to LEDs. Use no metal or conductive finish near the antenna. Check light separation and daylight contrast only on a later approved fixture.
2. 先用空壳检查接缝。尾线样件按[线表](HARNESS.md)穿入 TrialBoot 的 13 个 Ø2.96 导孔，空腔无孔。板端暂不焊。用软夹具分别承托插芯和外接线，实测内衬，保持插芯不受轴向拉力。装好后止挡入两壳槽。生产结构见 Core，试装时移除 Overmould、Stop 和灌封体后换 TrialBoot，详见[夹具间隙](review/fixture.json)。不能用打印件代替合格插芯保持和应力释放。
3. Lower the board and tail together, J1 into the open slot. Check bottom entry wires and top row separately. Seat rings above the PCB. Fit Deck vertically. Verify zero spring-back, uniform seam, free J1 and no trapped insulation. Inspect D8 and antenna clearance. [57 maximum envelopes](review/limits.json) at PCB top Z1.76 leave 0.747 minimum at D8. No allowance inferred for warpage or solder.
4. 四颗 M2，头 Ø3.72 × 1.65，头下 11.50，导孔 Ø1.70，名义啮合 4.64，盲孔深 5.65。试件上确认螺纹成形、实际长度、残余孔深和扭矩窗口，未确认先手合壳，不得硬拧。按对角顺序分次就位。拆卸逆序，先断开外线，托住尾线，取盖和环后整板抬起，不能扳插座。十次拆装检查滑牙、垫片和接缝。样线先在独立夹具验证 10 N、60 秒位移小于 0.5 mm 的试验目标，再评估正式拉脱与弯折。不可把力施加在焊盘上。

[Full evidence boundaries](VALIDATION.md) · [Current blockers](BLOCKERS.md)
