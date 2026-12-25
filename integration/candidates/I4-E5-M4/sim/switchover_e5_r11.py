#!/usr/bin/env python3
"""E5 supply switchover: TPS2121 (U12) in XREF fast-switchover mode. SIMULATION ONLY (behavioural, libngspice).

Topology, checked against DFM/nets.xml before running: CAR5 -> U12 IN1 (pin 7); USB_ISO (U14 UCC33420 secondary) ->
U12 IN2 (pin 2); OUT (1, 8) = SYSIN -> U8 TPS62160 -> VDD33. PR1 = CAR5 * R118/(R117+R118) = 10k/35.5k;
CP2 = VDD33 * R120/(R119+R120) = 10k/26.2k. TPS2121 table 9-3: an input below UV (2.4-2.7 V) or not yet valid is
never selected; with both valid and CP2 >= VREF the device selects IN1 while PR1 > CP2 (+ comparator offset 5..40 mV)
and switches with tFSW 5 us typ (break-before-make here, the conservative reading); each channel blocks reverse
current, so a newly selected channel conducts only once OUT has fallen to its input.
Events: vehicle_lost (LM5164 stops), vehicle_returns (CAR5 soft-start while USB powers the box), crank (CAR5 sags
5.0 -> 4.0 V over 20 ms and recovers: chatter check). Criterion: VDD33 >= 3.0 V throughout (S31 module minimum).
Every assumption is in ASSUMPTIONS and in the CSV header.
  python3 -B sim/switchover_e5.py      (candidate root)"""
import csv, ctypes as C, itertools, xml.etree.ElementTree as ET
from pathlib import Path
HERE = Path(__file__).resolve().parents[1]
LIB = "/Applications/KiCad/KiCad.app/Contents/Frameworks/libngspice.0.dylib"
ASSUMPTIONS = [
    "TPS2121 SLVSEA3F: VREF 1.01-1.10 V (CP2 must exceed it: CP2 nominal 1.26 V); XCOMP comparator offset 5-40 mV; tFSW 5 us typ (15 us sensitivity, no max published); RON 56 mohm; ideal diode per channel (is=1e-6 n=0.1).",
    "Divider tolerance 1 %, stacked worst case. VDD33 3.296 V +-2.5 % (TPS62160 FB + R80/R81 1 %).",
    "USB_ISO: UCC33420 SLUSF93E regulated 5.00 V +-4 %, load regulation 0.5 %; modelled as source behind 0.05 ohm with C143 22 uF 0603 10 V X5R derated to 9 uF + C142 15 nF + C122 1 uF; output power capped at 1.5 W by a series limiter (folds above 0.30 A).",
    "SYSIN: C123 22 uF 0603 10 V X5R derated to 9 uF (worst) / 12 uF (nominal) + C82 10 uF 0805 16 V X5R 5 / 6 uF.",
    "TPS62160 SLVSAM2: 100 % duty dropout I*(RDS(on),HS 0.86 ohm max assumed + DCR 0.1 ohm); UVLO 2.7 V; efficiency 0.85.",
    "VDD33 effective 16 uF. Load constant current 0.15 / 0.32 / 0.40 A (S31 Table 5-5: 21 dBm 802.11b peak 377 mA; 0.32 A = firmware cap 15 dBm). Not measured.",
    "CAR5: LM5164 output 4.84-5.10 V; on vehicle loss the node holds 2 x 22 uF 1206 derated 26 uF + 20 mA other load; on return CAR5 ramps at 2.5 V/ms.",
]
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
        if any(k in o.lower() for o in self.out for k in ("singular", "no convergence", "timestep too small", "error")): raise RuntimeError("\n".join(self.out[-15:]))
    def vec(self, n):
        p = self.lib.ngGet_Vec_Info(n.encode()); assert p, n; return [p.contents.v_realdata[i] for i in range(p.contents.v_length)]
