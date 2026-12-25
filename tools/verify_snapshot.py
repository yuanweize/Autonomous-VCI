#!/usr/bin/env python3
"""Check exact public board/electrical hashes; optional integrity manifest."""
import hashlib, pathlib, sys
root=pathlib.Path(__file__).resolve().parents[1]
c=root/"integration/candidates/I4-E5-M4"
def sha(p): return hashlib.sha256(p.read_bytes()).hexdigest()
expected={
 "integration/board/i4.kicad_pcb":"bfe6cb254f51b77f799079a970da4653c1c5bde7725cd220cd322ca711eafb30",
 "logs/e5-r18/i4.kicad_pcb":"5871a0f9b78a256f4f65ef38fb7e49382c4a61bfd7fc2958dbde2ad20ca8f488",
 "logs/e5-r19/i4.kicad_pcb":"bfe6cb254f51b77f799079a970da4653c1c5bde7725cd220cd322ca711eafb30",
 "integration/board/i4.kicad_sch":"0e03d7aadbacbc8c8a547843b9c94f9e2d25737e936d8f4db50bd684f787d439",
 "logs/e5-r19/fingerprint-r18.txt":"d215c139910f31dde0ed4695a98551b1cd2217fcb23e79302386d85cb97a2eb6",
 "logs/e5-r19/fingerprint-r19.txt":"d215c139910f31dde0ed4695a98551b1cd2217fcb23e79302386d85cb97a2eb6"}
for f,h in expected.items():
 assert sha(c/f)==h, f
print("PASS: exact r19 CAD, r18 electrical baseline, schematic and fingerprints")
if "--board-only" not in sys.argv:
 for row in (root/"PUBLIC-SHA256SUMS").read_text().splitlines():
  h,p=row.split("  ",1)
  assert sha(root/p)==h,p
 print("PASS: curated manifest")
