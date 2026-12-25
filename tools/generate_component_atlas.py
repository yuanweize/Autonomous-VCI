#!/usr/bin/env python3
"""Build the r19 component reference from checked-in board/DFM inputs.

Run python3 tools/generate_component_atlas.py --check for reproducibility.
For an independent KiCad cross-check, use KiCad's Python interpreter
(e.g. /usr/bin/python3 on Debian) and add --verify-pcb.
"""
# Refer to repository LICENSE.md and REUSE.toml for license scope.
from __future__ import annotations

import argparse
import collections
import csv
import hashlib
import io
import json
import re
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / "docs/reference"
BASE = ROOT / "integration/candidates/I4-E5-M4"
BOARD = BASE / "integration/board"
DFM = BASE / "DFM/assembly"
SOURCE = "../../integration/candidates/I4-E5-M4/"
PCB_SHA = "bfe6cb254f51b77f799079a970da4653c1c5bde7725cd220cd322ca711eafb30"
SCH_SHA = "0e03d7aadbacbc8c8a547843b9c94f9e2d25737e936d8f4db50bd684f787d439"
SECTIONS = (
    ("controller", "1. Controller and reset", "1. 主控与复位",
     "The controller uses the VDD33 logic rail. C1/C2 serve different decoupling roles; R1/C3 bias and filter EN. The schematic names the wires, not the firmware pin policy.",
     "主控使用 VDD33 逻辑电源。C1/C2 承担不同的去耦作用；R1/C3 对 EN 偏置和滤波。原理图给出连接关系，而固件另行规定引脚使用策略。"),
    ("vehicle-power", "2. Vehicle power and input sensing", "2. 车端电源与输入采样",
     "F1, D1 and D2 provide the protected input network for U7; the switching stage produces CAR5. Its feedback, timing and ripple network determine the design behavior. F2 is in the return path, not a bypass around USB isolation.",
     "F1、D1、D2 构成 U7 前级输入保护网络；开关降压级生成 CAR5。反馈、时序及纹波网络共同决定设计行为。F2 位于返回路径，不是绕过 USB 隔离的连接。"),
    ("usb-host", "3. Host USB-C and eFuse", "3. 主机 USB-C 与电子保险丝",
     "J1 exposes USB 2.0 data and power. R2/R3 identify a sink on the two CC pins. D20/D21 protect the two high-speed signal lines. U11 protects the input power domain before it feeds VBUS_P.",
     "J1 提供 USB 2.0 数据与电源；R2/R3 分别用于两个 CC 引脚的受电端识别；D20/D21 保护高速差分信号线；U11 在 VBUS_P 前对输入供电进行保护。"),
    ("usb-isolation", "4. Functional USB isolation", "4. USB 功能隔离",
     "U13 carries USB data across the intended functional isolation boundary; U14 provides isolated backup power. GND_USB and GND are different domains. A component isolation rating is not a board-level safety certification.",
     "U13 跨越预期功能隔离边界传递 USB 数据；U14 提供隔离备用电源。GND_USB 与 GND 是不同的电气域。器件隔离耐压不能被视为本板安全认证。"),
    ("power-mux", "5. Power-path selection", "5. 电源路径选择",
     "U12 combines CAR5 and USB_ISO into SYSIN using its configured priority, current-limit and soft-start network. The existing power budget and switchover records are calculations/simulations, not measured switching performance.",
     "U12 根据已配置的优先级、限流及软启动网络选择 CAR5 或 USB_ISO 输出 SYSIN。现有功耗预算与切换记录是计算／模拟结果，不是实物测量。"),
    ("vdd33", "6. 3.3 V logic supply", "6. 3.3 V 逻辑电源",
     "U8 converts SYSIN to VDD33 through L2. Feedback resistors and input/output capacitors serve distinct functions. The output set-point does not establish a guaranteed measured rail.",
     "U8 经 L2 将 SYSIN 降压至 VDD33。反馈电阻与输入／输出电容各有不同用途。设计设定值并不等于已验证的实测电压。"),
    ("can", "7. Dual CAN FD physical layers", "7. 双路 CAN FD 物理层",
     "U2/U3 handle vehicle-side differential buses; U4 and the bias resistors support the designed transmit inhibit and standby defaults. D5/D6 protect their differential pairs. These are hardware design features, not validated vehicle compatibility.",
     "U2/U3 负责车侧差分总线；U4 与偏置电阻支持设计中的发送禁止及待机默认状态。D5/D6 对差分线进行保护。以上是硬件设计功能，不代表已验证车辆兼容性。"),
    ("kline", "8. K-line physical layer", "8. K-line 物理层",
     "U5 is the physical-layer transceiver. U9 and the surrounding bias network implement the intended gating. The K_VS diode network and bypass capacitor are separate from the MCU logic supply; the retained fault analysis describes its limits.",
     "U5 是物理层收发器。U9 与周边偏置网络实现预期的门控。K_VS 二极管通路和旁路电容独立于主控逻辑供电；相关限制参见已保留的故障分析。"),
    ("ethernet", "9. Ethernet physical layer", "9. 以太网物理层",
     "U6 joins MCU RMII to analog PHY pairs, T1 couples the line-side pairs, and C90–C93 provide series AC coupling. Y1 and its load capacitors establish the PHY reference. Strap and bias networks define the circuit's intended operating conditions.",
     "U6 在主控 RMII 与 PHY 模拟差分线之间转换，T1 耦合线侧差分线，C90–C93 为串联交流耦合。Y1 与负载电容提供 PHY 晶体参考；配置和偏置网络确定预期工作条件。"),
    ("supervision", "10. External supervision", "10. 外部监督"),
    ("indicators", "11. Visual indicators", "11. 状态指示"),
    ("monitoring", "12. Input identification and monitored auxiliary branch", "12. 输入识别与监测辅助支路",
     "The identification divider and monitored auxiliary branch are hardware circuits, not permission to drive a vehicle or proof of a supported adapter. The reviewed fault conditions and policy limits are retained in the validation record.",
     "识别分压与监测辅助支路属于硬件电路，不构成驾驶车辆或开启外部输出的授权，也不证明某适配器受支持。审查中的故障条件与策略限制见验证记录。"),
    ("harness", "13. Fixed-tail landing pattern", "13. 固定尾线焊孔",
     "The board retains 16 landing positions, but the bound 13-core tail intentionally leaves positions 4, 9 and 15 empty. These design nets do not define a universal vehicle DLC pinout. Use the actual authorized adapter documentation for the specific fit.",
     "PCB 保留 16 个焊接位置，但绑定的 13 芯固定尾线明确不装编号 4、9、15 的导线。表中的设计网络名称不是通用车辆 DLC 定义；具体适配以经授权的实际线束资料为准。"),
    ("mechanical", "14. Mechanical features", "14. 机械结构位置"),
    ("testpoints", "15. Probe/test lands", "15. 测试焊盘",
     "These are named PCB probe lands, not connectors or authorization for flashing. TP5 is board GND, not the separate GND_USB domain.",
     "这些是 PCB 上命名的探针焊盘，不是外部接插件，也不是刷写授权。TP5 为板侧 GND，而非独立 GND_USB 域。"),
)
DATASHEETS = (
    ("U1", "Espressif ESP32-S31-WROOM-3 / WROOM-3U", "https://documentation.espressif.com/esp32-s31-wroom-3_wroom-3u_datasheet_en.pdf"),
    ("U2, U3", "TI TCAN1044A-Q1 / TCAN1044AV-Q1", "https://www.ti.com/product/TCAN1044A-Q1"),
    ("U4, U9", "TI SN74LVC2G32-Q1", "https://www.ti.com/product/SN74LVC2G32-Q1"),
    ("U5", "STMicroelectronics L9637", "https://www.st.com/en/automotive-analog-and-power/l9637.html"),
    ("U6", "Microchip LAN8742A/LAN8742Ai", "https://www.microchip.com/en-us/product/LAN8742A"),
    ("U7 (CAD)", "TI LM5164-Q1", "https://www.ti.com/product/LM5164-Q1"),
    ("U7 (r19-b BOM)", "TI LM5164DDAR", "https://www.ti.com/product/LM5164/part-details/LM5164DDAR"),
    ("U8", "TI TPS62160", "https://www.ti.com/product/TPS62160"),
    ("U10", "TI TPS3430-Q1", "https://www.ti.com/product/TPS3430-Q1"),
    ("U11", "TI TPS25200", "https://www.ti.com/product/TPS25200"),
    ("U12", "TI TPS2121", "https://www.ti.com/product/TPS2121"),
    ("U13", "TI ISOUSB211DPR", "https://www.ti.com/product/ISOUSB211/part-details/ISOUSB211DPR"),
    ("U14", "TI UCC33420-Q1", "https://www.ti.com/product/UCC33420-Q1"),
    ("D5–D8", "TI ESD2CANFD24-Q1", "https://www.ti.com/product/ESD2CANFD24-Q1"),
    ("D20–D21", "Nexperia PESD5V0U1UL", "https://www.nexperia.com/product/PESD5V0U1UL"),
    ("J1", "GCT USB4105", "https://gct.co/connector/usb4105"),
    ("T1", "Bourns PT61017PEL", "https://www.bourns.com/docs/Product-Datasheets/pt61017pel.pdf"),
    ("L1", "Coilcraft XAL7050-473MEC", "https://www.coilcraft.com/en-us/products/power/shielded-inductors/molded-inductor/xal/xal7050/xal7050-473/"),
    ("F2", "Bourns MF-MSMF", "https://bourns.com/docs/product-datasheets/mf-msmf.pdf"),
    ("L2 (r19-b BOM)", "Bourns SRN4018TA", "https://www.bourns.com/docs/product-datasheets/srn4018ta.pdf"),
    ("Y1 (r19-b BOM family)", "NDK NX3225SA Standard", "https://www.ndk.com/en/products/lineup/crystal-unit/NX3225SA-standard.html"),
)

