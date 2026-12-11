"""Read-only external inspector for a running BioShockInfinite.exe (ReadProcessMemory).

Usage: python -I live.py <command> [args]
  objects N [START]   raw dump of N UObjects from GObjects (dwords + interpretations)
  find NAME           list objects whose FName is NAME, with raw header dwords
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
