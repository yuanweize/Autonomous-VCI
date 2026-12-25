#!/usr/bin/env python3
"""Firmware pin maps vs. the E5 board netlist (SOP 6: check firmware against the netlist, not the schematic).

Sources: hostlink/firmware/main/board.h (host-link image), firmware/board_id.h + firmware/passive/main/main.c
(bring-up/probe image), DFM/nets.xml (E5 netlist exported from the frozen schematic),
IDF v6.1.1 soc/esp32s31/include/soc/adc_channel.h (single-ended ADC1 channel k = GPIO42+k).
Both images are gated (E4 only reported the probe, finding F-ADC).
  python3 -I hostlink/tests/pins_check.py
"""
import re, sys, xml.etree.ElementTree as ET
from pathlib import Path

C = Path(__file__).resolve().parents[2]            # integration/candidates/I4-E5-M4
REPO = C.parents[2]
board = (C / "hostlink/firmware/main/board.h").read_text()
probe_h = (C / "firmware/board_id.h").read_text()
probe = (C / "firmware/passive/main/main.c").read_text()
adc_h = (REPO / ".refs/idf/components/soc/esp32s31/include/soc/adc_channel.h").read_text()
tree = ET.parse(C / "DFM/nets.xml")
gpio_net = {}
for net in tree.findall(".//nets/net"):
    for n in net.findall("node"):
        m = re.fullmatch(r"IO(\d+)_\d+", n.get("pinfunction") or "")
        if n.get("ref") == "U1" and m:
            gpio_net[int(m.group(1))] = net.get("name").strip("/")
adc1 = {int(ch): int(g) for ch, g in re.findall(r"#define ADC1_CHANNEL_(\d)_GPIO_NUM\s+(\d+)", adc_h)}
defs = {k: int(v) for k, v in re.findall(r"#define (PIN_\w+|ADC_CH_\w+)\s+(\d+)", board)}
pdefs = {k: int(v) for k, v in re.findall(r"#define (PROBE_\w+)\s+(\d+)", probe_h)}
fail = 0; rows = []
def check(label, ok, text):
    global fail
    fail += not ok; rows.append(f"{'PASS' if ok else 'FAIL'} {label}: {text}")
for k, net in {"PIN_INHIBIT": "INHIBIT", "PIN_K_BLOCK": "K_BLOCK", "PIN_STB_A": "STB_A", "PIN_STB_B": "STB_B",
               "PIN_PHY_RESET_N": "PHY_RESET_N", "PIN_WD_KICK": "WD_KICK", "PIN_LED": "LED",
               "PIN_V1OK": "V1OK", "PIN_PWR_ST": "PWR_ST", "PIN_ACT_EN": "ACT_EN"}.items():
    g = defs.get(k); got = gpio_net.get(g, "unconnected"); check("hostlink", got == net, f"{k}=GPIO{g} -> {got} (want {net})")
for k, net in {"ADC_CH_PROT": "VIN_ADC", "ADC_CH_ID": "ID_ADC", "ADC_CH_ACT": "ACT_ADC"}.items():
    ch = defs.get(k); g = adc1.get(ch); got = gpio_net.get(g, "unconnected")
    check("hostlink", got == net, f"{k}=ADC1_CH{ch}=GPIO{g} -> {got} (want {net})")
# hostlink-0.4.0 vehicle link: CAN, K-Line and RMII pins
for k, net in {"PIN_TWAI0_TX": "TWAI0_TX", "PIN_TWAI0_RX": "TWAI0_RX", "PIN_TWAI1_TX": "TWAI1_TX", "PIN_TWAI1_RX": "TWAI1_RX",
               "PIN_K_TX": "K_TX", "PIN_K_RX": "K_RX", "PIN_RMII_TXD0": "txd0", "PIN_RMII_TXD1": "txd1", "PIN_MDC": "MDC",
               "PIN_MDIO": "MDIO", "PIN_RMII_TX_EN": "tx_en", "PIN_RMII_CLK": "clki", "PIN_RMII_CRS_DV": "crs_dv",
               "PIN_RMII_RXD1": "rxd1", "PIN_RMII_RXD0": "rxd0"}.items():
    g = defs.get(k); got = gpio_net.get(g, "unconnected"); check("vehicle", got == net, f"{k}=GPIO{g} -> {got} (want {net})")
# the far end of each vehicle net is the right device pin
for net, ref, pin in (("TWAI0_TX", "U4", "1"), ("TWAI1_TX", "U4", "5"), ("TWAI0_RX", "U2", "4"), ("TWAI1_RX", "U3", "4"),
                      ("K_TX", "U9", "1"), ("K_RX", "U5", "1"), ("txd0", "U6", "17"), ("txd1", "U6", "18"), ("MDC", "U6", "13"),
                      ("MDIO", "U6", "12"), ("tx_en", "U6", "16"), ("crs_dv", "U6", "11"), ("rxd1", "U6", "7"), ("rxd0", "U6", "8")):
    check("vehicle", any(r == ref and p == pin for r, p, _ in [(n.get("ref"), n.get("pin"), 0) for netn in tree.findall(".//nets/net")
          if netn.get("name").strip("/") == net for n in netn.findall("node")]), f"{net} reaches {ref}.{pin}")
