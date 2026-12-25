#!/usr/bin/env python3
"""E5 DC fault matrix. SIMULATION ONLY (libngspice behavioural DC operating points).
Reuses the E4 model src/faults-spice.py unchanged (imported) and replaces only what E5 changed, by counted
substitution of its netlist lines:
  G2  host ground reaches only the island GND_USB through J1; the island reaches board GND only through the
      barrier (UCC33420 + ISOUSB211 + 0.6..1.0 mm PCB gap), modelled as 1 Gohm. U11 TPS25200 and its divider move
      to the island; U14 UCC33420 = behavioural 5.0 V isolated source, 59 % efficient, input on VBUS_P (island),
      output USB_ISO (board). ISOUSB211 side 1 = 50 ohm on VBUS_P (HS active ~100 mA), side 2 = 30 ohm on VDD33.
      R102/R103 (VBUS_ADC) are gone.
  S   U12 TPS2121: IN1 CAR5, IN2 USB_ISO; IN1 selected when CAR5 is valid and (USB_ISO invalid or PR1 > CP2 - 20 mV).
  K3  L9637 VS = BAT46 Schottky OR of PROT and K (was R21 0R from PROT); 60 kohm idle VS load (ISOFF 220 uA).
New limits: UCC33420 VINP and ISOUSB211 VBUS1 abs max 6 V; TPS2121 pins 24 V abs max (22 V operating);
K - VS > 0.6 V = VIOLATION (internal diode region), > 0.3 V = REVIEW; barrier current reported.
Cases: all E4 cases (src/faults-spice.py cases()) plus host-to-chassis ground offsets of +-24, +-40, +-60 V.
r13 (2026-12-22): R117 24.3k, R139 270k ST->PR1 feedback (ST high while IN1 selected), and the ISO 13400-3
activation output: D8 ESD2CANFD24, R137 560 ohm 0.5 W + R138 100 ohm, Q30 MMBT5401 high side from PROT, Q31 MMBT3904 driver
from ACT_EN (R132 10k, R133 100k), R130 47k, R131 22k, readback R135/R136 100k/10k -> ACT_ADC. New cases: output
on/off into vehicle loads, pin 8 shorted with the output on (14.4 V and 24 V), pin 8 miswires with the output on,
USB only with the output commanded on. r11 model kept as sim/faults_e5_r11.py.
  python3 -B sim/faults_e5.py     (candidate root)"""
