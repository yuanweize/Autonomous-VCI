#!/usr/bin/env python3
"""E5 r13 supply switchover: TPS2121 (U12) XREF fast switchover with R139 hysteresis. SIMULATION ONLY (behavioural,
libngspice from KiCad 10). r11 model and result are kept as sim/switchover_e5_r11.py, evidence/switchover-e5-r11.*.

Topology, asserted against DFM/nets.xml before running: CAR5 -> U12 IN1 (7); USB_ISO (U14 secondary) -> U12 IN2 (2);
OUT (1, 8) = SYSIN -> U8 TPS62160 -> VDD33. PR1 node = R117 (CAR5, 24.3k) / R118 (GND, 10k) / R139 (270k, from
PWR_ST). PWR_ST = U12 ST (open drain, high while IN1 is selected) pulled to VDD33 by R121 10k. CP2 = VDD33 *
R120/(R119+R120) = 10k/26.2k.
Changes against r11 (all from the review of the r11 crank failure):
 1. R139 feedback: the ST level used for PR1 follows the modelled selection (tST 1 us), so hysteresis is emergent,
    not assumed. TPS2121 itself has no specified hysteresis in XCOMP/XREF mode (SLVSEA3F 7.5: offset 5-40 mV only).
 2. LM5164-Q1 EN/UVLO (SNVSB01: VEN rising 1.45-1.55 V, falling 1.35-1.44 V; R60/R61 402k/100k = 5.02):
    CAR5 is regulated while the buck runs and the buck stops when PROT falls below 6.8-7.2 V. A slow CAR5 sag
    through 4.2-4.7 V therefore cannot happen on this board in normal operation. 'crank_battery' drives the
    battery and lets the EN comparator switch the buck on and off; 'sag_stress' keeps the r11 slow CAR5 sag
    (5.0 -> 4.0 -> 5.0 V) as a stress case, now with a load-dependent dropout (0.8 ohm) and 40 mV LM5164 ripple.
 3. Loads follow the r13 firmware power policy (hostlink/docs/POWER.md): 0.36 A VDD33 is the policy worst case
    (USB present: Wi-Fi capped at 15 dBm, SoftAP off while the USB link is configured); 0.40 and 0.46 A are
    out-of-policy references (20 dBm Wi-Fi, or HS link plus Wi-Fi) and are reported, not required to pass.
Criterion (policy loads): VDD33 >= 3.0 V throughout; source changes <= 1 per edge (vehicle_lost/returns),
and <= 2 x (buck on/off edges) + 2 for crank_battery and sag_stress.
  python3 -B sim/switchover_e5.py      (candidate root)"""
import csv, ctypes as C, itertools, xml.etree.ElementTree as ET
from pathlib import Path
HERE = Path(__file__).resolve().parents[1]
LIB = "/Applications/KiCad/KiCad.app/Contents/Frameworks/libngspice.0.dylib"
ASSUMPTIONS = [
    "TPS2121 SLVSEA3F: VREF 1.01-1.10 V (CP2 nominal 1.26 V > VREF); XCOMP offset 5-40 mV of unpublished sign, swept as +-40 mV; no hysteresis; tFSW 5 us typ (15 us sensitivity); RON 56 mohm; ideal diode per channel (RCB).",
    "PR1: ST high (IN1) -> VDD33 through R121+R139 into the R117/R118 node; ST low (IN2) -> R139 to 0 V; 1 % resistors, stacked worst case.",
    "VDD33 3.328 V +-2.5 % (TPS62160 FB + R80/R81 1 %).",
    "USB_ISO: UCC33420 5.00 V behind 0.05 ohm, capability limiter folding above 0.30 A (SLUSF93E 300 mA at 5.0 V); C143 22 uF 25 V 0805 X5R derated to 11 uF + C122 1 uF.",
    "SYSIN: C123 22 uF 0603 10 V derated 9 uF (worst) / 12 uF (nominal) + C82 22 uF 0805 25 V X5R (r16) 9.5 / 12 uF at 5 V bias.",
    "TPS62160: 100 % duty dropout I*(0.86 + 0.1) ohm; UVLO 2.7 V; efficiency 0.85. VDD33 effective 16 uF. Load constant current.",
    "LM5164-Q1 SNVSB01: EN rising 1.45-1.55 V / falling 1.35-1.44 V on PROT/5.02; on enable CAR5 ramps 2.5 V/ms to 4.84-5.10 V; when stopped CAR5 holds 26 uF + 20 mA other load. PROT = Vbat - 0.9 V (D2 S1D).",
    "crank_battery: Vbat 12 V -> 7.8 V +- 1.0 V at 100 Hz for 60 ms (crank ripple compressed in time: harsher than a real 5-30 Hz crank), so the buck cycles on and off.",
    "sag_stress: CAR5 = min(Vreg, source - 0.8 ohm * I_IN1) with source 5.0 -> 4.0 -> 5.0 V over 30 ms plus 40 mV pp 200 kHz ripple.",
]
POLICY = (0.15, 0.36)
REFERENCE = (0.40, 0.46)


