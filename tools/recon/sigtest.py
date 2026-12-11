"""Tests IDA-style signatures against BioShockInfinite.exe on disk (read-only).

For each signature: counts matches in .text and decodes the absolute operand at
`operand_offset` (an address in .data, at the exe's preferred base). A signature is usable
when every match decodes to the SAME address (inlined copies are fine).

Usage: python -I sigtest.py <path-to-exe>
"""
import re
import struct
import sys

import pefile

SIGS = [
    # (name, pattern, operand offset, expected RVA)
    ("GNames:FNameIsValid", "8B 0A 85 C9 78 ?? 3B 0D ?? ?? ?? ?? 7D ?? A1 ?? ?? ?? ?? 83 3C 88 00", 15, 0x13001B0),
    ("GNames:FNameInit", "A1 ?? ?? ?? ?? 8B D0 8B 3D ?? ?? ?? ?? 89 1C 8D", 9, 0x13001B0),
    ("GObjects:IndexCheck", "85 C9 78 ?? 3B 0D ?? ?? ?? ?? 7D ?? A1 ?? ?? ?? ?? 8B 04 88 F7 40 08", 13, 0x1311D54),
    ("GObjects:ClearSlot", "83 3D ?? ?? ?? ?? 00 75 ?? A1 ?? ?? ?? ?? 6A 01 C7 04 88 00 00 00 00", 10, 0x1311D54),
]


def to_regex(sig):
    parts = []
    for tok in sig.split():
        parts.append(b"." if tok in ("?", "??") else re.escape(bytes([int(tok, 16)])))
    return re.compile(b"".join(parts), re.DOTALL)


def main():
    pe = pefile.PE(sys.argv[1], fast_load=True)
    base = pe.OPTIONAL_HEADER.ImageBase
    text = next(s for s in pe.sections if s.Name.startswith(b".text"))
    data = text.get_data()
    ok_all = True
    for name, sig, op, expect in SIGS:
        hits = [m.start() for m in to_regex(sig).finditer(data)]
        addrs = {struct.unpack_from("<I", data, h + op)[0] - base for h in hits}
        ok = len(hits) > 0 and addrs == {expect}
        ok_all &= ok
        print("%-22s %3d match(es) -> %s  %s" % (
            name, len(hits), ", ".join("RVA 0x%X" % a for a in sorted(addrs)) or "-",
            "OK" if ok else "FAIL (expected RVA 0x%X)" % expect))
    sys.exit(0 if ok_all else 1)


if __name__ == "__main__":
    main()