import csv, importlib.util, re, sys, xml.etree.ElementTree as ET
from pathlib import Path
HERE = Path(__file__).resolve().parents[1]
spec = importlib.util.spec_from_file_location('fs', HERE / 'src/faults-spice.py'); fs = importlib.util.module_from_spec(spec); spec.loader.exec_module(fs)
ASSUMPTIONS = fs.ASSUMPTIONS + [
    'E5: barrier 1 Gohm (UCC33420 insulation > 1e12 ohm at 500 V and ISOUSB211 > 1e12 ohm per data sheets; PCB gap 0.6-1.0 mm).',
    'E5: UCC33420 output 5.0 V when VINP > 4.4 V, 59 % efficient (SLUSF93E EFF typ); ISOUSB211 side 1 load 50 ohm, side 2 30 ohm.',
    'E5: BAT46 model is=1e-8 n=1.05 rs=8 bv=100 (0.25 V at 0.1 mA, 0.45 V at 10 mA, matches BAT46W(S) data-sheet typicals).',
    'E5: TPS2121 RON 0.056 ohm; UV 2.6 V; XREF CP2 = VDD33*10k/26.2k; comparator offset 20 mV.',
    'r13: Q30 pnp is=1e-14 bf=120 br=4 vaf=100 rb=10 rc=1 (MMBT5401 class); Q31 npn is=6.7e-15 bf=200 br=4 vaf=74 rb=10 (MMBT3904 class).',
    'r13: ACT_EN = 3.3 V GPIO (follows VDD33, 50 ohm) when commanded on, else 0 V; vehicle pin-8 input modelled as a resistor to chassis.',
    'r13: limits: R137 ERJ-P06 0.5 W, R138 0805 0.125 W, SOT-23 0.25 W continuous; 24 V jump + short and miswire + enabled are double faults -> REVIEW (firmware interlock).',
]
def nets_check(xml):
    nets = {j.get('ref') + '.' + j.get('pin'): n.get('name').strip('/') for n in ET.parse(xml).findall('.//nets/net') for j in n.findall('node')}
    expect = {'F1.1': 'BAT', 'F1.2': 'FUSED', 'D1.1': 'FUSED', 'D2.2': 'FUSED', 'D2.1': 'PROT', 'U7.2': 'PROT',
              'D30.1': 'K_VS', 'D30.2': 'PROT', 'D31.1': 'K_VS', 'D31.2': 'K_ISO', 'C94.1': 'K_VS',
              'R20.1': 'K_ISO', 'R20.2': 'K7', 'D7.1': 'K7', 'U5.6': 'K_ISO', 'U5.7': 'K_VS', 'F2.1': 'VGND', 'F2.2': 'GND', 'J105.1': 'VGND',
              'U12.7': 'CAR5', 'U12.2': 'USB_ISO', 'U12.1': 'SYSIN', 'U12.8': 'SYSIN', 'U12.6': 'PR1', 'U12.3': 'CP2',
              'U11.6': 'VBUS', 'U11.1': 'VBUS_P', 'U11.4': 'USB_EN', 'U11.5': 'GND_USB', 'R114.1': 'VBUS', 'R115.2': 'GND_USB',
              'U14.2': 'VBUS_P', 'U14.3': 'GND_USB', 'U14.8': 'USB_ISO', 'U14.9': 'GND', 'U13.1': 'VBUS_P', 'U13.3': 'GND_USB', 'U13.26': 'GND',
              'J1.A1': 'GND_USB', 'J1.A4': 'VBUS', 'R117.1': 'CAR5', 'R117.2': 'PR1', 'R118.2': 'GND', 'R100.1': 'PROT', 'R100.2': 'VIN_ADC',
              'R104.1': 'KEY_IN', 'J101.1': 'KEY_IN', 'J116.1': 'BAT', 'J106.1': 'AH', 'J114.1': 'AL', 'J102.1': 'B2', 'J110.1': 'B10',
              'J107.1': 'K7', 'J103.1': 'D3', 'J111.1': 'D11', 'J112.1': 'D12', 'J113.1': 'D13', 'C90.2': 'D3', 'J104.1': 'CHASSIS',
              'J108.1': 'ACT8', 'D8.1': 'ACT8', 'R137.1': 'ACT8', 'R137.2': 'ACT_R', 'R138.2': 'ACT_SW', 'Q30.3': 'ACT_SW',
              'Q30.2': 'PROT', 'Q30.1': 'ACT_B', 'R130.2': 'PROT', 'R131.2': 'ACT_B', 'R131.1': 'ACT_PD', 'Q31.3': 'ACT_PD', 'Q31.1': 'ACT_G',
              'Q31.2': 'GND', 'R132.1': 'ACT_EN', 'R133.2': 'GND', 'R135.1': 'ACT8', 'R135.2': 'ACT_ADC', 'R136.2': 'GND', 'U1.51': 'ACT_EN', 'U1.55': 'ACT_ADC',
              'R139.1': 'PWR_ST', 'R139.2': 'PR1', 'U12.9': 'PWR_ST', 'U2.7': 'AH', 'U2.6': 'AL', 'U3.7': 'BH', 'U3.6': 'BL', 'R22.2': 'B2', 'R22.1': 'BH', 'R23.1': 'BL', 'U2.3': 'CAR5'}
    bad = {k: (v, nets.get(k)) for k, v in expect.items() if nets.get(k) != v}
    assert not bad, bad
    assert not any(r in nets for r in ('R21.1', 'R102.1', 'R103.1', 'R4.1', 'R6.1')), 'E4 / r11 parts still present'
