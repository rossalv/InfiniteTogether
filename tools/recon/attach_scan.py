"""Usage (game running, read-only via ReadProcessMemory): python -I tools/recon/attach_scan.py
Read-only: list XActorAttachment instances with mesh and owner."""
import struct, sys
sys.path.insert(0, __import__("os").path.dirname(__import__("os").path.abspath(__file__)))
import live
m = live.Mem(); objs = [o for o in m.objects() if o]; objset = set(objs)
nm = live.Names(m, objset)
for p in objs:
    if nm.cls(p) != "XActorAttachment" or "Default__" in nm.path(p): continue
    mesh = m.u32(p + 0x200); owner = m.u32(p + 0x8C); smesh = m.u32(p + 0x204)
    print(nm.path(p), "| mesh", nm.full(mesh) if mesh else "-", "| static", nm.full(smesh) if smesh else "-", "| owner", nm.full(owner))