def read_rows(path, delimiter=","):
    with path.open(encoding="utf-8-sig", newline="") as file:
        return list(csv.DictReader(file, delimiter=delimiter))


def sha256(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def keyed(rows, key):
    result = {r[key]: r for r in rows}
    assert len(result) == len(rows), f"Duplicate {key}"
    return result


def normalized(net):
    if net.startswith("/"):
        return net[1:]
    return "NC" if net.startswith("unconnected-") else net


def natural(s):
    m = re.fullmatch(r"([A-Z]+)(\d+)", s)
    assert m, s
    return m.group(1), int(m.group(2))


def verify_pcb(design, pads):
    import pcbnew
    board = pcbnew.LoadBoard(str(BOARD / "i4.kicad_pcb"))
    footprints = {f.GetReference(): f for f in board.GetFootprints()}
    assert len(footprints) == len(list(board.GetFootprints())) == len(design) == 184
    assert set(footprints) == set(design)
    actual = collections.Counter()
    all_pads = unnamed = 0
    for ref, footprint in footprints.items():
        src = design[ref]
        assert footprint.GetValue() == src["value"]
        assert footprint.GetFPIDAsString() == src["footprint"]
        pos = footprint.GetPosition()
        assert abs(pcbnew.ToMM(pos.x) - (100 + float(src["x"]))) < 0.000002
        assert abs(pcbnew.ToMM(pos.y) - (100 - float(src["y"]))) < 0.000002
        assert abs((footprint.GetOrientationDegrees() - float(src["angle"]) + 180) % 360 - 180) < 0.000002
        for pad in footprint.Pads():
            all_pads += 1
            if pad.GetNumber():
                actual[ref, pad.GetNumber(), normalized(pad.GetNetname())] += 1
            else:
                unnamed += 1
    expected = collections.Counter((p["ref"], p["number"], p["net"]) for p in pads)
    assert actual == expected, (actual - expected, expected - actual)
    assert (all_pads, unnamed, sum(actual.values())) == (638, 26, 612)
    print(f"KiCad {pcbnew.Version()}: 184 refs; value, footprint, position, angle parity; 612 named + 26 unnamed physical pads.")


def build_data(verify=False):
    binding = json.loads((BASE / "release/BINDING.json").read_text())
    assert binding["fab_revision"]["id"] == "r19"
    assert binding["fab_revision"]["pcb_sha256"] == sha256(BOARD / "i4.kicad_pcb") == PCB_SHA
    assert binding["schematic_sha256"] == sha256(BOARD / "i4.kicad_sch") == SCH_SHA
    design = keyed(read_rows(BOARD / "bom.csv"), "ref")
    assembly = keyed(read_rows(DFM / "BOM-E5.csv"), "ref")
    fit = {}
    for g in read_rows(DFM / "JLC-BOM-r19-b.csv"):
        for ref in g["Designator"].split(","):
            assert ref not in fit, ref
            fit[ref] = g
    cpl = keyed(read_rows(DFM / "JLC-CPL.csv"), "Designator")
    harness = keyed(read_rows(BASE / "DFM/harness/loom-e5.csv"), "pcb")
    roles = {}
    for g in read_rows(OUT / "component-roles.tsv", "\t"):
        for ref in g["refs"].split(","):
            assert ref not in roles, ref
            roles[ref] = g
    pads = read_rows(BOARD / "pads.csv")
    by_ref = collections.defaultdict(list)
    for p in pads:
        assert p["ref"] in design
        by_ref[p["ref"]].append(p)
    assert set(design) == set(assembly) == set(roles), "Missing reference records"
    assert set(fit) == set(cpl) == {ref for ref, r in assembly.items() if r["state"] == "FIT"}
    assert set(harness) == {ref for ref, r in assembly.items() if r["state"] == "LOOM"}
    assert len(design) == 184 and len(pads) == 612
    assert collections.Counter(r["state"] for r in assembly.values()) == {"FIT":154, "LOOM":16, "FEATURE":13, "DNP":1}
    assert collections.Counter(r["Supply"] for r in fit.values()) == {"JLC_BASIC":90, "JLC_EXT":59, "CONSIGN":5}
    assert {r for r,g in harness.items() if g["tail_e5"] == "NO"} == {"J104","J109","J115"}
    assert sum(p["net"] == "NC" for p in pads) == 47
    if verify:
        verify_pcb(design, pads)
    rows = []
    section_ids = [s[0] for s in SECTIONS]
    for ref in sorted(design, key=lambda r: (section_ids.index(roles[r]["subsystem"]), natural(r))):
        d, a, g = design[ref], assembly[ref], fit.get(ref, {})
        assert d["value"] == a["value"]
        assert d["footprint"].split(":")[-1] == a["footprint"]
        if g:
            assert g["Comment"] == a["mpn"], ref
            assert g["Footprint"] == a["footprint"], ref
        role = roles[ref]
        named = by_ref[ref]
        counts = collections.Counter((p["number"],p["signal"],p["net"]) for p in named)
        pin_map = "; ".join(f"{n}({s})={v}" + (f" x{c}" if c > 1 else "") for (n,s,v),c in counts.items())
        rows.append({
            "reference":ref, "subsystem":role["subsystem"], "role_en":role["role_en"], "role_zh":role["role_zh"],
            "value":d["value"], "footprint":d["footprint"], "assembly_state":a["state"],
            "tail_conductor":harness.get(ref,{}).get("tail_e5",""), "manufacturer":a["manufacturer"],
            "mpn_r19_b":g.get("Comment",""), "lcsc_r19_b":g.get("LCSC Part #",""), "supply_r19_b":g.get("Supply",""),
            "x_mm_kicad":f'{100+float(d["x"]):.5f}', "y_mm_kicad":f'{100-float(d["y"]):.5f}', "angle_deg_kicad":d["angle"],
            "named_pad_records":len(named), "nc_pad_records":sum(p["net"]=="NC" for p in named),
            "nets":"; ".join(sorted(set(p["net"] for p in named))), "pin_signal_net":pin_map,
        })
    return rows


def make_csv(rows):
    out = io.StringIO(newline="")
    writer = csv.DictWriter(out, list(rows[0]), lineterminator="\n")
    writer.writeheader()
    writer.writerows(rows)
    return out.getvalue()


def esc(s):
    return str(s).replace("|","\\|").replace("\n"," ")


def make_markdown(rows, zh=False):
    lines = ["# " + ("器件参考图谱 · I4-E5 r19" if zh else "Component atlas · I4-E5 r19"), "",
             "[English](COMPONENT-ATLAS.md) · [简体中文](COMPONENT-ATLAS.zh-CN.md) · [CSV](component-atlas.csv)", ""]
    if zh:
        lines += [
            "本页以冻结的公开 r19 CAD（电气基线 r18）为依据，从功能区查找全部 PCB 位号。**184 个位号**均逐一列出；这不等于 184 个贴装元件。元件用途由原理图连接与器件类型解读，供设计审查和学习参考，不代表实物已经验证。供货状态只是 r19-b BOM 的采购分类，不是实时库存或厂方承诺。",
            "", "![真实 r19 板面 CAD 渲染](../media/r19-hero-front.jpg)", "",
            "> 使用方式：找到位号 → 确认该行装配状态、料号与用途 → 在 CSV 查看准确封装、中心坐标及每个命名焊盘／信号／网络 → 打开对应 KiCad 原理图和 PCB 交叉定位。电气事实以冻结源文件为准，而不是本页对设计作用的解释。", "",
            "| 分类 | 数量 | 含义 |", "|---|---:|---|",
            "| FIT | 154 | 计划贴装；包含 5 个客供位号 |",
            "| LOOM | 16 | 裸板尾线焊孔；实际设计绑定 13 芯，4、9、15 不装线 |",
            "| FEATURE | 13 | PCB 自身结构：4 个安装孔、9 个探针测试焊盘 |",
            "| DNP | 1 | R5 不装；CHASSIS 与 GND 不通过此位置短接 |", "",
            "最新 r19-b 贴装分类：90 个 JLC_BASIC、59 个 JLC_EXT、5 个 CONSIGN，合计 154。客供位号为 U1、L1、U10、U13、U14。旧 BOM-E5.csv 中的供货分类不应替代 r19-b 分组采购表。", "",
            "机器数据包含 612 个命名焊盘记录的逐位号映射，其中 565 个非 NC、47 个 NC（重复焊盘编号按物理焊盘次数记录）。直接读取 KiCad 10.0.8 PCB，另有 26 个无编号结构／钢网焊盘，总计 638 个物理 pad 对象。638 不是引脚数，也不是装配数。NC 表示工程中该焊盘未连接。", "",
        ]
    else:
        lines += [
            "This atlas covers **all 184 PCB references** in the frozen public r19 CAD (electrical baseline r18). A designator is not necessarily a placed part. Functional descriptions are engineering interpretations of the recorded circuit and component class, not claims of measured operation. Procurement classes describe the r19-b BOM, not real-time stock or a factory commitment.",
            "", "![Actual r19 populated PCB CAD rendering](../media/r19-hero-front.jpg)", "",
            "> Start with a reference → check its assembly state, specified part and design role → use the CSV for the exact footprint, center coordinates, named pad/signal/net mapping → cross-probe the native schematic and PCB. The frozen design takes precedence over this interpretive reference.", "",
            "| Class | Count | Meaning |", "|---|---:|---|",
            "| FIT | 154 | Intended component placement; includes 5 consigned references |",
            "| LOOM | 16 | Bare-board tail-wire land positions; bound 13-core tail leaves positions 4, 9 and 15 empty |",
            "| FEATURE | 13 | Board features: 4 mounting holes and 9 probe lands |",
            "| DNP | 1 | R5 deliberately unpopulated, so this footprint does not connect CHASSIS to GND |", "",
            "The latest r19-b procurement groups contain 90 JLC_BASIC, 59 JLC_EXT and 5 CONSIGN references (154 total). Consigned references are U1, L1, U10, U13 and U14. The older BOM-E5.csv sourcing status must not replace the grouped r19-b procurement inputs.", "",
            "The machine data carries all 612 named pad records, 565 non-NC and 47 NC. Physical lands sharing a pad number are counted rather than silently discarded. KiCad 10.0.8 independently reads 26 additional unnamed mechanical/paste pads, for 638 pad objects. This is not a pin count or placement count. NC means the pad is unconnected in the recorded design.", "",
        ]
    lines += [
        "### " + ("CAD 标称值与采购料号" if zh else "CAD value versus procured MPN"), "",
        ("表格分别列出原理图／板上的标称值与当前 r19-b 指定采购料号，二者可能不同。特别需要审查：" if zh else "The value field and the currently specified r19-b procurement MPN are separate facts. Notable items to review:"), "",
        ("- U7：CAD 为 LM5164QDDARQ1；r19-b BOM 为 LM5164DDAR。TI 将 LM5164 列为 Catalog 产品、LM5164-Q1 列为 Automotive 产品。不得将 Q1 资质自动归于 BOM 产品。" if zh else "- U7: CAD value LM5164QDDARQ1; r19-b MPN LM5164DDAR. TI lists LM5164 as Catalog and LM5164-Q1 as Automotive; do not transfer the Q1 qualification to the BOM part."),
        ("- Y1：CAD 为 Abracon ABM8-25.000MHZ-10-D1G-T；r19-b BOM 指定 NDK NX3225SA-25MHz-STD-CSR-6。晶体并非只按频率互换，须审查准确负载电容、ESR、容差与封装。" if zh else "- Y1: CAD value Abracon ABM8-25.000MHZ-10-D1G-T; r19-b specifies NDK NX3225SA-25MHz-STD-CSR-6. A crystal cannot be substituted on frequency alone; review load capacitance, ESR, tolerance and footprint."),
        ("- L2：CAD 为 SRN4018-2R2M；r19-b BOM 为 SRN4018TA-2R2M。须审查确切系列及电流、温升、尺寸条件。" if zh else "- L2: CAD value SRN4018-2R2M; r19-b MPN SRN4018TA-2R2M. Review the exact series, current ratings, thermal behavior and dimensions."),
        ("- 这不是更新采购表或放行打样的指令。所有替代差异、实物装配及验收仍需按既有 HOLD 门槛审核。" if zh else "- This reference neither changes the BOM nor authorizes fabrication. Review differences, physical assembly and acceptance under the existing HOLD gates."), "",
    ]
    for section in SECTIONS:
        section_id, title_en, title_zh, *body = section
        lines += ["## " + (title_zh if zh else title_en), ""]
        if body:
            lines += [body[1] if zh else body[0], ""]
        elif section_id == "supervision":
            lines += ["看门狗与默认状态网络用于设计监督；不能因存在看门狗就宣称整机具备已验证的功能安全等级。" if zh else "The watchdog and default-state network support the design supervision strategy, not an independently established system safety rating.", ""]
        elif section_id == "indicators":
            lines += ["指示灯可用于观察预期电源或主控状态，但点亮不等于验证所有接口。" if zh else "An indicator can represent intended rail or controller status; illumination alone cannot establish that the board or all interfaces work.", ""]
        lines += [("| 位号 | 标称值 / MPN | 状态 | 用途 | 连接网络 |" if zh else "| Reference | Value / specified MPN | State | Design role | Connected nets |"), "|---|---|---|---|---|"]
        for r in rows:
            if r["subsystem"] != section_id:
                continue
            mpn = r["mpn_r19_b"]
            val = r["value"] + (f" / `{mpn}`" if mpn and mpn != r["value"] else "")
            state = r["assembly_state"]
            if r["tail_conductor"]:
                state += (" · 已规划导线" if zh else " · tail wire") if r["tail_conductor"]=="YES" else (" · 空位" if zh else " · empty")
            elif r["supply_r19_b"]=="CONSIGN":
                state+=" · CONSIGN"
            role = r["role_zh" if zh else "role_en"]
            nets = r["nets"] or "—"
            lines.append("| " + " | ".join(esc(t) for t in (f"`{r['reference']}`",val,state,role,nets)) + " |")
        lines.append("")
    lines += ["## " + ("关键器件厂商资料" if zh else "Primary component documentation"), ""]
    lines += [
        "查阅以下厂家数据手册核对功能、引脚、额定值和具体订货后缀；不应把单个器件的额定值推广成整机额定值。"
        if zh else "Use the manufacturer documents to verify functions, pin definitions, ratings and ordering suffixes. Component characteristics are not system ratings.", "",
        ("| 位号 | 原厂资料 |" if zh else "| References | Manufacturer documentation |"), "|---|---|",
        *[f"| {refs} | [{name}]({url}) |" for refs,name,url in DATASHEETS], "",
        "## " + ("源文件与复现" if zh else "Sources and reproducibility"), "",
    ]
    for name,file in [
        ("PCB / frozen electrical layout", "integration/board/i4.kicad_pcb"),
        ("KiCad schematic", "integration/board/i4.kicad_sch"),
        ("PCB design BOM", "integration/board/bom.csv"),
        ("Named pad map", "integration/board/pads.csv"),
        ("Assembly states and manufacturer data", "DFM/assembly/BOM-E5.csv"),
        ("Current r19-b grouped procurement list", "DFM/assembly/JLC-BOM-r19-b.csv"),
        ("Placement list", "DFM/assembly/JLC-CPL.csv"),
        ("Harness bound mapping", "DFM/harness/loom-e5.csv"),
        ("Frozen release binding", "release/BINDING.json"),
    ]:
        lines.append(f"- [{name}]({SOURCE}{file})")
    lines += [
        "- " + ("[设计版图定位](BOARD-MAP.md) · [引脚与网络参考](PIN-NET-REFERENCE.md) · [验证状态](../VALIDATION.md)" if zh else "[Board locator](BOARD-MAP.md) · [Pin and net reference](PIN-NET-REFERENCE.md) · [Validation state](../VALIDATION.md)"),
        "", "PCB SHA-256: `"+PCB_SHA+"`  ","Schematic SHA-256: `"+SCH_SHA+"`", "",
        "~~~bash", "python3 tools/generate_component_atlas.py --check", "# KiCad Python / pcbnew available:", "/usr/bin/python3 tools/generate_component_atlas.py --check --verify-pcb", "~~~", "",
        "CSV 坐标为 KiCad 绝对坐标（mm），x = 100 + 设计 BOM x，y = 100 − 设计 BOM y；角度取 KiCad 值。此关系与所有 184 个 PCB 封装的实际位置核对。"
        if zh else "CSV positions use absolute KiCad mm: x = 100 + design BOM x, y = 100 − design BOM y. Rotation is the KiCad angle; all 184 footprints were independently checked against those coordinates.", "",
        "工程解释来自 [component-roles.tsv](component-roles.tsv)；此文件按每个实际位号给出审阅过的功能描述，生成器严格校验全覆盖。修改设计时应同步审查解释，而不仅仅重新生成表格。"
        if zh else "Engineering interpretations live in [component-roles.tsv](component-roles.tsv). The generator requires one description per real reference. Review the interpretation when the circuit changes, rather than only regenerating the table.", "",
    ]
    return "\n".join(lines)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--check", action="store_true", help="Compare generated bytes without writing")
    parser.add_argument("--verify-pcb", action="store_true", help="Independently read PCB with pcbnew")
    args = parser.parse_args()
    rows = build_data(args.verify_pcb)
    outputs = {
        "component-atlas.csv": make_csv(rows),
        "COMPONENT-ATLAS.md": make_markdown(rows),
        "COMPONENT-ATLAS.zh-CN.md": make_markdown(rows, True),
    }
    for name, result in outputs.items():
        p = OUT / name
        raw = result.encode("utf-8")
        if args.check:
            assert p.read_bytes() == raw, f"Generated file differs: {p.relative_to(ROOT)}"
        else:
            p.write_bytes(raw)
    print("Atlas: 184 designators / 154 FIT / 16 LOOM (13 populated conductors) / 13 FEATURE / 1 DNP; 612 named pad records.")


if __name__ == "__main__":
    main()