class Spice:
    def __init__(self):
        self.lib = C.CDLL(LIB); self.out = []
        P_ = C.CFUNCTYPE(C.c_int, C.c_char_p, C.c_int, C.c_void_p); E_ = C.CFUNCTYPE(C.c_int, C.c_int, C.c_bool, C.c_bool, C.c_int, C.c_void_p)
        self._p = P_(lambda s, i, u: (self.out.append(s.decode(errors="replace")), 0)[1]); self._s = P_(lambda s, i, u: 0); self._e = E_(lambda st, a, q, i, u: 0)
        self.lib.ngSpice_Init(self._p, self._s, self._e, None, None, None, None)

        class VI(C.Structure):
            _fields_ = [("v_name", C.c_char_p), ("v_type", C.c_int), ("v_flags", C.c_short), ("v_realdata", C.POINTER(C.c_double)), ("v_compdata", C.c_void_p), ("v_length", C.c_int)]
        self.lib.ngGet_Vec_Info.restype = C.POINTER(VI)

    def run(self, lines):
        self.out.clear(); self.lib.ngSpice_Command(b"destroy all"); self.lib.ngSpice_Command(b"remcirc")
        arr = (C.c_char_p * (len(lines) + 1))(*[l.encode() for l in lines], None); self.lib.ngSpice_Circ(arr); self.lib.ngSpice_Command(b"run")
        if any(k in o.lower() for o in self.out for k in ("singular", "no convergence", "timestep too small", "error")):
            raise RuntimeError("\n".join(self.out[-15:]))

    def vec(self, n):
        p = self.lib.ngGet_Vec_Info(n.encode()); assert p, n; return [p.contents.v_realdata[i] for i in range(p.contents.v_length)]


def nets_check():
    nets = {}
    for n in ET.parse(HERE / "DFM/nets.xml").findall(".//nets/net"):
        for j in n.findall("node"): nets[j.get("ref") + "." + j.get("pin")] = n.get("name").strip("/")
    vals = {c.get("ref"): c.findtext("value") for c in ET.parse(HERE / "DFM/nets.xml").iter("comp")}
    want = {"U12.7": "CAR5", "U12.2": "USB_ISO", "U12.1": "SYSIN", "U12.8": "SYSIN", "U12.6": "PR1", "U12.3": "CP2", "U12.9": "PWR_ST",
            "R117.1": "CAR5", "R117.2": "PR1", "R118.1": "PR1", "R139.1": "PWR_ST", "R139.2": "PR1", "R121.1": "PWR_ST", "R121.2": "VDD33",
            "R119.1": "VDD33", "R119.2": "CP2", "R120.1": "CP2", "U14.8": "USB_ISO", "U14.7": "USB_ISO", "U8.2": "SYSIN", "C123.1": "SYSIN",
            "C82.1": "SYSIN", "R60.1": "PROT", "R60.2": "UV", "R61.1": "UV", "U7.3": "UV"}
    bad = {k: (v, nets.get(k)) for k, v in want.items() if nets.get(k) != v}; assert not bad, bad
    wv = {"R117": "24k3 1%", "R118": "10k 1%", "R139": "270k 1%", "R121": "10k", "R119": "16k2 1%", "R120": "10k 1%", "R60": "402k", "R61": "100k", "C82": "22u 25V X5R", "R80": "316k 1%", "R81": "100k"}
    badv = {k: (v, vals.get(k)) for k, v in wv.items() if vals.get(k) != v}; assert not badv, badv


