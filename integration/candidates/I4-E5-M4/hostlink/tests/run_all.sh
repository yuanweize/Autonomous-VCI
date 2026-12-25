#!/bin/bash
# Offline host-side verification of both host links and the vehicle link. SIMULATION ONLY. Run from the repository root.
set -euo pipefail
H=integration/candidates/I4-E5-M4/hostlink
P=$(ls -d .refs/esp/python_env/idf*/bin)/python
bash $H/host/build.sh                       # vl_core, vl_policy, vehicle-link core (ASan/UBSan) + host simulator
python3 -I $H/tests/pins_check.py           # firmware pins vs E5 r18 netlist (+ S31 datasheet facts)
# the descriptor check must run on an image built from the current sources (build.sh build_id = git + source hash)
src_hash=$( (cd $H && cat core/*.c core/*.h ui/index.html firmware/main/* firmware/CMakeLists.txt firmware/sdkconfig.defaults firmware/partitions.csv) | shasum -a 256 | cut -c1-12)
grep -q "^build_id .*+wt-$src_hash\$" $H/evidence/fw-build.txt || { echo "FAIL firmware image is stale: rebuild with firmware/build.sh (sources $src_hash)"; exit 1; }
$P -I $H/tests/usb_desc_check.py
bash $H/host/mutate.sh                      # safety rules: each mutant must be caught (2 labelled redundant guards survive)
NODE_PATH=.refs/tools/pw/node_modules node $H/tests/e2e.mjs