def nets_check():
    nets = {}
    for n in ET.parse(HERE / "DFM/nets.xml").findall(".//nets/net"):
        for j in n.findall("node"): nets[j.get("ref") + "." + j.get("pin")] = n.get("name").strip("/")
    want = {"U12.7": "CAR5", "U12.2": "USB_ISO", "U12.1": "SYSIN", "U12.8": "SYSIN", "U12.6": "PR1", "U12.3": "CP2", "R117.1": "CAR5", "R117.2": "PR1",
            "R118.1": "PR1", "R119.1": "VDD33", "R119.2": "CP2", "R120.1": "CP2", "U14.8": "USB_ISO", "U14.7": "USB_ISO", "U8.2": "SYSIN", "C123.1": "SYSIN", "C82.1": "SYSIN"}
    bad = {k: (v, nets.get(k)) for k, v in want.items() if nets.get(k) != v}; assert not bad, bad
def circuit(event, iload, csys, tsw, rtol, voff, vdd):
    k1 = 10e3 * (1 - rtol) / (25.5e3 * (1 + rtol) + 10e3 * (1 - rtol))      # PR1/CAR5, worst toward late switch
    k2 = 10e3 * (1 + rtol) / (16.2e3 * (1 - rtol) + 10e3 * (1 + rtol))      # CP2/VDD33
    L = [f"* TPS2121 {event}", ".model DID d is=1e-6 n=0.1 rs=0.028", ".model SWU sw vt=0.5 vh=0.01 ron=0.028 roff=1e9"]; m = L.append
    if event == "vehicle_lost":
        m("Vcar csrc 0 DC 5.0"); m("Vctl ctl 0 PWL(0 1 1m 1 1.001m 0)"); m("Scar csrc car5 ctl 0 SWU")
    elif event == "vehicle_returns":
        m("Vcar csrc 0 PWL(0 0 1m 0 3m 5.0)"); m("Rcar csrc car5 0.02")
    else:  # crank: slow sag to 4.0 V and recovery
        m("Vcar csrc 0 PWL(0 5.0 1m 5.0 11m 4.0 21m 4.0 31m 5.0)"); m("Rcar csrc car5 0.02")
    m("Ccar car5 0 26u"); m("Rcarload car5 0 250")
    m("Vusb usrc 0 DC 5.0"); m("Rusb usrc ulim 0.05")
    m("Bulim ulim uiso I=min(V(ulim,uiso)/0.01, 0.30+max(V(ulim,uiso)/0.01-0.30,0)*0.02)")   # ~0.30 A capability limiter
    m("Cuiso uiso 0 10u IC=5.0")
    m(f"Vdd vddref 0 DC {vdd}")
    m(f"Bpr pr1 0 V={k1:.6g}*V(car5)"); m(f"Bcp cp2 0 V={k2:.6g}*V(vddref)")
    m("Bv1 v1 0 V=0.5*(1+tanh((V(car5)-2.6)*40))"); m("Bv2 v2 0 V=0.5*(1+tanh((V(uiso)-2.6)*40))")
    # select IN1 when IN1 valid and (IN2 invalid or PR1 > CP2 - offset)
    m(f"Bsel s 0 V=V(v1)*(1-V(v2)*0.5*(1-tanh((V(pr1)-V(cp2)+{voff})*400)))")
    tau = tsw / 0.6931; m("Rd s sd 1k"); m(f"Cd sd 0 {tau / 1e3:.6g}")
    m("Ben1 en1 0 V=0.25*(1+tanh((V(s)-0.5)*40))*(1+tanh((V(sd)-0.5)*40))")
    m("Ben2 en2 0 V=V(v2)*0.25*(1+tanh((0.5-V(s))*40))*(1+tanh((0.5-V(sd))*40))")
    m("S1 car5 m1 en1 0 SWU"); m("D1 m1 sysin DID"); m("S2 uiso m2 en2 0 SWU"); m("D2 m2 sysin DID")
    ic = 4.95 if event != "vehicle_returns" else 4.95
    m(f"Csys sysin 0 {csys:.6g} IC={ic}")
    m(f"Bbk bk 0 V=0.5*(1+tanh((V(sysin)-2.7)*50))*min({vdd}, max(V(sysin)-{iload}*0.96,0))"); m("Rbk bk vdd33 0.005")
    m(f"Cvdd vdd33 0 16u IC={vdd}"); m(f"Iesp vdd33 0 DC {iload}")
    m(f"Bin sysin 0 I=0.5*(1+tanh((V(sysin)-2.7)*50))*V(vdd33)*{iload}/(0.85*max(V(sysin),0.5))")
    m(".options method=gear reltol=1e-4"); m(".tran 0.5u 32m 0 2u uic" if event == "crank" else ".tran 0.2u 6m 0 0.5u uic"); m(".end")
    return L, k1, k2
