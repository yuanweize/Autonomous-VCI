#!/bin/bash
# Build the hostlink image for ESP32-S31 with the locked IDF (v6.1.1, 051e4c4e) and locked components.
# Compile/link only. No flashing, no device, no USB enumeration, no radio.
#   bash integration/candidates/I4-E5-M4/hostlink/firmware/build.sh        (from the repository root)
set -euo pipefail
root=$(git rev-parse --show-toplevel)
H=integration/candidates/I4-E5-M4/hostlink
cd "$root"
# The image targets the ELECTRICAL BASELINE (E5 r18), not the fab revision's file hash (docs/VERSIONS.md, release/BINDING.json).
# Until 2026-12-24 this line hashed integration/board/i4.kicad_pcb, which became r19 (legend-only, bfe6cb25...): a rebuild would
# have silently embedded the r19 file hash and no longer reproduced app e64f3ee1 (finding F-FWBIND). Now: fixed baseline hash,
# asserted against the frozen r18 board, and the current fab board must carry the identical non-legend fingerprint.
C=integration/candidates/I4-E5-M4
PCB_SHA=5871a0f9b78a256f4f65ef38fb7e49382c4a61bfd7fc2958dbde2ad20ca8f488
test "$(shasum -a 256 $C/logs/e5-r18/i4.kicad_pcb | cut -c1-64)" = "$PCB_SHA" || { echo "electrical baseline board changed"; exit 1; }
python3 -I $C/src/check-binding.py --board-only || { echo "fab board is not bound to electrical baseline $PCB_SHA"; exit 1; }
export IDF_PATH="${IDF_PATH:-$root/.refs/idf}"
export IDF_TOOLS_PATH="${IDF_TOOLS_PATH:-$root/.refs/esp}"
export IDF_TARGET=esp32s31
for candidate in "$IDF_TOOLS_PATH"/tools/esp-rom-elfs/*; do
    if compgen -G "$candidate/esp32s31*rom.elf" >/dev/null; then export ESP_ROM_ELF_DIR="$candidate"; fi
done
: "${ESP_ROM_ELF_DIR:?Install the IDF esp-rom-elfs package}"
source "$IDF_TOOLS_PATH"/python_env/idf*/bin/activate
export IDF_PYTHON_ENV_PATH="$VIRTUAL_ENV"
export PATH="$IDF_TOOLS_PATH/tools/riscv32-esp-elf/esp-15.2.0_20251204/riscv32-esp-elf/bin:$PATH"
export PATH="$PATH:$root/.refs/env/bin"
export IDF_SKIP_CHECK_SUBMODULES=1
test "$(git -C "$IDF_PATH" rev-parse HEAD)" = 051e4c4eb20346e043cdd47bc388fde75ff8af63
python3 -I $H/sim/make_dataset.py --check
src_hash=$( (cd $H && cat core/*.c core/*.h ui/index.html firmware/main/* firmware/CMakeLists.txt firmware/sdkconfig.defaults firmware/partitions.csv) | shasum -a 256 | cut -c1-12)
export VCI_BUILD_ID="$(git log -1 --format=%h)+wt-$src_hash"
# GCC specs break on some non-ASCII/SMB paths: stage owned sources only.
# Fixed staging path + CONFIG_APP_REPRODUCIBLE_BUILD so two builds of the same sources are byte-identical.
tmp=/tmp/vci-hostlink-stage
rm -rf "$tmp"; mkdir -p "$tmp"
trap 'rm -rf "$tmp"' EXIT
mkdir -p "$tmp/h"
cp -R $H/firmware $H/core $H/ui "$tmp/h/"
rm -f "$tmp/h/firmware/build.sh"
sed -i '' "s/E5-PCB-SHA-NOT-SET/$PCB_SHA/" "$tmp/h/firmware/main/board.h"; grep -q "$PCB_SHA" "$tmp/h/firmware/main/board.h"
echo "PCB_SHA $PCB_SHA"
cd "$tmp/h/firmware"
cmake -G Ninja -B build -S . -DSDKCONFIG="$tmp/sdkconfig" -DIDF_TARGET=esp32s31 -DPYTHON="$(command -v python)" > "$tmp/cmake.log" 2>&1 || { tail -60 "$tmp/cmake.log"; exit 1; }
cmake --build build -j4 > "$tmp/ninja.log" 2>&1 || { grep -E "error:|warning:|undefined reference|FAILED" "$tmp/ninja.log" | grep -v "^/.*riscv32-esp-elf-gcc " | head -60; mkdir -p "$root/$H/logs"; cp "$tmp/ninja.log" "$root/$H/logs/fw-build-fail-$(date -u +%Y%m%dT%H%M%SZ).log"; exit 1; }
out="$root/$H/build/fw"
rm -rf "$out"; mkdir -p "$out/bootloader" "$out/partition_table"
cp build/bootloader/bootloader.bin "$out/bootloader/"
cp build/partition_table/partition-table.bin "$out/partition_table/"
cp build/flasher_args.json build/ota_data_initial.bin build/vci_hostlink.elf build/vci_hostlink.bin "$tmp/sdkconfig" "$out/"
# every file flasher_args.json names must be present in the output
python -c "import json,os,sys;d=json.load(open('$out/flasher_args.json'));m=[f for f in d['flash_files'].values() if not os.path.isfile(os.path.join('$out',f))];sys.exit('missing '+str(m) if m else 0)"
test -f "$root/$H/firmware/dependencies.lock" || cp dependencies.lock "$root/$H/firmware/dependencies.lock"
cmp -s dependencies.lock "$root/$H/firmware/dependencies.lock" || { echo "dependencies.lock drift"; diff dependencies.lock "$root/$H/firmware/dependencies.lock"; exit 1; }
cp "$tmp/cmake.log" "$tmp/ninja.log" "$out/"
{
    echo "build_id $VCI_BUILD_ID"
    echo "idf $(git -C "$IDF_PATH" rev-parse HEAD) $(git -C "$IDF_PATH" describe --tags)"
    echo "gcc $(riscv32-esp-elf-gcc -dumpfullversion)"
    python -c "import yaml,sys;d=yaml.safe_load(open('dependencies.lock'));[print('component',k,v.get('version'),v.get('component_hash','')) for k,v in d['dependencies'].items()]"
    riscv32-esp-elf-size build/vci_hostlink.elf
    (cd "$out" && shasum -a 256 bootloader/bootloader.bin partition_table/partition-table.bin ota_data_initial.bin vci_hostlink.bin)
    python "$IDF_PATH/components/partition_table/gen_esp32part.py" build/partition_table/partition-table.bin 2>/dev/null | grep -v '^#'
    grep -E "^CONFIG_(IDF_TARGET|TINYUSB_NET_MODE_NCM|LWIP_IP_FORWARD|LWIP_IPV4_NAPT|ESP_CONSOLE_USB_SERIAL_JTAG|VCI_BENCH_PRINT_SECRETS|ESP_WIFI_ENABLE_WPA3_SAE|ESP_PHY_MAX_WIFI_TX_POWER)[=]" "$tmp/sdkconfig" || true
    grep -E "^# CONFIG_LWIP_IP_FORWARD|^# CONFIG_LWIP_IPV4_NAPT" "$tmp/sdkconfig" || true
    riscv32-esp-elf-nm build/vci_hostlink.elf > "$tmp/syms"
    for s in tud_descriptor_bos_cb tud_vendor_control_xfer_cb tinyusb_net_init tinyusb_driver_install esp_wifi_start httpd_start vl_handle \
             vl_veh_step vl_sess_step vl_act_step vl_br_decide vl_svc_classify twai_new_node_onchip esp_eth_mac_new_esp32 \
             esp_eth_driver_install esp_deep_sleep_start; do
        grep -E " [Tt] $s$" "$tmp/syms" >/dev/null && echo "symbol $s present" || { echo "MISSING $s"; exit 1; }
    done
    for s in ip4_forward ip_napt_forward ip_napt_enable; do
        grep -E " [Tt] $s$" "$tmp/syms" >/dev/null && { echo "FORBIDDEN symbol $s linked"; exit 1; } || echo "absent $s (no IP forwarding / NAT: the vehicle bridge is layer 2)"
    done
    echo "Compile/link only. Not flashed. No USB enumeration, no radio, no host OS test."
} | tee "$root/$H/evidence/fw-build.txt"
