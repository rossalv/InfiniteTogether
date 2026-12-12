"""Usage (game running, read-only): python -I tools/recon/combatrec.py <out.csv> [seconds]
Records every live XPawn in a level (players, AI, Elizabeth) every 100 ms: name, class,
controller, location, Health, XHealth, XShield. The pawn list is rescanned every 8 s (a scan of ~120k objects takes seconds).
Offsets come from reflection (CL 29795): Pawn.Controller +0x218, Pawn.Health +0x2AC,
XPawn.XHealth +0x25FC, XHealthMax +0x2600, XShield +0x2604, Actor.XPrivateLocalLocation
+0x44 (all read once by name through the mod's 'get' command on 2026-12-12).
Never writes to the game."""
import os, struct, sys, time
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import live

out_path = sys.argv[1]
seconds = float(sys.argv[2]) if len(sys.argv) > 2 else 900
m = live.Mem()


def scan():
    objs = [o for o in m.objects() if o]
    nm = live.Names(m, set(objs))
    xpawn = next((p for p in objs if nm.short(p) == "XPawn" and nm.cls(p) == "Class"), 0)
    pawns = []
    for p in objs:
        c = m.u32(p + 0x20)
        n = nm.short(p) or ""
        if n.startswith("Default__"): continue
        k, depth = c, 0
        while k and depth < 16 and k != xpawn:
            k = m.u32(k + 0x34); depth += 1
        if k != xpawn or not xpawn: continue
        if "PersistentLevel" not in nm.full(p): continue
        pawns.append((p, n, nm.short(c)))
    return pawns, nm


t0 = time.time(); last_scan = 0; pawns = []; nm = None
with open(out_path, "w", buffering=1) as f:
    f.write("t,pawn,class,controller,x,y,z,health,xhealth,xhealthmax,xshield\n")
    while time.time() - t0 < seconds:
        now = time.time()
        if now - last_scan > 8.0:
            try:
                pawns, nm = scan()
            except Exception as e:  # game closing / loading
                print("scan failed:", e); time.sleep(1); continue
            last_scan = time.time()
        for p, n, cn in pawns:
            try:
                ctrl = m.u32(p + 0x218)
                x, y, z = struct.unpack("<3f", m.read(p + 0x44, 12))
                h = struct.unpack("<f", m.read(p + 0x2AC, 4))[0]
                xh, xhm, xs = struct.unpack("<3f", m.read(p + 0x25FC, 12))
                cname = (nm.short(ctrl) if ctrl else "None") or "?"
                f.write(f"{now - t0:.2f},{n},{cn},{cname},{x:.0f},{y:.0f},{z:.0f},{h:.0f},{xh:.1f},{xhm:.0f},{xs:.1f}\n")
            except Exception:
                pass
        time.sleep(0.1)