def main():
    nets_check(); sp = Spice(); rows = []
    for event, iload, ck, tsw, rtol, voff, vdd in itertools.product(("vehicle_lost", "vehicle_returns", "crank"), (0.15, 0.32, 0.40), ("worst", "nominal"),
                                                                       (5e-6, 15e-6), (-0.01, 0.01), (0.005, 0.040), (3.296 * 0.975, 3.296 * 1.025)):
        csys = 14e-6 if ck == "worst" else 18e-6
        lines, k1, k2 = circuit(event, iload, csys, tsw, rtol, voff, vdd); sp.run(lines)
        t, vs, vd, en1 = sp.vec("time"), sp.vec("sysin"), sp.vec("vdd33"), sp.vec("en1")
        win = [i for i, x in enumerate(t) if x > 0.9e-3]
        flips = sum(1 for i in range(1, len(en1)) if (en1[i] > .5) != (en1[i - 1] > .5) and t[i] > 0.9e-3)
        thr = (k2 * vdd - voff) / k1
        rows.append(dict(event=event, iload_A=iload, c_case=ck, csys_uF=csys * 1e6, tsw_us=tsw * 1e6, rtol=rtol, voff_mV=voff * 1e3, vdd33_ref=round(vdd, 3),
                         switch_at_CAR5_V=round(thr, 3), min_sysin=min(vs[i] for i in win), min_vdd33=min(vd[i] for i in win), en1_transitions=flips,
                         ok=min(vd[i] for i in win) >= 3.0 and flips <= (2 if event == "crank" else 1)))
    (HERE / "evidence").mkdir(exist_ok=True)
    with open(HERE / "evidence/switchover-e5.csv", "w") as f:
        f.write("".join("# " + a + "\n" for a in ASSUMPTIONS)); w = csv.DictWriter(f, fieldnames=list(rows[0])); w.writeheader()
        for r in rows: w.writerow({k: (f"{v:.4f}" if isinstance(v, float) else v) for k, v in r.items()})
    thr = [r["switch_at_CAR5_V"] for r in rows]
    lines = ["SIMULATION ONLY (behavioural). Criterion VDD33 >= 3.0 V, no chatter (<= 1 source change per event, 2 for crank).",
             f"switchover threshold CAR5 {min(thr):.3f} .. {max(thr):.3f} V over 1 % resistors, VDD33 +-2.5 %, offset 5-40 mV; CAR5 regulation min 4.84 V -> margin {4.84 - max(thr):.3f} V"]
    for ev in ("vehicle_lost", "vehicle_returns", "crank"):
        rs = [r for r in rows if r["event"] == ev]; bad = [r for r in rs if not r["ok"]]; wv = min(rs, key=lambda r: r["min_vdd33"])
        lines.append(f"{ev}: {len(rs) - len(bad)}/{len(rs)} pass; worst VDD33 {wv['min_vdd33']:.3f} V, SYSIN {wv['min_sysin']:.3f} V (I {wv['iload_A']} A, C {wv['csys_uF']:.0f} uF, tSW {wv['tsw_us']:.0f} us); max source changes {max(r['en1_transitions'] for r in rs)}")
        for iload in (0.15, 0.32, 0.40):
            sub = [r for r in rs if r["iload_A"] == iload]
            lines.append(f"    I={iload} A: worst VDD33 {min(r['min_vdd33'] for r in sub):.3f} V, {sum(r['ok'] for r in sub)}/{len(sub)} pass")
    lines.append("E4 r2 reference (review-20261222/evidence/switchover-tran.txt): worst VDD33 2.25 V at 0.40 A; ECR-P3 3.11 V.")
    (HERE / "evidence/switchover-e5.txt").write_text("\n".join(lines) + "\n"); print("\n".join(lines))
if __name__ == "__main__": main()
