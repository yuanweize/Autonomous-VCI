# Host dashboard preview · 2026-12-25

The offline preview is an independent presentation of the existing host simulator API. It does not replace the frozen embedded `hostlink/ui/index.html`, alter the compiled firmware, protocol core, electrical design, acceptance policy or vehicle interlocks. The UI shows real responses from the local simulator's synthetic dataset, not physical hardware. Backend identifiers, diagnostic messages and protocol values are presented as their original raw API data; UI-owned labels and warnings are localized.

## Launch
From the repository root:

```bash
H=integration/candidates/I4-E5-M4/hostlink
bash "$H/host/build.sh"
bash "$H/host/run-preview.sh"
```

Open the loopback address printed by the launcher (USB stand-in 127.0.0.1:18071 or Wi-Fi stand-in 127.0.0.1:18041), and enter the printed simulated PIN. No vehicle, radio, USB enumeration, or mobile device is necessary. Auto language selection follows the first supported EN/ZH browser preference; the explicit selection is stored locally. Unsupported languages fall back to English.

## Captures
| View | English | 简体中文 |
| --- | --- | --- |
| Desktop overview · USB stand-in | [PNG](en/desktop-overview.png) | [PNG](zh-CN/desktop-overview.png) |
| Desktop diagnostics · synthetic BMW fixture | [PNG](en/desktop-diagnostics.png) | [PNG](zh-CN/desktop-diagnostics.png) |
| Phone-sized Wi-Fi viewport · synthetic new-unit fixture, gated modes | [PNG](en/mobile-overview.png) | [PNG](zh-CN/mobile-overview.png) |

Actual full-page screenshots at 1440 × 1040 desktop and 390 × 844 phone viewport in headless Chromium 158.0.8127.0 (desktop browser emulation; not an iPhone or Android test). No generated overlays, retouching or physical-car evidence. Original historical screenshots remain preserved separately in the parent directory.

## Verified
Host core built against public base commit 0430c394e87ee863d5b584854b49999158dc6564 (GCC, ASan and UBSan; LeakSanitizer disabled because this execution environment rejects its ptrace requirement), 61 core checks, 63 policy checks, 50,862 simulated vehicle checks, no failures. Counts depend on the execution build/environment and are not a replacement for the historical records. Clang was unavailable in the capture environment; no target toolchain or firmware was rebuilt.

31 browser checks passed on the actual loopback host simulator, including EN/ZH defaults, dynamic switching, reload persistence, preserving pairing, actual synthetic diagnostic results, session stop returning to the gated state, new-unit modes disabled, 390px mobile widths without horizontal overflow, ≥44px mode controls, and fallback to English. No JavaScript errors observed in accepted desktop scenarios. The historical broader E2E suite remains unchanged and is not claimed to have been rerun for this preview.

```bash
# With playwright-core installed/available and a Chromium executable:
node integration/candidates/I4-E5-M4/hostlink/tests/preview.mjs --chrome /path/to/chromium
# Optional capture output into a separate directory:
node integration/candidates/I4-E5-M4/hostlink/tests/preview.mjs --chrome /path/to/chromium --captures /tmp/vci-captures
```

The public integrity manifest binds all six actual captures and the host-only source. Physical design status remains HOLD.
