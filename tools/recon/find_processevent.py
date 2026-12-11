"""Finds UObject::ProcessEvent in the running game (read-only, ReadProcessMemory).

Derivation (no RTTI in this exe, so no names to go by):
  1. The UObject vtable = vtable of Core.Default__Object; the AActor vtable = Engine.Default__Actor.
  2. UE3's ProcessEvent builds an FFrame whose locals are sized at runtime, so it calls the
     MSVC stack probe (_alloca_probe / _chkstk) early in its body.
  3. UE3 AActor overrides ProcessEvent (it rejects events before BeginPlay), so at the right
     slot the Actor vtable points to a DIFFERENT function that also tail-calls the UObject one.
Prints every UObject vtable slot whose function probes the stack, plus whether Actor overrides
it and whether Actor's override calls the UObject function.

Usage: python -I find_processevent.py   (game must be running, main menu is enough)
"""
import re
import struct
import sys

sys.path.insert(0, __import__("os").path.dirname(__file__))
from live import Mem  # noqa: E402

NAME_OFF, CLASS_OFF, OUTER_OFF = 0x18, 0x20, 0x14
VT_SLOTS = 160
BODY = 0x600  # max bytes of each function to inspect (cut at int3 padding)

# MSVC x86 _alloca_probe/_chkstk prologue (several CRT versions).
PROBE_RE = re.compile(rb"\x51\x8D\x4C\x24\x04\x2B\xC8\x1B\xC0\xF7\xD0\x23\xC8\x8B\xC4\x25\x00\xF0\xFF\xFF")


def main():
    m = Mem()
    objs = m.objects()

    def full(p):
        n = m.name(m.u32(p + NAME_OFF))
        o = m.u32(p + OUTER_OFF)
        return (m.name(m.u32(o + NAME_OFF)) + "." + n) if o else n

    want = {"Core.Default__Object": None, "Engine.Default__Actor": None}
    for p in objs:
        if not p:
            continue
        n = m.name(m.u32(p + NAME_OFF))
        if n in ("Default__Object", "Default__Actor"):
            f = full(p)
            if f in want:
                want[f] = p
    print({k: hex(v) if v else None for k, v in want.items()})
    if not all(want.values()):
        sys.exit("CDOs not found")

    # Locate the stack probe in the exe's code.
    import pefile  # only to get .text bounds from the in-memory headers
    hdr = m.read(m.base, 0x1000)
    pe = pefile.PE(data=hdr, fast_load=True)
    text = next(s for s in pe.sections if s.Name.startswith(b".text"))
    tstart, tsize = m.base + text.VirtualAddress, text.Misc_VirtualSize
    code = b"".join(m.read(tstart + o, min(0x100000, tsize - o)) for o in range(0, tsize, 0x100000))
    probes = [tstart + x.start() for x in PROBE_RE.finditer(code)]
    print("stack probe(s):", [hex(p - m.base) for p in probes])

    def body(addr):
        o = addr - tstart
        if not 0 <= o < tsize:
            return b""
        b = code[o:o + BODY]
        cut = b.find(b"\xCC\xCC")  # MSVC pads between functions with int3
        return b[:cut] if cut > 0 else b

    def calls(addr):
        b, out = body(addr), set()
        for i in range(len(b) - 5):
            if b[i] in (0xE8, 0xE9):
                out.add(addr + i + 5 + struct.unpack_from("<i", b, i + 1)[0])
        return out

    vo = struct.unpack("<%dI" % VT_SLOTS, m.read(m.u32(want["Core.Default__Object"]), 4 * VT_SLOTS))
    va = struct.unpack("<%dI" % VT_SLOTS, m.read(m.u32(want["Engine.Default__Actor"]), 4 * VT_SLOTS))
    for i, (fo, fa) in enumerate(zip(vo, va)):
        if not (tstart <= fo < tstart + tsize):
            print("vtable ends at slot %d" % i)
            break
        if calls(fo) & set(probes):
            over = fa != fo
            chain = over and fo in calls(fa)
            print("slot %3d (+0x%03X)  UObject fn RVA 0x%X  probes stack  actor-override=%s%s" % (
                i, 4 * i, fo - m.base, over, "  ACTOR CALLS UOBJECT FN <- ProcessEvent?" if chain else ""))
            print("    bytes:", body(fo)[:24].hex(" "))


if __name__ == "__main__":
    main()
