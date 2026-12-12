"""Usage (game running, read-only): python -I tools/recon/funcs.py <func-regex> [class-regex] [--params]
Lists UFunctions in ALL loaded classes whose name matches, with iNative (0 = callable via
ProcessEvent) and, with --params, their parameters (name, type, offset)."""
import re, struct, sys, os
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import live
m = live.Mem(); objs = [o for o in m.objects() if o]; nm = live.Names(m, set(objs))
fpat = re.compile(sys.argv[1], re.I)
cpat = re.compile(sys.argv[2], re.I) if len(sys.argv) > 2 and not sys.argv[2].startswith("--") else None
show = "--params" in sys.argv
func_cls = next(p for p in objs if nm.short(p) == "Function" and nm.short(m.u32(p + 0x14)) == "Core")
for p in objs:
    if m.u32(p + 0x20) != func_cls: continue
    n = nm.short(p)
    if not n or not fpat.search(n): continue
    outer = m.u32(p + 0x14); cn = nm.short(outer) or "?"
    if cpat and not cpat.search(cn): continue
    flags = m.u32(p + 0x70); inat = m.u32(p + 0x74) & 0xFFFF
    psz = struct.unpack("<H", m.read(p + 0x82, 2))[0]
    print(f"{cn}.{n}  flags={flags:08X} native={'Y' if flags & 0x400 else 'n'} iNative={inat} parms={psz}")
    if show:
        f = m.u32(p + 0x38)
        while f:
            off = m.u32(f + 0x48)
            if off < psz:
                print("      +0x%04X %3d %-18s %s" % (off, m.u32(f + 0x30), nm.cls(f), nm.short(f)))
            f = m.u32(f + 0x28)