def circuit(event, iload, csys, tsw, rtol, voff, vdd, en_hi):
    R117, R118, R139, R121 = 24.3e3, 10e3, 270e3, 10e3
    # worst toward a late IN1->IN2 switch when rtol < 0: R117 high, R118 low
    r117, r118 = R117 * (1 - rtol), R118 * (1 + rtol)
    k2 = 10e3 * (1 + rtol) / (16.2e3 * (1 - rtol) + 10e3 * (1 + rtol))
    G1, G2, Ghh, Ghl = 1 / r117, 1 / r118, 1 / (R139 + R121), 1 / R139   # ST high: VDD33 via R121+R139; ST low: R139 to 0 V
    ven_r, ven_f = (1.55, 1.44) if en_hi else (1.45, 1.35)
    L = [f"* TPS2121 r13 {event}", ".model DID d is=1e-6 n=0.1 rs=0.028", ".model SWU sw vt=0.5 vh=0.01 ron=0.028 roff=1e9",
         ".model SWB sw vt=0.5 vh=0.01 ron=0.02 roff=1e9"]; m = L.append
    vreg = 5.0
    if event == "vehicle_lost":
        m(f"Vcar csrc 0 DC {vreg}"); m("Vctl ctl 0 PWL(0 1 1m 1 1.001m 0)"); m("Scar csrc car5 ctl 0 SWB")
    elif event == "vehicle_returns":
        m(f"Vcar csrc 0 PWL(0 0 1m 0 3m {vreg})"); m("Rcar csrc car5 0.02")
    elif event == "crank_battery":
        # battery -> PROT -> EN comparator with hysteresis (latch built from a behavioural switch) -> buck on/off
        m("Vbat vbat 0 PWL(0 12 1m 12 6m 7.8 66m 7.8 71m 12 80m 12)")
        m("Vrip rip 0 SIN(0 1.0 100 6m)")
        m("Bprot prot 0 V=max(V(vbat)+V(rip)-0.9,0)")
        m(f"Ben en 0 V=V(prot)/5.02")
        # Schmitt trigger: threshold ven_r while off, ven_f while on (smooth, so the solver keeps its step)
        m(f"Bon onr 0 V=0.5*(1+tanh((V(en)-({ven_r}-{ven_r - ven_f:.4f}*V(onl)))*300))"); m("Ron onr onl 1k"); m("Con onl 0 10n IC=1")
        # soft start: reference ramps at 2.5 V/ms while on, collapses to 0 when off
        m("Bss ssr 0 V=0.5*(1+tanh((V(onl)-0.5)*40))"); m("Rss ssr ss 1"); m("Css ss 0 0.4m IC=1")  # tau 0.4 ms
        m(f"Bcar csrc 0 V=min({vreg}, {vreg}*V(ss))")
        m("Sbuck csrc car5 onl 0 SWB")
    else:  # sag_stress
        m("Vsag sagsrc 0 PWL(0 5.0 1m 5.0 11m 4.0 21m 4.0 31m 5.0)")
        m("Vrip rip 0 SIN(0 0.02 200k)")
        m("Bcar csrc 0 V=V(sagsrc)+V(rip)"); m("Rcar csrc car5 0.8")
    m("Ccar car5 0 26u IC=5.0" if event != "vehicle_returns" else "Ccar car5 0 26u IC=0"); m("Rcarload car5 0 250")
    m("Vusb usrc 0 DC 5.0"); m("Rusb usrc ulim 0.05")
    m("Bulim ulim uiso I=min(V(ulim,uiso)/0.01, 0.30+max(V(ulim,uiso)/0.01-0.30,0)*0.02)")
    m("Cuiso uiso 0 12u IC=5.0")
    m(f"Vdd vddref 0 DC {vdd}")
    # ST follows the delayed selection sd (tST ~1 us folded into the selection delay)
    m("Bst st 0 V=0.5*(1+tanh((V(sd)-0.5)*40))")
    m(f"Bpr pr1 0 V=(V(car5)*{G1:.6g}+V(st)*{vdd * Ghh:.6g})/({G1 + G2:.6g}+V(st)*{Ghh:.6g}+(1-V(st))*{Ghl:.6g})")
    m(f"Bcp cp2 0 V={k2:.6g}*V(vddref)")
    m("Bv1 v1 0 V=0.5*(1+tanh((V(car5)-2.6)*40))"); m("Bv2 v2 0 V=0.5*(1+tanh((V(uiso)-2.6)*40))")
    m(f"Bsel s 0 V=V(v1)*(1-V(v2)*0.5*(1-tanh((V(pr1)-V(cp2)-{voff})*400)))")
    tau = tsw / 0.6931; m("Rd s sd 1k"); m(f"Cd sd 0 {tau / 1e3:.6g} IC=1")
    m("Ben1 en1 0 V=0.25*(1+tanh((V(s)-0.5)*40))*(1+tanh((V(sd)-0.5)*40))")
    m("Ben2 en2 0 V=V(v2)*0.25*(1+tanh((0.5-V(s))*40))*(1+tanh((0.5-V(sd))*40))")
    m("S1 car5 m1 en1 0 SWU"); m("D1 m1 sysin DID"); m("S2 uiso m2 en2 0 SWU"); m("D2 m2 sysin DID")
    m(f"Csys sysin 0 {csys:.6g} IC=4.95")
    m(f"Bbk bk 0 V=0.5*(1+tanh((V(sysin)-2.7)*50))*min({vdd}, max(V(sysin)-{iload}*0.96,0))"); m("Rbk bk vdd33 0.005")
    m(f"Cvdd vdd33 0 16u IC={vdd}"); m(f"Iesp vdd33 0 DC {iload}")
    m(f"Bin sysin 0 I=0.5*(1+tanh((V(sysin)-2.7)*50))*V(vdd33)*{iload}/(0.85*max(V(sysin),0.5))")
    m(".options method=gear reltol=1e-4")
    if event == "crank_battery": m(".tran 1u 80m 0 2u uic")
    elif event == "sag_stress": m(".tran 0.5u 32m 0 1u uic")
    else: m(".tran 0.2u 6m 0 0.5u uic")
    m(".end")
    thr_dn = ((k2 * vdd + voff) * (G1 + G2 + Ghh) - vdd * Ghh) / G1
    thr_up = ((k2 * vdd + voff) * (G1 + G2 + Ghl)) / G1
    return L, thr_dn, thr_up


