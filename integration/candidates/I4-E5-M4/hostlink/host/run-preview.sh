#!/usr/bin/env bash
# Host-only loopback preview; never connects a physical VCI or vehicle.
set -euo pipefail
cd "$(dirname "$0")/.."
if [[ ! -x build/vl_hostd ]]; then
  bash host/build.sh
fi
state=$(mktemp -d)
trap 'rm -rf -- "$state"' EXIT
printf 'Host simulation only. Open http://127.0.0.1:18071/ (USB) or http://127.0.0.1:18041/ (Wi-Fi). The fresh simulated PIN appears on the next line.\n'
build/vl_hostd --state "$state/state.bin" --ui "$PWD/ui/host-preview.html" --usb 18071 --wifi 18041
