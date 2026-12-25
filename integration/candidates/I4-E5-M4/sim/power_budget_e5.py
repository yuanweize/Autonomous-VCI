#!/usr/bin/env python3
"""E5 r18 supply budget per operating mode. CALCULATION ONLY (data-sheet numbers; no measurement).
  python3 -B sim/power_budget_e5.py   (candidate root) -> evidence/power-budget-e5.txt
Limits: UCC33420 (U14) 300 mA at 5.0 V for TA 25-85 C, 1.0 W at 105 C (SLUSF93E 6.3); host port 500 mA (USB 2.0
high-power); U11 TPS25200 current limit 590-710 mA with R116 150k (SLVSCX1 table); LM5164 1 A.
Every load figure carries its source; ASSUMED marks figures without a data-sheet value for this exact condition."""
from pathlib import Path
HERE = Path(__file__).resolve().parents[1]
V33, V5 = 3.328, 5.0           # VDD33 with R80 316k (r17); USB_ISO / CAR5 nominal
ETA_BUCK = (0.85, 0.80)        # TPS62160 at 0.1-0.5 A from 5 V (SLVSAM2 fig.: ~85-90 %); max column uses 80 % (ASSUMED margin)
ETA_ISO = 0.59                 # UCC33420 EFF typ at 300 mA (SLUSF93E 6.9); used for both columns (no min published)
L = {  # name: (typ mA, max mA, rail, source)
 's31_hs_usb':   (150, 175, 'VDD33', 'S31 WROOM-3 t6-8 320 MHz CoreMark+periph 152 mA; +USB OTG PHY ASSUMED 0/23 mA'),
 's31_wifi15':   (285, 300, 'VDD33', 'S31 WROOM-3 t6-4: 11n MCS7 17 dBm 295 mA, 11ax 14 dBm 270 mA (100 % TX); 15 dBm cap'),
 's31_wifi20':   (375, 375, 'VDD33', 'S31 WROOM-3 t6-4: 11b 20 dBm 375 mA (100 % TX)'),
 's31_wifi10':   (230, 250, 'VDD33', 'no Wi-Fi 10 dBm row in S31 t6-4; BLE 10 dBm 230 mA (t6-5) used, +20 mA ASSUMED'),
 's31_idle':     (75, 100, 'VDD33', 'S31 WROOM-3 t6-8 320 MHz WAITI, peripherals on 75 mA'),
 'iso2_hs':      (95.5, 109.5, 'VDD33', 'ISOUSB211 5.9: side 2 IV3P3 10.5/13.5 + IVCC 85/96 mA (HS active)'),
 'iso2_idle':    (6.6, 9.4, 'VDD33', 'ISOUSB211 5.9: side 2 not attached 6.2/8.9 + IVCC 0.4/0.55 mA'),
 'iso1_hs':      (96.0, 109.5, 'VBUS', 'ISOUSB211 5.9: side 1 IVBUS 11.0/13.5 + IVCC 85/96 mA (HS active)'),
 'iso1_idle':    (6.6, 9.1, 'VBUS', 'ISOUSB211 5.9: side 1 not attached 6.2/8.5 + IVCC 0.4/0.55 mA'),
 'phy_active':   (45, 60, 'VDD33', 'LAN8742A 100BASE-TX active (ASSUMED from Microchip family figures; bench item)'),
 'phy_reset':    (5, 10, 'VDD33', 'LAN8742A held in reset (ASSUMED; bench item)'),
 'misc33':       (4, 6, 'VDD33', 'D11/D12 LEDs ~1.2 mA each, pull-ups, U4/U9/U10, L9637 VCC (estimate)'),
 'can_rx':       (20, 30, 'CAR5', 'TCAN1044A x2 recessive ICC (SLLSFF7: <= 10..15 mA each, normal mode receive)'),
 'car5_misc':    (2, 3, 'CAR5', 'D10 LED via R90 2k2 ~1.3 mA, dividers'),
}
def rail(names, col):
    out = {'VDD33': 0.0, 'CAR5': 0.0, 'VBUS': 0.0}
    for n in names: out[L[n][2]] += L[n][col]
    return out