base = fs.circuit
def circuit(case):
    L = base(case)
    def rep(old, new):
        idx = [i for i, l in enumerate(L) if l == old]; assert len(idx) == 1, (old, len(idx)); L[idx[0]:idx[0] + 1] = new
    rep('Rk_vs prot k_vs 0.001', ['Dks1 prot k_vs DBAT46', 'Dks2 k_iso k_vs DBAT46', 'Rvsload k_vs bgnd 60k'])
    rep('R117 car5 pr1 30k', ['R117 car5 pr1 24.3k', 'Bst pwr_st bgnd v=v(vdd33,bgnd)*v(sel,bgnd)', 'R121st pwr_st pst 10k', 'R139 pst pr1 270k'])
    rep('S1 car5 m1 pr1 bgnd SWP', ['R119 vdd33 cp2 16.2k', 'R120 cp2 bgnd 10k',
        'Bsel sel bgnd v=u(v(car5,bgnd)-2.6)*(1-u(v(usb_iso,bgnd)-2.6)*(1-u(v(pr1,bgnd)-v(cp2,bgnd)+0.02)))',
        'Bnsel nsel bgnd v=(1-v(sel,bgnd))*u(v(usb_iso,bgnd)-2.6)',
        'S1 car5 m1 sel bgnd SWT'])
    rep('Vref1 ref1 bgnd dc 1.0', [])
    act = case.get('act_on', False)
    rep('Rr6 n_act8 bgnd 1e12', ['Dd8a xd8 n_act8 DZ255', 'Dd8b xd8 bgnd DZ255', 'R137 n_act8 act_r 560', 'R138 act_r act_sw 100',
        'Q30 act_sw act_b prot QP5401', 'R130 act_b prot 47k', 'R131 act_pd act_b 22k', 'Q31 act_pd act_g bgnd QN3904',
        f"Bacten acteni bgnd v={'v(vdd33,bgnd)' if act else '0'}", 'Racten acteni act_en 50', 'R132 act_en act_g 10k', 'R133 act_g bgnd 100k',
        'R135 n_act8 act_adc 100k', 'R136 act_adc bgnd 10k', 'Deacta act_adc vdd33 DESD', 'Deactb bgnd act_adc DESD'] +
        ([f"Rveh_act veh_act 0 {case['act_load']}"] if case.get('act_load') else []))
    rep('S2 vbus_p m2 ref1 pr1 SWO', ['S2 usb_iso m2 nsel bgnd SWT'])
    island = ['R114 vbus usb_en 100k', 'R115 usb_en bgnd 47k', 'Cin vbus bgnd 1u', 'Bovp ovp bgnd v=7.6-v(vbus,bgnd)', 'S3 vbus u1 usb_en bgnd SWE',
              'S4 u1 u2 ovp bgnd SWO', 'Bcl u3 bgnd v=min(v(u2,bgnd),5.4)', 'Fu u2 bgnd Vs4 1', 'Rpd_u2 u2 bgnd 1e9']
    for l in island: rep(l, [l.replace('bgnd', 'igd')])
    rep('R102 vbus_p vbus_adc 3k', []); rep('R103 vbus_adc bgnd 2k', [])
    L[:] = [l for l in L if 'vbus_adc' not in l]
    rep('Rcg hg bgnd 0.05', ['Rcg hg igd 0.05', 'Rbarrier igd bgnd 1e9',
        'Bucc uisoi bgnd v=5.0*u(v(vbus_p,igd)-4.4)', 'Vsiso uisoi uisos 0', 'Rucc uisos usb_iso 0.05', 'Ruiso usb_iso bgnd 1e6',
        'Bucci vbus_p igd i=v(usb_iso,bgnd)*i(Vsiso)/(0.59*max(v(vbus_p,igd),1))', 'Riso1 vbus_p igd 50', 'Riso2 vdd33 bgnd 30'])
    i = L.index('.op')
    L[i:i] = ['.model DBAT46 d is=1e-8 n=1.05 rs=8 bv=100', '.model SWT sw vt=0.5 vh=0.01 ron=0.056 roff=1e10',
              '.model QP5401 pnp(is=1e-14 bf=120 br=4 vaf=100 rb=10 rc=1)', '.model QN3904 npn(is=6.7e-15 bf=200 br=4 vaf=74 rb=10)']
    L[0] = L[0].replace('I4-E4', 'I4-E5')
    return L