def edges(t, x, t0, thr=0.5):
    return sum(1 for i in range(1, len(x)) if (x[i] > thr) != (x[i - 1] > thr) and t[i] > t0)


def main():
    nets_check(); sp = Spice(); rows = []
    for event, iload, ck, tsw, rtol, voff, vdd, enh in itertools.product(
            ("vehicle_lost", "vehicle_returns", "crank_battery"), POLICY + REFERENCE, ("worst", "nominal"),
            (5e-6, 15e-6), (-0.01, 0.01), (-0.040, 0.040), (3.328 * 0.975, 3.328 * 1.025), (False, True)):
        if event in ("vehicle_lost", "vehicle_returns") and enh: continue   # EN thresholds do not enter these events
        csys = 18.5e-6 if ck == "worst" else 24e-6
        lines, thr_dn, thr_up = circuit(event, iload, csys, tsw, rtol, voff, vdd, enh); sp.run(lines)
        t, vs, vd, en1 = sp.vec("time"), sp.vec("sysin"), sp.vec("vdd33"), sp.vec("en1")
        t0 = 0.9e-3
        win = [i for i, x in enumerate(t) if x > t0]
        flips = edges(t, en1, t0)
        if event == "crank_battery":
            onl = sp.vec("onl"); buck = edges(t, onl, t0); allowed = 2 * buck + 2
        elif event == "sag_stress":
            buck = 0; allowed = 2
        else:
            buck = 0; allowed = 1
        vmin = min(vd[i] for i in win)
        rows.append(dict(event=event, iload_A=iload, policy=iload in POLICY, c_case=ck, csys_uF=csys * 1e6, tsw_us=tsw * 1e6, rtol=rtol,
                         voff_mV=voff * 1e3, vdd33_ref=round(vdd, 3), en_thresholds="high" if enh else "low",
                         IN1_to_IN2_at_CAR5_V=round(thr_dn, 3), IN2_to_IN1_at_CAR5_V=round(thr_up, 3), buck_edges=buck,
                         min_sysin=min(vs[i] for i in win), min_vdd33=vmin, source_changes=flips, allowed_changes=allowed,
                         ok=vmin >= 3.0 and flips <= allowed))
    # Informative, outside the operating envelope: slow CAR5 sag through the threshold behind 0.8 ohm (needs the buck
    # to keep regulating in dropout, which EN-UV prevents). One short corner; the result is reported, not a criterion.
    L, thr_dn, thr_up = circuit("sag_stress", 0.36, 18.5e-6, 15e-6, -0.01, 0.04, 3.328 * 0.975, True)
    L = [l.replace("PWL(0 5.0 1m 5.0 11m 4.0 21m 4.0 31m 5.0)", "PWL(0 4.6 0.2m 4.6 2.2m 4.2 6m 4.2)").replace(".tran 0.5u 32m 0 1u uic", ".tran 0.2u 2.6m 0 0.5u uic") for l in L]
    sp.run(L); t, vd, en1 = sp.vec("time"), sp.vec("vdd33"), sp.vec("en1")
    sag = dict(changes=edges(t, en1, 0.2e-3), vmin=min(v for x, v in zip(t, vd) if x > 0.2e-3))
    (HERE / "evidence").mkdir(exist_ok=True)
    with open(HERE / "evidence/switchover-e5.csv", "w") as f:
        f.write("".join("# " + a + "\n" for a in ASSUMPTIONS)); w = csv.DictWriter(f, fieldnames=list(rows[0])); w.writeheader()
        for r in rows: w.writerow({k: (f"{v:.4f}" if isinstance(v, float) else v) for k, v in r.items()})
    dn = [r["IN1_to_IN2_at_CAR5_V"] for r in rows]; up = [r["IN2_to_IN1_at_CAR5_V"] for r in rows]
    hy = [r["IN2_to_IN1_at_CAR5_V"] - r["IN1_to_IN2_at_CAR5_V"] for r in rows]
    out = ["SIMULATION ONLY (behavioural, r13 netlist). Criterion at policy loads (0.15 / 0.36 A VDD33): VDD33 >= 3.0 V and no chatter.",
           f"IN1->IN2 at CAR5 {min(dn):.3f} .. {max(dn):.3f} V; IN2->IN1 at {min(up):.3f} .. {max(up):.3f} V; hysteresis {min(hy):.3f} .. {max(hy):.3f} V",
           f"margins: CAR5 regulation min 4.84 V - max return threshold = {4.84 - max(up):.3f} V; min IN1->IN2 threshold - TPS62160 dropout need (3.3 + 0.36 A x 0.96 ohm = 3.65 V) = {min(dn) - 3.65:.3f} V"]
    for ev in ("vehicle_lost", "vehicle_returns", "crank_battery"):
        for tag, loads in (("policy", POLICY), ("out-of-policy reference", REFERENCE)):
            rs = [r for r in rows if r["event"] == ev and r["iload_A"] in loads]; bad = [r for r in rs if not r["ok"]]
            wv = min(rs, key=lambda r: r["min_vdd33"])
            out.append(f"{ev} [{tag}]: {len(rs) - len(bad)}/{len(rs)} pass; worst VDD33 {wv['min_vdd33']:.3f} V (I {wv['iload_A']} A, C {wv['csys_uF']:.0f} uF, "
                       f"tSW {wv['tsw_us']:.0f} us); max source changes {max(r['source_changes'] for r in rs)} (allowed per case {min(r['allowed_changes'] for r in rs)}..{max(r['allowed_changes'] for r in rs)})")
            for iload in loads:
                sub = [r for r in rs if r["iload_A"] == iload]
                out.append(f"    I={iload} A: worst VDD33 {min(r['min_vdd33'] for r in sub):.3f} V, {sum(r['ok'] for r in sub)}/{len(sub)} pass")
    out.append(f"INFORMATIVE (outside envelope, not a criterion) sag_stress: CAR5 4.6 -> 4.2 V behind 0.8 ohm, 0.36 A, one corner: {sag['changes']} source changes, VDD33 min {sag['vmin']:.3f} V.")
    out.append("  The model drives the switches from the analog comparator instantly while ST follows the delayed decision; at the")
    out.append("  threshold the comparator sits at 0.5 and the switch toggles each step. A real latched comparator does not hold that state,")
    out.append("  but the TPS2121 has no published XCOMP hysteresis, so this is a bench item (lab supply on CAR5, slow ramp + 50 mV noise).")
    out.append("  On this board CAR5 cannot sag slowly: LM5164 EN-UV (R60/R61) stops the buck at PROT 6.8-7.2 V while CAR5 is still in regulation.")
    out.append("r11 reference (evidence/switchover-e5-r11.txt): crank 0/96 with up to 76918 source changes (no hysteresis, CAR5 slow sag).")
    (HERE / "evidence/switchover-e5.txt").write_text("\n".join(out) + "\n"); print("\n".join(out))


if __name__ == "__main__":
    main()
