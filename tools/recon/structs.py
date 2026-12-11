"""Usage (game running, read-only via ReadProcessMemory): python -I tools/recon/structs.py XCore.XPawn.XReplicatedAnimatedSpeed Engine.Pawn.SpawnDefaultController   (full paths)
Read-only: print the fields of the given UScriptStructs / UFunctions (by full path)."""
import sys
sys.path.insert(0, __import__("os").path.dirname(__import__("os").path.abspath(__file__)))
import live
m = live.Mem(); objs = [o for o in m.objects() if o]; nm = live.Names(m, set(objs))
want = {w.lower() for w in sys.argv[1:]}
for p in objs:
    if nm.path(p).lower() not in want: continue
    print("==", nm.cls(p), nm.path(p))
    f = m.u32(p + 0x38)
    while f:
        print("   +0x%04X %4d %-18s %s" % (m.u32(f + 0x48), m.u32(f + 0x30), nm.cls(f), nm.short(f)))
        f = m.u32(f + 0x28)