def evaluate(sp, case):
    sp.run(circuit(case))
    Ir = lambda a, b, r: sp.V(a, b) / r
    R = {}
    R['I_F2_A'] = Ir('n_vgnd', 'bgnd', case.get('rf2', .25)); R['I_usb_gnd_A'] = Ir('hg', 'igd', .05)
    R['I_barrier_A'] = Ir('igd', 'bgnd', 1e9); R['I_usb_vbus_into_host_A'] = -Ir('hv', 'vbus', .1); R['I_F1_A'] = Ir('n_bat', 'fused', .25)
    for n in ('prot', 'car5', 'sysin', 'vdd33', 'usb_iso', 'cp2', 'pr1'): R['V_' + n] = sp.V(n)
    for n in ('vbus', 'vbus_p', 'usb_en'): R['V_' + n] = sp.V(n, 'igd')                 # island nets vs island ground
    R['V_island_vs_board'] = sp.V('igd', 'bgnd'); R['V_gnd_vs_chassis'] = sp.V('bgnd', '0')
    for n in ('ah_pin', 'al_pin', 'bh_pin', 'bl_pin', 'k_iso', 'k_vs', 'vin_adc', 'id_adc'): R['V_' + n] = sp.V(n)
    for d in ('d3', 'd11', 'd12', 'd13'): R['V_cap_' + d] = sp.V('n_' + d, 't_' + d)
    R['V_act8'] = sp.V('n_act8'); R['V_act_adc'] = sp.V('act_adc'); R['I_act_A'] = Ir('n_act8', 'act_r', 560)
    R['P_R137_W'] = R['I_act_A'] ** 2 * 560; R['P_R138_W'] = R['I_act_A'] ** 2 * 100; R['P_Q30_W'] = abs(sp.V('prot', 'act_sw') * R['I_act_A'])
    R['K_minus_VS'] = R['V_k_iso'] - R['V_k_vs']; R['I_Kdiode_uA'] = max(0.0, (R['V_k_iso'] - R['V_k_vs'])) and 0.0
    R['src'] = 'CAR5' if sp.V('sel') > .5 else ('USB_ISO' if sp.V('nsel') > .5 else 'none')
    viol, review = [], []
    lim = lambda c, t: viol.append(t) if c else None; rev = lambda c, t: review.append(t) if c else None
    lim(max(abs(R[k]) for k in ('V_ah_pin', 'V_al_pin', 'V_bh_pin', 'V_bl_pin')) > 58, 'TCAN1044A bus > 58 V')
    lim(R['V_k_iso'] < -24, 'L9637 K below -24 V')
    lim(R['K_minus_VS'] > 0.6, f"L9637 K - VS {R['K_minus_VS']:.3f} V > 0.6 V")
    rev(0.3 < R['K_minus_VS'] <= 0.6, f"L9637 K - VS {R['K_minus_VS']:.3f} V (> 0.3 V)")
    lim(R['V_k_vs'] < -24 or R['V_k_vs'] > 40, 'L9637 VS outside -24..40 V')
    lim(R['V_prot'] > 100, 'LM5164 VIN > 100 V')
    lim(R['V_vbus'] > 20, 'TPS25200 IN > 20 V'); lim(R['V_usb_en'] > 7, 'TPS25200 EN > 7 V')
    lim(R['V_vbus_p'] > 6.0, 'UCC33420 VINP / ISOUSB211 VBUS1 > 6 V')
    lim(max(R['V_car5'], R['V_usb_iso'], R['V_sysin']) > 22, 'TPS2121 pin > 22 V'); lim(R['V_cp2'] > 5.5 or R['V_pr1'] > 5.5, 'TPS2121 PR1/CP2 > 5.5 V')
    lim(R['V_sysin'] > 17, 'TPS62160 VIN > 17 V')
    for n, rs, s in (('vin_adc', 150e3, 'prot'), ('id_adc', 100e3, 'n_key_in')):
        out = R['V_' + n] > 3.6 or R['V_' + n] < -0.3; inj = abs(sp.V(s) - R['V_' + n]) / rs if out else 0.0
        lim(out and inj > 1e-3, f'ESP32 {n} clamp injection {inj*1e3:.2f} mA > 1 mA'); rev(out and inj <= 1e-3, f'ESP32 {n} beyond rail, injection {inj*1e3:.3f} mA')
    for d in ('d3', 'd11', 'd12', 'd13'): lim(abs(R['V_cap_' + d]) > 100, f'C9x {d} > 100 V')
    out = R['V_act_adc'] > 3.6 or R['V_act_adc'] < -0.3; inj = abs(R['V_act8'] - R['V_act_adc']) / 100e3 if out else 0.0
    lim(out and inj > 1e-3, f'ESP32 act_adc clamp injection {inj*1e3:.2f} mA > 1 mA'); rev(out and inj <= 1e-3, f'ESP32 act_adc beyond rail, injection {inj*1e3:.3f} mA')
    jump = case['vbat'] > 16
    dbl = jump or case.get('act_double', False)
    (rev if dbl else lim)(R['P_R137_W'] > 0.5, f"R137 {R['P_R137_W']:.3f} W > 0.5 W" + (' (double fault: firmware interlock)' if dbl else ''))
    (rev if dbl else lim)(R['P_R138_W'] > 0.125, f"R138 {R['P_R138_W']:.3f} W > 0.125 W" + (' (double fault: firmware interlock)' if dbl else ''))
    (rev if dbl else lim)(R['P_Q30_W'] > 0.25, f"Q30 {R['P_Q30_W']:.3f} W > 0.25 W" + (' (24 V double fault)' if jump else ''))
    if case.get('act_expect') == 'on': lim(R['V_act8'] < 5.0, f"activation {R['V_act8']:.2f} V < 5.0 V (ISO 13400-3 guaranteed level)")
    if case.get('act_expect') == 'off': lim(R['V_act8'] > 2.0, f"activation off but pin 8 {R['V_act8']:.2f} V > 2.0 V")
    h = case['host']
    if not h['vbus_on'] and h['vbus_override'] is None: lim(abs(R['I_usb_vbus_into_host_A']) > 10e-6, 'backfeed into unpowered host VBUS > 10 uA')
    lim(abs(R['I_usb_gnd_A']) > 0.7, 'USB ground current > 0.7 A')
    lim(abs(R['I_barrier_A']) > 1e-6, 'barrier current > 1 uA')
    R['F2_trip'] = abs(R['I_F2_A']) >= 1.5
    if R['F2_trip']:
        lim(abs(R['I_F2_A']) > 20, f"prospective {abs(R['I_F2_A']):.1f} A exceeds F2 Imax 20 A before trip")
        rev(abs(R['I_F2_A']) <= 20, f"F2 trips at {abs(R['I_F2_A']):.2f} A")
    R['violations'] = '; '.join(viol); R['review'] = '; '.join(review); del R['I_Kdiode_uA']
    return R
