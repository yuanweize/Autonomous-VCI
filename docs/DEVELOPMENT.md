# Developer guide

## Host-only simulator

Prerequisites: Bash, Python 3, Clang/ASan/UBSan, SHA256 utilities. No target board is required.

```sh
bash integration/candidates/I4-E5-M4/hostlink/host/build.sh
```

This builds the portable core, runs its synthetic-dataset checks and host tests, and produces a local host simulation executable. The simulated dashboard captures included in this repository come from previously recorded offline browser tests. Consult the simulator source and do not confuse mock device or vehicle data with hardware output.

For the modern bilingual **host-only** preview, launch `bash integration/candidates/I4-E5-M4/hostlink/host/run-preview.sh` after building. Open the printed loopback address and use the fresh simulated PIN. The original embedded UI is frozen, and no target firmware or electrical change is implied. See [preview checks and actual screenshots](media/simulator/PREVIEW.md). Expand the engineering comparison guide at the bottom of the dashboard, or read the [full feature matrix](COMPARISON.md) ([简体中文](COMPARISON.zh-CN.md)).

For integrity of the frozen electrical and current board revision:

```sh
python3 tools/verify_snapshot.py --board-only
python3 integration/candidates/I4-E5-M4/src/check-binding.py --board-only
```

## Target and CAD work

Open the KiCad project using KiCad 10 libraries. Standard library models are external; local original model envelopes and symbols are included. Historical engineering build scripts pin ESP-IDF 6.1.1 at `051e4c4e`, RISC-V GCC 15.2 and TinyUSB 3.0.1. Toolchains must be obtained from their respective projects, not from private reference directories. Some historical scripts refer to omitted internal CAD inputs and build caches; the full target/DFM/media/assembly pipeline is **not promised reproducible in this source-only export**. Rights for supplier enclosure and manufacturer module CAD must be verified before redistributing them.

The prepared design package is HOLD. It is not a firmware installation bundle; no binaries, keys, private files or flash payloads are supplied. Work with the public source and host simulator; physical and real-vehicle validation require the documented gates.

## Evidence integrity

`PUBLIC-SHA256SUMS` covers the curated source/data/docs and selected PNGs. Generated build artifacts are excluded. The private audit and original package are not in the published tree.