MODES = [  # name, loads, source, allowed by policy
 ('M1 USB only, link B (HS) configured, Wi-Fi off, PHY in reset', ['s31_hs_usb', 'iso2_hs', 'iso1_hs', 'phy_reset', 'misc33'], 'USB', True),
 ('M2 USB charger only, link A SoftAP 15 dBm (100 % TX), USB not configured', ['s31_wifi15', 'iso2_idle', 'iso1_idle', 'phy_reset', 'misc33'], 'USB', True),
 ('M3 vehicle + USB link B configured, PHY active, CAN RX; crank switchover onto U14', ['s31_hs_usb', 'iso2_hs', 'iso1_hs', 'phy_active', 'misc33'], 'USB', 'transient'),
 ('X3 BEFORE r18 POLICY: vehicle + USB charger, SoftAP 15 dBm, PHY active, crank switchover', ['s31_wifi15', 'iso2_idle', 'iso1_idle', 'phy_active', 'misc33'], 'USB', False),
 ('M4 vehicle + USB charger, SoftAP (policy: 10 dBm with PHY active), crank switchover onto U14', ['s31_wifi10', 'iso2_idle', 'iso1_idle', 'phy_active', 'misc33'], 'USB', True),
 ('M5 vehicle only, SoftAP 20 dBm, PHY active, CAN RX (LM5164)', ['s31_wifi20', 'iso2_idle', 'phy_active', 'misc33', 'can_rx', 'car5_misc'], 'CAR5', True),
 ('X1 NOT ALLOWED: USB only, link B HS + SoftAP 15 dBm (policy turns SoftAP off)', ['s31_wifi15', 'iso2_hs', 'iso1_hs', 'phy_reset', 'misc33'], 'USB', False),
 ('X2 NOT ALLOWED: USB only, SoftAP 20 dBm (compile-time PHY cap 15 dBm)', ['s31_wifi20', 'iso2_idle', 'iso1_idle', 'phy_reset', 'misc33'], 'USB', False),
]
lines = ['CALCULATION ONLY (data-sheet values, ASSUMED where marked; no measurement). VDD33 3.328 V, 5 V rails.',
         'columns: typ | max   (max = data-sheet max currents, buck 80 %)', '']
fails = 0; reviews = []
for name, loads, src, allowed in MODES:
    lines.append(name)
    for col, tag in ((0, 'typ'), (1, 'max')):
        r = rail(loads, col); eta = ETA_BUCK[col]
        p33 = r['VDD33'] * V33 / 1000; p5_board = p33 / eta + r['CAR5'] * V5 / 1000
        if src == 'USB':
            iso_ma = (p33 / eta) / V5 * 1000            # U14 output current (VDD33 via TPS62160; CAR5 loads are vehicle-only)
            iso_w = iso_ma * V5 / 1000
            host_ma = iso_w / ETA_ISO / V5 * 1000 + r['VBUS']
            ok_iso = iso_ma <= 300; ok_host = host_ma <= 500; ok_lim = host_ma < 590
            lines.append(f'  {tag}: VDD33 {r["VDD33"]:6.1f} mA -> U14 out {iso_ma:5.1f} mA ({iso_w:4.2f} W; limit 300 mA / 1.5 W @85 C, 1.0 W @105 C) '
                         f'{"OK" if ok_iso else "OVER"} | host VBUS {host_ma:5.1f} mA (500 mA {"OK" if ok_host else "OVER"}; U11 limit min 590 mA {"OK" if ok_lim else "TRIPS"})'
                         f'{"" if iso_w <= 1.0 else "  [needs TA <= 85 C]"}')
            if allowed is True and not (ok_iso and ok_lim): fails += 1
            if allowed == 'transient' and not ok_iso: fails += 1
            if allowed == 'transient' and not ok_lim: reviews.append(f'{name} [{tag}]: host {host_ma:.0f} mA vs U11 590 mA min (crank transient)')
        else:
            car5_ma = p5_board / V5 * 1000
            lines.append(f'  {tag}: VDD33 {r["VDD33"]:6.1f} mA, CAR5 total {car5_ma:5.1f} mA (LM5164 1 A {"OK" if car5_ma < 1000 else "OVER"})')
            if allowed and car5_ma >= 1000: fails += 1
    lines.append('')
lines.append('Sources:'); lines += [f'  {k}: {v[3]}' for k, v in L.items()]
lines += [f'REVIEW {r}' for r in reviews]
lines.append(f'{"PASS" if not fails else "FAIL"} every policy-allowed mode within U14 300 mA; steady USB modes below the U11 limit (calculation only)')
lines.append('Note M1 max column: host current can exceed 500 mA (USB 2.0 port limit) while staying below U11 590 mA; use a USB 3.x / Type-C port '
             '(>= 900 mA) for link B, or measure on the bench (ACCEPTANCE P4).')
(HERE / 'evidence/power-budget-e5.txt').write_text('\n'.join(lines) + '\n'); print('\n'.join(lines))