def cases():
    out = fs.cases()
    nominal = {16: 'vb', 5: '0', 6: 'veh_ah', 14: 'veh_al', 7: 'veh_k', 1: 'n_key_in_loom'}
    earthed = dict(vbus_on=True, vbus_override=None, earth='chassis'); nohost = dict(vbus_on=False, vbus_override=None, earth='float')
    for on in (False, True):
        for vbat in (11.0, 12.0, 14.4):
            for rv in (1e3, 5e3, 100e3):
                hz = dict(nominal); hz[8] = 'veh_act'
                out.append(dict(name=f"activation/{'on' if on else 'off'}/{vbat}V/load_{rv/1e3:g}k", group='activation', vbat=vbat, harness=hz,
                                host=nohost, act_on=on, act_load=rv, act_expect='on' if on else 'off'))
    for vbat, nm in ((14.4, 'short_14V4'), (24.0, 'short_jump24V')):
        hz = dict(nominal); hz[8] = '0'
        out.append(dict(name=f'activation/on/{nm}', group='activation', vbat=vbat, harness=hz, host=nohost, act_on=True))
    for label, tgt, extra in (('to_BAT', 'vb', {}), ('to_24V', 'x_j24', {'j24': 24}), ('to_minus14', 'x_rev', {'rev': -14.4})):
        hz = dict(nominal); hz[8] = tgt
        out.append(dict(name=f'activation/on/miswire_{label}', group='activation', vbat=14.4, harness=hz, host=earthed, act_on=True, extra=extra, act_double=True))
    out.append(dict(name='activation/on/usb_only', group='activation', vbat=0.0, harness={k: None for k in fs.PINS},
                    host=dict(vbus_on=True, vbus_override=None, earth='float'), act_on=True))
    for off in (-60, -40, -24, 24, 40, 60):
        out.append(dict(name=f'ground_offset/{off:+g}V', group='ground', vbat=14.4, harness={16: 'vb', 5: '0', 6: 'veh_ah', 14: 'veh_al', 7: 'veh_k', 1: 'n_key_in_loom'},
                        host=dict(vbus_on=True, vbus_override=None, earth=off)))
    return out
