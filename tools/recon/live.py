"""Read-only external inspector for a running BioShockInfinite.exe (ReadProcessMemory).

Usage: python -I live.py <command> [args]
  objects N [START]   raw dump of N UObjects from GObjects (dwords + interpretations)
  find NAME           list objects whose FName is NAME, with raw header dwords
  props PATTERN [DUMP] print the reflected fields of every object whose full path contains
                      PATTERN (case-insensitive; "=PATH" = exactly that object), using the offsets in ClassDump.txt (DUMP,
                      default: next to the game exe). Objects/components/arrays of objects are
                      shown by name. Needs IT_OBJ_NAME/OUTER/CLASS offsets (defaults: the
                      calibrated Infinite layout 0x18/0x14/0x20).
Addresses come from the mod's log (GNames/GObjects RVAs) and are passed via env or defaults.
Never writes to the game.
"""
import ctypes
import ctypes.wintypes as wt
import os
import struct
import sys

PROCESS_VM_READ = 0x0010
PROCESS_QUERY_INFORMATION = 0x0400
k32 = ctypes.WinDLL("kernel32", use_last_error=True)
psapi = ctypes.WinDLL("psapi", use_last_error=True)

GNAMES_RVA = int(os.environ.get("IT_GNAMES_RVA", "0x13001B0"), 16)
GOBJECTS_RVA = int(os.environ.get("IT_GOBJECTS_RVA", "0x1311D54"), 16)
NAME_STR_OFF = int(os.environ.get("IT_NAME_STR_OFF", "0x10"), 16)


