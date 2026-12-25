#!/bin/bash
# Host build + unit tests for the host-link and vehicle-link core. SIMULATION ONLY. Run from anywhere.
set -euo pipefail
cd "$(dirname "$0")/.."
mkdir -p build
python3 -I sim/make_dataset.py --check
BUILD_ID=$(git -C . log -1 --format=%h 2>/dev/null || echo nogit)-$( (cat core/*.c core/*.h host/*.c host/*.h ui/index.html) | shasum -a 256 | cut -c1-12)
CF=(-std=c11 -D_DEFAULT_SOURCE -D_DARWIN_C_SOURCE -Wall -Wextra -Werror -Wshadow -Wformat=2 -O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer)
VEH=(core/vl_isotp.c core/vl_uds.c core/vl_profile.c core/vl_bridge.c core/vl_session.c core/vl_policy.c core/vl_diag.c core/vl_elm.c core/vl_slcan.c core/vl_vehicle.c)
clang "${CF[@]}" core/sha256.c core/vl_core.c "${VEH[@]}" host/test_core.c -o build/test_core
clang "${CF[@]}" core/vl_policy.c host/test_policy.c -o build/test_policy
clang "${CF[@]}" "${VEH[@]}" host/sim_car.c host/test_vehicle.c -lm -o build/test_vehicle
clang "${CF[@]}" -DVL_BUILD_ID="\"$BUILD_ID\"" core/sha256.c core/vl_core.c "${VEH[@]}" host/sim_car.c host/vl_hostd.c -lm -o build/vl_hostd
build/test_core
build/test_policy
build/test_vehicle
echo "built build/vl_hostd build_id=$BUILD_ID"