def main():
    nets_check(HERE / 'DFM/nets.xml')
    sp = fs.Spice(); rows = []
    for c in cases():
        r = evaluate(sp, c); rows.append(dict(case=c['name'], group=c['group'], **r))
        if r['F2_trip']:
            c2 = dict(c, rf2=100.0, name=c['name'] + '/F2_tripped'); r2 = evaluate(sp, c2); r2['F2_trip'] = 'tripped_state'
            rows.append(dict(case=c2['name'], group=c['group'], **r2))
    with open(HERE / 'evidence/faults-e5.csv', 'w') as f:
        f.write(''.join('# ' + a + '\n' for a in ASSUMPTIONS)); w = csv.DictWriter(f, fieldnames=list(rows[0])); w.writeheader()
        for r in rows: w.writerow({k: (f'{v:.6g}' if isinstance(v, float) else v) for k, v in r.items()})
    viol = [r for r in rows if r['violations']]; revs = [r for r in rows if r['review']]
    kv = [r['K_minus_VS'] for r in rows]; nomk = [r['K_minus_VS'] for r in rows if r['group'] == 'nominal']
    S = [f'SIMULATION ONLY. cases {len(rows)} violations {len(viol)} review {len(revs)}',
         f"K - VS: all cases max {max(kv):+.3f} V, nominal {min(nomk):+.3f} .. {max(nomk):+.3f} V (E4 r2: nominal +0.86 V, BAT lost +14.4 V)",
         f"USB ground current max {max(abs(r['I_usb_gnd_A']) for r in rows)*1e3:.3f} mA; barrier current max {max(abs(r['I_barrier_A']) for r in rows)*1e9:.3f} nA; F2 max {max(abs(r['I_F2_A']) for r in rows):.3f} A"]
    for r in viol: S.append(f"VIOLATION {r['case']}: {r['violations']}")
    for r in revs: S.append(f"REVIEW {r['case']}: {r['review']}")
    for g in ('nominal', 'ground', 'usb', 'power', 'activation'):
        for r in rows:
            if r['group'] == g:
                S.append(f"{r['case']}: src {r['src']} VDD33 {r['V_vdd33']:.3f} SYSIN {r['V_sysin']:.3f} CAR5 {r['V_car5']:.3f} USB_ISO {r['V_usb_iso']:.3f} "
                         f"VBUS_P(isl) {r['V_vbus_p']:.3f} I_F2 {r['I_F2_A']*1e3:.2f} mA I_usbGND {r['I_usb_gnd_A']*1e3:.3f} mA K-VS {r['K_minus_VS']:+.3f} "
                         f"island-board {r['V_island_vs_board']:+.2f} V" + (f" ACT8 {r['V_act8']:.2f} V I_act {r['I_act_A']*1e3:.2f} mA P_R137 {r['P_R137_W']*1e3:.1f} mW P_Q30 {r['P_Q30_W']*1e3:.1f} mW ACT_ADC {r['V_act_adc']:.3f} V" if g == 'activation' else ''))
    (HERE / 'evidence/faults-e5.txt').write_text('\n'.join(S) + '\n'); print('\n'.join(S[:40]))
if __name__ == '__main__': main()