def find_pid(exe="bioshockinfinite.exe"):
    arr = (wt.DWORD * 4096)()
    needed = wt.DWORD()
    psapi.EnumProcesses(arr, ctypes.sizeof(arr), ctypes.byref(needed))
    for pid in arr[: needed.value // 4]:
        h = k32.OpenProcess(PROCESS_QUERY_INFORMATION | PROCESS_VM_READ, False, pid)
        if not h:
            continue
        buf = ctypes.create_unicode_buffer(260)
        size = wt.DWORD(260)
        if k32.QueryFullProcessImageNameW(h, 0, buf, ctypes.byref(size)) and buf.value.lower().endswith(exe):
            return pid, h
        k32.CloseHandle(h)
    sys.exit("game not running")


def module_base(h):
    mods = (ctypes.c_void_p * 1024)()
    needed = wt.DWORD()
    psapi.EnumProcessModulesEx(h, mods, ctypes.sizeof(mods), ctypes.byref(needed), 0x01)  # 32-bit
    return mods[0]


class Mem:
    def __init__(self):
        self.pid, self.h = find_pid()
        self.base = module_base(self.h)
        self._names = {}

    def read(self, addr, n):
        buf = ctypes.create_string_buffer(n)
        got = ctypes.c_size_t()
        if not addr or not k32.ReadProcessMemory(self.h, ctypes.c_void_p(addr), buf, n, ctypes.byref(got)):
            return None
        return buf.raw[: got.value]

    def u32(self, addr):
        b = self.read(addr, 4)
        return struct.unpack("<I", b)[0] if b else None

    def arr(self, rva):
        b = self.read(self.base + rva, 12)
        return struct.unpack("<III", b)

    def name(self, idx):
        if idx in self._names:
            return self._names[idx]
        data, num, _ = self.arr(GNAMES_RVA)
        s = None
        if 0 <= idx < num:
            e = self.u32(data + 4 * idx)
            raw = self.read(e + NAME_STR_OFF, 128) if e else None
            if raw:
                s = raw.split(b"\0", 1)[0].decode("latin-1")
        self._names[idx] = s
        return s

    def objects(self):
        data, num, _ = self.arr(GOBJECTS_RVA)
        raw = self.read(data, num * 4)
        return list(struct.unpack("<%dI" % num, raw))


OBJ_NAME = int(os.environ.get("IT_OBJ_NAME", "0x18"), 16)
OBJ_OUTER = int(os.environ.get("IT_OBJ_OUTER", "0x14"), 16)
OBJ_CLASS = int(os.environ.get("IT_OBJ_CLASS", "0x20"), 16)
DEFAULT_DUMP = r"C:\Program Files (x86)\Steam\steamapps\common\BioShock Infinite\Binaries\Win32\ClassDump.txt"


def load_classes(path):
    """ClassDump.txt -> {short class name: (super short name, [(offset, size, type, name)])}."""
    import re
    classes, cur = {}, None
    head = re.compile(r"^class (\S+?)\.(\S+)(?: : (\S+))?")
    field = re.compile(r"^\s+\+0x([0-9A-Fa-f]+)\s+(\d+)\s+(\w+)\s+(\w+)")
    with open(path, encoding="utf-8", errors="replace") as f:
        for line in f:
            h = head.match(line)
            if h:
                cur = h.group(2)
                classes.setdefault(cur, (h.group(3), []))
                continue
            fm = field.match(line)
            if fm and cur:
                classes[cur][1].append((int(fm.group(1), 16), int(fm.group(2)), fm.group(3), fm.group(4)))
    return classes


class Names:
    def __init__(self, m, objset):
        self.m, self.objset = m, objset

    def short(self, p):
        b = self.m.read(p + OBJ_NAME, 8)
        if not b:
            return None
        idx, num = struct.unpack("<ii", b)
        n = self.m.name(idx)
        return n if not num else "%s_%d" % (n, num - 1)

    def path(self, p):
        parts, q = [], p
        for _ in range(16):
            if not q or q not in self.objset:
                break
            parts.append(self.short(q) or "?")
            q = self.m.u32(q + OBJ_OUTER)
        return ".".join(reversed(parts))

    def cls(self, p):
        c = self.m.u32(p + OBJ_CLASS)
        return self.short(c) if c in self.objset else None

    def full(self, p):
        if not p:
            return "None"
        if p not in self.objset:
            return "%08X (not an object)" % p
        return "%s %s" % (self.cls(p), self.path(p))


def print_props(m, objset, p, classes):
    nm = Names(m, objset)
    print("== %s @%08X" % (nm.full(p), p))
    c, seen = nm.cls(p), set()
    while c and c in classes and c not in seen:
        seen.add(c)
        sup, fields = classes[c]
        for off, size, typ, name in fields:
            raw = m.read(p + off, max(size, 4) if typ != "ArrayProperty" else 12)
            if not raw:
                continue
            if typ in ("ObjectProperty", "ComponentProperty", "ClassProperty"):
                val = nm.full(struct.unpack_from("<I", raw)[0])
            elif typ == "ArrayProperty":
                data, num, mx = struct.unpack_from("<IiI", raw)
                val = "num %d" % num
                if 0 < num <= 64 and data:
                    elems = m.read(data, 4 * num)
                    ptrs = struct.unpack("<%dI" % num, elems) if elems else ()
                    if ptrs and all(q in objset or q == 0 for q in ptrs):
                        val += " [" + ", ".join(nm.full(q) for q in ptrs[:12]) + "]"
            elif typ == "NameProperty":
                idx, num = struct.unpack_from("<ii", raw)
                val = (m.name(idx) or "?") + ("" if not num else "_%d" % (num - 1))
            elif typ == "FloatProperty":
                val = "%g" % struct.unpack_from("<f", raw)[0]
            elif typ == "IntProperty":
                val = str(struct.unpack_from("<i", raw)[0])
            elif typ in ("BoolProperty",):
                val = "0x%08X (bitfield)" % struct.unpack_from("<I", raw)[0]
            elif typ == "ByteProperty":
                val = str(raw[0])
            else:
                continue  # structs, strings, delegates: skip
            print("  %-10s +0x%04X %-18s %-40s %s" % (c, off, typ, name, val))
        c = sup


def describe(m, objset, v):
    tags = []
    if v in objset:
        tags.append("OBJ")
    n = m.name(v) if v < 200000 else None
    if n:
        tags.append('name="%s"' % n)
    return " ".join(tags)


def dump_obj(m, objset, idx, p, size=0x60):
    raw = m.read(p, size)
    print("[%d] @%08X" % (idx, p))
    if not raw:
        print("   unreadable")
        return
    for off in range(0, size, 4):
        v = struct.unpack_from("<I", raw, off)[0]
        print("   +0x%02X %08X %s" % (off, v, describe(m, objset, v)))


def main():
    m = Mem()
    objs = m.objects()
    objset = set(o for o in objs if o)
    print("pid %d base %08X  objects %d" % (m.pid, m.base, len(objs)))
    cmd = sys.argv[1] if len(sys.argv) > 1 else "objects"
    if cmd == "objects":
        n = int(sys.argv[2]) if len(sys.argv) > 2 else 4
        start = int(sys.argv[3]) if len(sys.argv) > 3 else 0
        for i in range(start, start + n):
            if objs[i]:
                dump_obj(m, objset, i, objs[i])
    elif cmd == "props":
        pattern = sys.argv[2].lower()
        exact = pattern.startswith("=")  # "=Pkg.Obj": that object only
        pattern = pattern.lstrip("=")
        classes = load_classes(sys.argv[3] if len(sys.argv) > 3 else DEFAULT_DUMP)
        nm = Names(m, objset)
        hits = 0
        for p in objs:
            path = nm.path(p).lower() if p else ""
            if p and (path == pattern if exact else pattern in path):
                print_props(m, objset, p, classes)
                hits += 1
                if hits >= 8:
                    print("(stopping after 8 objects)")
                    break
    elif cmd == "find":
        target = sys.argv[2]
        off = int(os.environ.get("IT_NAME_OFF", "0"), 16)
        hits = 0
        for i, p in enumerate(objs):
            if not p:
                continue
            b = m.read(p + off, 4)
            if b and m.name(struct.unpack("<I", b)[0]) == target:
                dump_obj(m, objset, i, p)
                hits += 1
                if hits >= 4:
                    break


if __name__ == "__main__":
    main()
