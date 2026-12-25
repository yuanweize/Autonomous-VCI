#!/bin/bash
# Mutation check for the vehicle-link core: each mutant removes or weakens one safety rule in a COPY of core/ and the
# test suite must fail. A mutant that survives is reported (it means the rule is untested or redundant).
# SIMULATION ONLY. Usage: bash host/mutate.sh   (from hostlink/)
set -uo pipefail
cd "$(dirname "$0")/.."
python3 - <<'EOF'
import os, shutil, subprocess, tempfile, sys
M = [
 ("write service slipped into maintenance", "vl_uds.c", "    case 0x14: return VL_SVC_MAINT;   // ClearDiagnosticInformation", "    case 0x14: case 0x2E: return VL_SVC_MAINT;"),
 ("acceptance gate removed at start", "vl_session.c", "        if (in->accept < need) return need ==", "        if (0) return need =="),
 ("bench second factor removed", "vl_session.c", '    if (!p->vehicle && !in->bench_unlocked) return "bench_console_unlock_required";', ""),
 ("ID window widened to +-30 %", "vl_profile.c", "(uint64_t)r * 114 >= nom * 100 && (uint64_t)r * 100 <= nom * 114", "(uint64_t)r * 130 >= nom * 100 && (uint64_t)r * 100 <= nom * 130"),
 ("TX gate removed (any channel, any state)", "vl_vehicle.c", "bool ok = normal && (v->hw.tx_allowed || v->hw.raw_tx) && !v->hw.inhibit &&", "(void)normal; bool ok = true &&"),
 ("TX gate ignores tx_allowed/inhibit (redundant: normal mode implies TX)", "vl_vehicle.c", "(v->hw.tx_allowed || v->hw.raw_tx) && !v->hw.inhibit &&", "true &&"),
 ("inactive bridge leaks vehicle frames", "vl_bridge.c", "if (in == VL_BP_CAR) { b->drop_inactive++; return 0; }", "if (in == VL_BP_CAR) { b->drop_inactive++; return VL_BM(VL_BP_USB); }"),
 ("ELM header limit removed", "vl_elm.c", "    return h >= 0x600 && h <= 0x7FF;", "    return true;"),
 ("activation ignores acceptance (redundant guard)", "vl_vehicle.c", "pp->act8 && (!pp->vehicle || v->accept >= VL_ACC_TRANSPORT)", "pp->act8"),
 ("sleep allowed during a session", "vl_session.c", "    if (in->session || in->usb_present || !in->pwr_car)", "    if (in->usb_present || !in->pwr_car)"),
 ("client lease removed", "vl_session.c", "    else if (in->now - s->last_alive >= VL_S_LEASE_MS) {", "    else if (0) {"),
]
src = sorted(f for f in os.listdir("core") if f.endswith((".c", ".h")))
killed = 0
for name, f, a, b in M:
    d = tempfile.mkdtemp(prefix="vci-mut-")
    os.makedirs(d + "/core"); os.makedirs(d + "/host")
    for x in src: shutil.copy("core/" + x, d + "/core/" + x)
    for x in ("sim_car.c", "sim_car.h", "test_vehicle.c"): shutil.copy("host/" + x, d + "/host/" + x)
    t = open(d + "/core/" + f).read()
    if a not in t: print("ERROR mutant does not apply:", name); sys.exit(2)
    open(d + "/core/" + f, "w").write(t.replace(a, b, 1))
    core = [d + "/core/" + x for x in ("vl_isotp.c vl_uds.c vl_profile.c vl_bridge.c vl_session.c vl_policy.c vl_diag.c vl_elm.c vl_slcan.c vl_vehicle.c").split()]
    r = subprocess.run(["clang", "-std=c11", "-D_DEFAULT_SOURCE", "-D_DARWIN_C_SOURCE", "-O1", "-w"] + core + [d + "/host/sim_car.c", d + "/host/test_vehicle.c", "-lm", "-o", d + "/t"], capture_output=True)
    if r.returncode: print("ERROR build", name, r.stderr[-400:]); sys.exit(2)
    r = subprocess.run([d + "/t"], capture_output=True, text=True, timeout=600)
    fails = [l for l in r.stdout.splitlines() if l.startswith("FAIL")]
    ok = r.returncode != 0
    killed += ok
    print(("KILLED  " if ok else "SURVIVED") + f" {name}: {len(fails)} failing checks" + (f" (first: {fails[0][:110]})" if fails else ""))
    shutil.rmtree(d)
print(f"mutants killed {killed}/{len(M)}")
EOF
