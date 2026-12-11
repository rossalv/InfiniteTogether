"""Usage (game running, read-only via ReadProcessMemory): python -I tools/recon/natives.py Actor,Pawn "Set|Spawn"   (classes comma-separated, regex on function name)
Read-only: list functions of the given classes with FunctionFlags and iNative
(UFunction +0x70 flags, +0x74 WORD iNative; verified against Spawn/SetSkeletalMesh/SetLocation)."""
import struct, sys, re
sys.path.insert(0, __import__("os").path.dirname(__import__("os").path.abspath(__file__)))
import live
NAME, CLASS, OUTER = 0x18, 0x20, 0x14
m = live.Mem()
objs = [o for o in m.objects() if o]
def nm(p):
    b = m.read(p + NAME, 4); return m.name(struct.unpack("<I", b)[0]) if b else None
def u32(p): return m.u32(p)
classes = set(sys.argv[1].split(","))
pat = re.compile(sys.argv[2], re.I)
func_cls = None
for p in objs:
    if nm(p) == "Function" and nm(u32(p + OUTER)) == "Core":
        func_cls = p; break
for p in objs:
    if u32(p + CLASS) != func_cls: continue
    outer = u32(p + OUTER)
    if nm(outer) not in classes: continue
    n = nm(p)
    if not pat.search(n): continue
    flags = u32(p + 0x70); inat = u32(p + 0x74) & 0xFFFF
    np_ = m.read(p + 0x81, 1)[0]
    print(f"{nm(outer)}.{n:40s} flags={flags:08X} native={'yes' if flags & 0x400 else 'no '} iNative={inat:4d} parms={np_}")
