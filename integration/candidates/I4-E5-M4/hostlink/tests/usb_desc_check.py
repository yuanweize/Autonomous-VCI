#!/usr/bin/env python3
"""Independent offline check of the USB descriptors actually linked into build/fw/vci_hostlink.elf.

Reads the bytes of s_dev, s_qual, s_cfg_fs, s_cfg_hs, s_bos and s_ms_os_20 from the ELF (pyelftools,
from the IDF python env) and parses them field by field against USB 2.0 ch.9, CDC 1.2 / CDC-NCM 1.0
and Microsoft OS 2.0 Descriptors. It does not reuse the firmware's macros.
This proves descriptor structure only. It is NOT enumeration on Windows, macOS or any host.
  <idf python> hostlink/tests/usb_desc_check.py [elf]
"""
import struct, sys, uuid
from pathlib import Path
from elftools.elf.elffile import ELFFile

HERE = Path(__file__).resolve().parent
ELF = Path(sys.argv[1]) if len(sys.argv) > 1 else HERE.parent / "build" / "fw" / "vci_hostlink.elf"
fails = []
n_ok = 0


def ok(cond, what):
    global n_ok
    if cond:
        n_ok += 1
    else:
        fails.append(what)
        print("FAIL", what)


def rodata(elf, name):
    sym = [s for s in elf.get_section_by_name(".symtab").iter_symbols() if s.name == name and s["st_info"]["type"] == "STT_OBJECT"]
    for s in sym:
        sec = elf.get_section(s["st_shndx"])
        if sec["sh_flags"] & 0x1:  # SHF_WRITE -> not our const descriptor
            continue
        off = s["st_value"] - sec["sh_addr"]
        return bytes(sec.data()[off:off + s["st_size"]])
    raise SystemExit("symbol not found: " + name)


def descs(b):
    i = 0
    while i < len(b):
        L = b[i]
        ok(L >= 2 and i + L <= len(b), f"descriptor length at {i}")
        if L < 2:
            break
        yield b[i:i + L]
        i += L


with open(ELF, "rb") as f:
    e = ELFFile(f)
    dev, qual, fs, hs, bos, ms = (rodata(e, n) for n in ("s_dev", "s_qual", "s_cfg_fs", "s_cfg_hs", "s_bos", "s_ms_os_20"))

# Device descriptor (USB 2.0 Table 9-8)
(bl, bt, bcd, cls, sub, proto, mps0, vid, pid, bcddev, im, ip, isn, ncfg) = struct.unpack("<BBHBBBBHHHBBBB", dev)
ok(bl == 18 and bt == 1, "device bLength/bDescriptorType")
ok(bcd == 0x0210, "bcdUSB 2.10 (required for BOS / MS OS 2.0)")
ok((cls, sub, proto) == (0xEF, 0x02, 0x01), "device class EF/02/01 (IAD composite)")
ok(mps0 == 64, "EP0 64 bytes (HS requires 64)")
ok((im, ip, isn, ncfg) == (1, 2, 3, 1), "string indices 1/2/3, one configuration")
print(f"device VID:PID {vid:04x}:{pid:04x} bcdDevice {bcddev:04x}  (DEVELOPMENT VID:PID)")
# Qualifier (Table 9-9)
ok(len(qual) == 10 and qual[1] == 6 and struct.unpack_from("<H", qual, 2)[0] == 0x0210, "device qualifier")


