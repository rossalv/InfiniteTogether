"""Read-only: sample an actor's location at high rate and report how evenly it moves.

Usage: python -I tools/recon/track.py NAME [SECONDS]
  NAME     object name with its number, e.g. SkeletalMeshActorSpawnable_2, or a full path
           (Level.TheWorld.PersistentLevel.Name_N): short names repeat across levels
Prints speed statistics over distinct positions (one per game frame). Used to check the
network puppet's smoothing (PLAN.md Phase 4 step 4). Location is Actor.XPrivateLocalLocation
at +0x44 (docs/offsets.md, CL 29795).
"""
import math, struct, sys, time
sys.path.insert(0, __import__("os").path.dirname(__import__("os").path.abspath(__file__)))
import live

want = sys.argv[1]
secs = float(sys.argv[2]) if len(sys.argv) > 2 else 3.0
path = want if "." in want else None
base, _, num = want.rpartition(".")[2].rpartition("_")
m = live.Mem()
objs = m.objects()
names = live.Names(m, set(objs))
actor = None
for o in objs:
    if not o:
        continue
    b = m.read(o + 0x18, 8)
    if not b:
        continue
    n, k = struct.unpack("<II", b)
    if k == int(num) + 1 and m.name(n) == base and (not path or names.path(o) == path):
        actor = o
        break
if not actor:
    sys.exit("not found: " + want)
pts = []
t0 = time.perf_counter()
while time.perf_counter() - t0 < secs:
    b = m.read(actor + 0x44, 24)
    if not b:
        sys.exit("actor memory unreadable (destroyed?)")
    p = struct.unpack("<3f3i", b)
    t = time.perf_counter() - t0
    if not pts or pts[-1][1:] != p:
        pts.append((t,) + p)
    time.sleep(0.001)
print("%d distinct poses in %.1f s (%.1f per second)" % (len(pts), secs, len(pts) / secs))
if len(pts) < 3:
    sys.exit("not moving")
steps = [math.dist(a[1:4], b[1:4]) for a, b in zip(pts, pts[1:])]
dts = [b[0] - a[0] for a, b in zip(pts, pts[1:])]
speeds = sorted(s / dt for s, dt in zip(steps, dts) if dt > 0)
mean = sum(steps) / len(steps)
sd = math.sqrt(sum((s - mean) ** 2 for s in steps) / len(steps))
xs = [p[1] for p in pts]; ys = [p[2] for p in pts]
print("step per pose: mean %.2f  sd %.2f  min %.2f  max %.2f units" % (mean, sd, min(steps), max(steps)))
print("path length %.0f units -> %.0f units/s; median speed %.0f" %
      (sum(steps), sum(steps) / (pts[-1][0] - pts[0][0]), speeds[len(speeds) // 2]))
print("x %.0f..%.0f  y %.0f..%.0f  z %.1f  yaw %d..%d" %
      (min(xs), max(xs), min(ys), max(ys), pts[-1][3], min(p[5] & 0xFFFF for p in pts), max(p[5] & 0xFFFF for p in pts)))
big = [(round(a[0], 3), round(s, 1)) for a, s in zip(pts, steps) if s > 2.5 * mean or s < 0.3 * mean]
print("uneven steps (>2.5x or <0.3x mean): %d %s" % (len(big), big[:10]))