ds = (REPO / ".refs/esp32-s31_datasheet_en.pdf.txt")
if ds.exists():
    t = ds.read_text(errors="ignore")
    check("datasheet", re.search(r"GPIO13\b.*GMAC_RMII_CLK_PAD", t) is not None, "GPIO13 offers GMAC_RMII_CLK (S31 datasheet v0.6/0.7 IO MUX)")
    check("datasheet", all(re.search(rf"\bLP_GPIO{g}\b", t) for g in (defs["PIN_TWAI0_RX"], defs["PIN_TWAI1_RX"])),
          "both CAN RXD pins are LP GPIOs (deep-sleep EXT1 wake)")
else:
    check("datasheet", False, "private datasheet copy .refs/esp32-s31_datasheet_en.pdf.txt missing")
check("hostlink", "ADC_CH_VBUS" not in defs and "VBUS_ADC" not in set(gpio_net.values()), "no VBUS ADC on either side (E5 uses V1OK)")
for k, net in {"PROBE_ADC_PROT": "VIN_ADC", "PROBE_ADC_ID": "ID_ADC", "PROBE_ADC_ACT": "ACT_ADC"}.items():
    ch = pdefs.get(k); g = adc1.get(ch); got = gpio_net.get(g, "unconnected")
    check("probe", got == net, f"{k}=ADC1_CH{ch}=GPIO{g} -> {got} (want {net})")
for k, net in {"PROBE_PIN_V1OK": "V1OK", "PROBE_PIN_PWR_ST": "PWR_ST", "PROBE_PIN_ACT_EN": "ACT_EN"}.items():
    g = pdefs.get(k); got = gpio_net.get(g, "unconnected"); check("probe", got == net, f"{k}=GPIO{g} -> {got} (want {net})")
check("probe", "PROBE_PIN_ACT_EN}" in probe and "pin[i]!=PROBE_PIN_ACT_EN" in probe, "ACT_EN held low in the probe safe list")
check("probe", "adc_channel_t)i" not in probe and "PROBE_ADC_PROT" in probe and "PROBE_ADC_ID" in probe,
      "ADC loop uses the named channels, not 0..2 (F-ADC fixed in the E5 image)")
# USB topology: S31 HS PHY -> U13 side 2 (DD+/DD-); J1 -> U13 side 1 (UD+/UD-); debug on the Serial/JTAG pads.
nets = {net.get("name").strip("/"): [(n.get("ref"), n.get("pin"), n.get("pinfunction")) for n in net.findall("node")]
        for net in tree.findall(".//nets/net")}
def has(net, ref, pin): return any(r == ref and p == pin for r, p, _ in nets.get(net, []))
for net, a, b_ in (("USB_DP", ("U1", "40"), ("U13", "21")), ("USB_DM", ("U1", "41"), ("U13", "22")),
                   ("HUSB_DP", ("J1", "A6"), ("U13", "8")), ("HUSB_DM", ("J1", "A7"), ("U13", "7")),
                   ("V1OK", ("U1", "57"), ("U13", "23")), ("PWR_ST", ("U1", "22"), ("U12", "9")),
                   ("ACT_EN", ("U1", "51"), ("R132", "1")), ("ACT_ADC", ("U1", "55"), ("R135", "2")), ("ACT8", ("J108", "1"), ("R137", "1")),
                   ("USB_SJ_DP", ("U1", "43"), ("TP9", "1")), ("USB_SJ_DN", ("U1", "42"), ("TP8", "1"))):
    check("netlist", has(net, *a) and has(net, *b_), f"{net}: {a[0]}.{a[1]} + {b_[0]}.{b_[1]}")
check("netlist", not any(r == "J1" for r, _, _ in nets.get("USB_DP", []) + nets.get("USB_DM", [])), "J1 is not on the S31 side of the isolator")
main_c = (C / "hostlink/firmware/main/main.c").read_text()
veh_c = (C / "hostlink/firmware/main/vehicle.c").read_text()
check("hostlink", "{PIN_ACT_EN, 0}" in main_c, "ACT_EN is in the boot safe list (driven low before anything else starts)")
check("hostlink", "drive(PIN_ACT_EN, act)" in veh_c and "{PIN_ACT_EN, act}" in veh_c, "ACT_EN driven only from the vl_act interlock result, with readback")
check("hostlink", "if (h->inhibit) drive(PIN_INHIBIT, 1);" in veh_c and "if (!h->inhibit) drive(PIN_INHIBIT, 0);" in veh_c,
      "INHIBIT is set first when going safe and released last when going active")
check("hostlink", "us - s_last_kick_us >= 50000" in veh_c and "ok && !h.inhibit && h.wd_kick" in veh_c,
      "watchdog kicked only with readback OK, INHIBIT low and a TX session (50 ms, U10 window 10.35-92.7 ms)")
for r in rows: print(r)
print(f"{'PASS' if not fail else 'FAIL'} pins_check {len(rows) - fail}/{len(rows)}")
sys.exit(1 if fail else 0)
