"""Usage (game running, read-only): python -I tools/recon/classes.py [class-regex] [--list]
Counts live, non-default objects by class (optionally filtered), with --list their paths."""
import re, sys, os
from collections import Counter, defaultdict
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import live
m = live.Mem(); objs = [o for o in m.objects() if o]; nm = live.Names(m, set(objs))
pat = re.compile(sys.argv[1], re.I) if len(sys.argv) > 1 and not sys.argv[1].startswith("--") else None
by = defaultdict(list)
for p in objs:
    n = nm.short(p) or ""
    if n.startswith("Default__"): continue
    c = nm.cls(p) or "?"
    if pat and not pat.search(c): continue
    by[c].append(p)
for c, ps in sorted(by.items(), key=lambda kv: -len(kv[1])):
    print(f"{len(ps):6} {c}")
    if "--list" in sys.argv:
        for p in ps[:40]: print("         ", nm.full(p))
