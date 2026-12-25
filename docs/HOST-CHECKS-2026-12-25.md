# Verified local host checks · 2026-12-25

The local green check badge refers to this recorded run, not to GitHub Actions. The tested repository base was `0c67fc339b24efbe7d733ce00b20fe393d841b4d` (I4-E5 r19, hostlink 0.4.0), cloned anonymously. The exact frozen board, electrical baseline, schematic, fingerprints and public manifest verified before compilation.

| Check | Result |
| --- | --- |
| Frozen CAD hashes and curated file integrity | PASS |
| Synthetic dataset reproducibility | PASS |
| Portable core | 61 checks passed |
| Policy suite | 63 / 63 |
| Vehicle-link simulation | 50,862 checks passed; 0 failed |
| Core fuzz sequence | 200,000 steps; 0 invariant violations |

The environment used GCC 14.2.0 with the warning flags and ASan/UBSan options from the existing Clang build recipe. LeakSanitizer was disabled for the managed host environment. No target firmware build, flash, physical development board or vehicle was involved. Counts vary by host environment. These results do not replace physical acceptance.

```text
PASS: exact r19 CAD, r18 electrical baseline, schematic and fingerprints
PASS: curated manifest
PASS SIMDIAG-1 reproducible sha256=722da94e200902e97be5f8f452e98fa422c92f259d14cee1f0595ff486030ec6
PASS vl_core 61 checks
fuzz: 200000 steps, 3150 on-samples, 0 invariant violations
PASS test_policy 63/63
test_vehicle: 50862 passed, 0 failed
```

The standard project test entry point is [host/build.sh](../integration/candidates/I4-E5-M4/hostlink/host/build.sh), requiring Clang. To reproduce this GCC run in an environment without Clang, compile and run the test binaries with the same arguments:

```bash
cd integration/candidates/I4-E5-M4/hostlink
python3 -I sim/make_dataset.py --check
mkdir -p build
CF=(-std=c11 -D_DEFAULT_SOURCE -D_DARWIN_C_SOURCE -Wall -Wextra -Werror -Wshadow -Wformat=2 -O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer)
VEH=(core/vl_isotp.c core/vl_uds.c core/vl_profile.c core/vl_bridge.c core/vl_session.c core/vl_policy.c core/vl_diag.c core/vl_elm.c core/vl_slcan.c core/vl_vehicle.c)
gcc "${CF[@]}" core/sha256.c core/vl_core.c "${VEH[@]}" host/test_core.c -o build/test_core
gcc "${CF[@]}" core/vl_policy.c host/test_policy.c -o build/test_policy
gcc "${CF[@]}" "${VEH[@]}" host/sim_car.c host/test_vehicle.c -lm -o build/test_vehicle
ASAN_OPTIONS=detect_leaks=0 build/test_core
ASAN_OPTIONS=detect_leaks=0 build/test_policy
ASAN_OPTIONS=detect_leaks=0 build/test_vehicle
```

GitHub's separate [Offline host checks workflow](https://github.com/yuanweize/Autonomous-VCI/actions/workflows/host-tests.yml) has its own live badge. Its [run for the tested commit](https://github.com/yuanweize/Autonomous-VCI/actions/runs/51804894573) did not execute its job steps because of an account-level runner/billing restriction. This is not a passing CI run.