def config(b, speed):
    want_mps = 512 if speed == "HS" else 64
    d = list(descs(b))
    c = d[0]
    ok(c[1] == 2 and struct.unpack_from("<H", c, 2)[0] == len(b), f"{speed} config wTotalLength == {len(b)}")
    ok(c[4] == 2, f"{speed} bNumInterfaces 2")
    ok(c[7] & 0x80, f"{speed} bmAttributes bit7 set")
    ok(c[8] * 2 == 500, f"{speed} bMaxPower 500 mA declared (got {c[8] * 2}; real draw unmeasured)")
    iad = d[1]
    ok(iad[1] == 0x0B and iad[2:7] == bytes([0, 2, 2, 0x0D, 0]), f"{speed} IAD first=0 count=2 class 02/0D/00")
    comm = d[2]
    ok(comm[1] == 4 and comm[2] == 0 and comm[3] == 0 and comm[5:8] == bytes([2, 0x0D, 0]), f"{speed} comm interface 0 class 02/0D/00")
    cs = [x for x in d if x[1] == 0x24]
    sub = {x[2]: x for x in cs}
    ok(0x00 in sub and struct.unpack_from("<H", sub[0x00], 3)[0] >= 0x0110, f"{speed} CDC header functional")
    ok(0x06 in sub and sub[0x06][3:5] == bytes([0, 1]), f"{speed} union master 0 slave 1")
    ok(0x0F in sub and sub[0x0F][3] == 5, f"{speed} ethernet networking iMACAddress = string 5")
    mtu = struct.unpack_from("<H", sub[0x0F], 8)[0] if 0x0F in sub else 0
    ok(mtu >= 1514, f"{speed} wMaxSegmentSize {mtu} >= 1514")
    ok(0x1A in sub and struct.unpack_from("<H", sub[0x1A], 3)[0] == 0x0100, f"{speed} NCM functional bcdNcmVersion 1.00")
    eps = [x for x in d if x[1] == 5]
    notif = [x for x in eps if x[2] == 0x81]
    ok(notif and notif[0][3] & 3 == 3, f"{speed} notification EP 0x81 interrupt")
    data_alts = [x for x in d if x[1] == 4 and x[2] == 1]
    ok(len(data_alts) == 2 and data_alts[0][3] == 0 and data_alts[0][4] == 0 and data_alts[1][3] == 1 and data_alts[1][4] == 2,
       f"{speed} data interface alt0 (0 EP) + alt1 (2 EP)  [NCM 1.0 sec 5.3]")
    ok(all(x[5:8] == bytes([0x0A, 0, 1]) for x in data_alts), f"{speed} data interface class 0A protocol 01 (NTB)")
    bulk = [x for x in eps if x[3] & 3 == 2]
    ok(sorted(x[2] for x in bulk) == [0x02, 0x82], f"{speed} bulk EPs 0x02/0x82")
    ok(all(struct.unpack_from("<H", x, 4)[0] == want_mps for x in bulk), f"{speed} bulk wMaxPacketSize {want_mps}")
    return mtu


config(fs, "FS")
mtu = config(hs, "HS")

# BOS + MS OS 2.0 platform capability
ok(bos[0] == 5 and bos[1] == 0x0F and struct.unpack_from("<H", bos, 2)[0] == len(bos) and bos[4] == 1, "BOS header")
cap = bos[5:]
ok(cap[0] == 28 and cap[1] == 0x10 and cap[2] == 0x05 and cap[3] == 0, "platform capability descriptor")
ok(uuid.UUID(bytes_le=bytes(cap[4:20])) == uuid.UUID("D8DD60DF-4589-4CC7-9CD2-659D9E648A9F"), "MS OS 2.0 platform UUID")
winver, setlen, vcode, alt = struct.unpack_from("<IHBB", cap, 20)
ok(winver == 0x06030000, "dwWindowsVersion 0x06030000 (Windows 8.1+)")
ok(setlen == len(ms), f"wMSOSDescriptorSetTotalLength {setlen} == set size {len(ms)}")
ok(alt == 0, "no alternate enumeration")
# MS OS 2.0 descriptor set
L, T, ver, tot = struct.unpack_from("<HHIH", ms, 0)
ok((L, T, ver, tot) == (10, 0, 0x06030000, len(ms)), "MS OS 2.0 set header")
L, T, cfgv, _, sublen = struct.unpack_from("<HHBBH", ms, 10)
ok((L, T, cfgv, sublen) == (8, 1, 0, len(ms) - 10), "configuration subset header (index 0)")
L, T, first, _, flen = struct.unpack_from("<HHBBH", ms, 18)
ok((L, T, first, flen) == (8, 2, 0, len(ms) - 18), "function subset header, first interface 0 (NCM)")
L, T = struct.unpack_from("<HH", ms, 26)
cid, scid = ms[30:38], ms[38:46]
ok((L, T) == (20, 3) and cid == b"WINNCM\0\0" and scid == bytes(8), "compatible ID WINNCM -> USB\\MS_COMP_WINNCM (UsbNcm INF)")
print(f"vendor code {vcode}; MS OS 2.0 set {len(ms)} B; HS MTU {mtu}")
print(f"{'PASS' if not fails else 'FAIL'} usb descriptors {n_ok} checks, {len(fails)} failures, elf {ELF.name}")
print("Structure only. Not enumeration, not driver binding, not a Windows/macOS test.")
sys.exit(1 if fails else 0)
