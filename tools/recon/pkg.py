#!/usr/bin/env python3
"""Offline reader for BioShock Infinite's cooked packages (.xxx): names, imports, exports.

Read-only. Run with `python -I`. Verified on Legacy Edition (Steam build 26635214) packages:
UE3 version 727 / licensee 75, chunk-compressed with LZO1X (compression flag 2). Only the
chunks that hold the name, import and export tables are unpacked (pure Python, no modules).

  pkg.py names <file.xxx> [substring ...]      names containing any substring (all if none)
  pkg.py exports <file.xxx> [substring ...]    exports: index, class, full path
  pkg.py has <dir-or-file> <name> [name ...]   which packages have ALL these names (exact)
"""
import os
import struct
import sys

TAG = 0x9E2A83C1


def lzo1x(src, expect):
    """LZO1X decompression (the algorithm of lzo1x_decompress_safe), bytes -> bytes."""
    out = bytearray()
    ip = 0
    n = len(src)

    def copy(dist, count):
        pos = len(out) - dist
        if pos < 0:
            raise ValueError("lzo: match before start")
        for _ in range(count):
            out.append(out[pos])
            pos += 1

    t = src[ip]
    state = "top"
    if t > 17:
        ip += 1
        t -= 17
        if t < 4:
            state = "match_next"
        else:
            out += src[ip:ip + t]
            ip += t
            state = "first_literal"
    while True:
        if state == "top":
            t = src[ip]
            ip += 1
            if t >= 16:
                state = "match"
                continue
            if t == 0:
                while src[ip] == 0:
                    t += 255
                    ip += 1
                t += 15 + src[ip]
                ip += 1
            out += src[ip:ip + t + 3]
            ip += t + 3
            state = "first_literal"
        if state == "first_literal":
            t = src[ip]
            ip += 1
            if t >= 16:
                state = "match"
            else:
                copy(1 + 0x0800 + (t >> 2) + (src[ip] << 2), 3)
                ip += 1
                state = "match_done"
        if state == "match":
            if t >= 64:
                dist = 1 + ((t >> 2) & 7) + (src[ip] << 3)
                ip += 1
                copy(dist, (t >> 5) - 1 + 2)
            elif t >= 32:
                t &= 31
                if t == 0:
                    while src[ip] == 0:
                        t += 255
                        ip += 1
                    t += 31 + src[ip]
                    ip += 1
                dist = 1 + (src[ip] >> 2) + (src[ip + 1] << 6)
                ip += 2
                copy(dist, t + 2)
            elif t >= 16:
                dist = (t & 8) << 11
                t &= 7
                if t == 0:
                    while src[ip] == 0:
                        t += 255
                        ip += 1
                    t += 7 + src[ip]
                    ip += 1
                dist += (src[ip] >> 2) + (src[ip + 1] << 6)
                ip += 2
                if dist == 0:
                    break  # end of stream
                copy(dist + 0x4000, t + 2)
            else:
                copy(1 + (t >> 2) + (src[ip] << 2), 2)
                ip += 1
            state = "match_done"
        if state == "match_done":
            t = src[ip - 2] & 3
            if t == 0:
                state = "top"
                continue
            state = "match_next"
        if state == "match_next":
            out += src[ip:ip + t]
            ip += t
            t = src[ip]
            ip += 1
            state = "match"
        if ip > n:
            raise ValueError("lzo: input overrun")
    if len(out) != expect:
        raise ValueError("lzo: got %d bytes, expected %d" % (len(out), expect))
    return bytes(out)


class Package:
    def __init__(self, path):
        self.path = path
        with open(path, "rb") as f:
            self.f = f
            head = f.read(4096)
            if len(head) < 64 or struct.unpack_from("<I", head, 0)[0] != TAG:
                raise ValueError("not a UE3 package")
            self.version, self.licensee = struct.unpack_from("<HH", head, 4)
            o = 8
            self.header_size, self.total_header = struct.unpack_from("<II", head, o)
            o += 8
            (slen,) = struct.unpack_from("<i", head, o)
            o += 4 + (slen if slen > 0 else -2 * slen)
            (self.flags, self.name_count, self.name_off, self.export_count, self.export_off,
             self.import_count, self.import_off, self.depends_off) = struct.unpack_from("<8I", head, o)
            o += 32
            o += 4  # unknown (0)
            o += 16  # GUID
            (gens,) = struct.unpack_from("<I", head, o)
            o += 4 + 12 * gens
            self.engine, self.cooker, self.compression, nchunks = struct.unpack_from("<4I", head, o)
            o += 16
            self.chunks = [struct.unpack_from("<4I", head, o + 16 * i) for i in range(nchunks)]
            self._cache = {}
            self._load_tables(f)

    def _chunk(self, f, i):
        if i in self._cache:
            return self._cache[i]
        uoff, usize, coff, csize = self.chunks[i]
        f.seek(coff)
        raw = f.read(csize)
        tag, block, ctotal, utotal = struct.unpack_from("<4I", raw, 0)
        if tag != TAG or utotal != usize:
            raise ValueError("bad chunk header")
        nblocks = (utotal + block - 1) // block
        sizes = [struct.unpack_from("<II", raw, 16 + 8 * b) for b in range(nblocks)]
        pos = 16 + 8 * nblocks
        out = bytearray()
        for cs, us in sizes:
            data = raw[pos:pos + cs]
            pos += cs
            if self.compression == 2:
                out += lzo1x(data, us)
            elif self.compression == 1:
                import zlib
                out += zlib.decompress(data)
            else:
                raise ValueError("compression flag %d not supported" % self.compression)
        self._cache[i] = bytes(out)
        return self._cache[i]

    def _read(self, f, off, size):
        """Bytes [off, off+size) of the UNCOMPRESSED package."""
        if not self.chunks:
            f.seek(off)
            return f.read(size)
        out = bytearray()
        for i, (uoff, usize, _, _) in enumerate(self.chunks):
            if off + size <= uoff or off >= uoff + usize:
                continue
            data = self._chunk(f, i)
            a = max(off, uoff) - uoff
            b = min(off + size, uoff + usize) - uoff
            out += data[a:b]
        return bytes(out)

    def _load_tables(self, f):
        end = self.total_header if self.total_header > self.export_off else self.depends_off
        blob = self._read(f, self.name_off, end - self.name_off)
        base = self.name_off
        o = 0
        self.names = []
        for _ in range(self.name_count):
            (n,) = struct.unpack_from("<i", blob, o)
            o += 4
            if n >= 0:
                s = blob[o:o + n - 1].decode("latin-1")
                o += n
            else:
                s = blob[o:o + (-n - 1) * 2].decode("utf-16-le")
                o += -n * 2
            o += 8  # name flags (u64)
            self.names.append(s)
        # Imports: class package (FName), class name (FName), outer (i32), object name (FName).
        o = self.import_off - base
        self.imports = []
        for _ in range(self.import_count):
            cp, _, cn, _, outer, on, onum = struct.unpack_from("<iiiiiii", blob, o)
            o += 28
            self.imports.append((self.names[cn], outer, self._nm(on, onum)))
        # Exports on this build: class, super, outer (i32 each), object name (FName), archetype
        # (i32), object flags (u64), serial size, serial offset, export flags, then a u32 that is
        # 0 for ordinary exports (entry ends: 48 bytes). Non-zero (forced exports): a TArray<i32>
        # of net object counts, the package GUID (16) and the package flags (4) follow.
        o = self.export_off - base
        self.exports = []
        for _ in range(self.export_count):
            cls, sup, outer, on, onum, arch = struct.unpack_from("<iiiiii", blob, o)
            ssize, soff, eflags, more = struct.unpack_from("<iiIi", blob, o + 32)
            o += 48
            if more:
                (ncount,) = struct.unpack_from("<i", blob, o)
                if ncount < 0 or ncount > 64:
                    raise ValueError("export table: unexpected entry layout")
                o += 4 + 4 * ncount + 16 + 4
            self.exports.append((cls, outer, self._nm(on, onum), ssize, soff))
        self.exports_end = o + base

    def _nm(self, idx, num):
        s = self.names[idx] if 0 <= idx < len(self.names) else "?%d" % idx
        return s if num == 0 else "%s_%d" % (s, num - 1)

    def obj_name(self, ref):
        if ref > 0:
            return self.exports[ref - 1][2]
        if ref < 0:
            return self.imports[-ref - 1][2]
        return ""

    def obj_path(self, ref, depth=0):
        if ref == 0 or depth > 32:
            return ""
        if ref > 0:
            _, outer, name, _, _ = self.exports[ref - 1]
        else:
            _, outer, name = self.imports[-ref - 1]
        p = self.obj_path(outer, depth + 1)
        return (p + "." if p else "") + name

    def export_class(self, i):
        cls = self.exports[i][0]
        return self.obj_name(cls) if cls else "Class"


def files(arg):
    if os.path.isdir(arg):
        return sorted(os.path.join(arg, n) for n in os.listdir(arg) if n.lower().endswith(".xxx"))
    return [arg]


def main(argv):
    if len(argv) < 3:
        print(__doc__)
        return 2
    cmd, target, subs = argv[1], argv[2], argv[3:]
    if cmd == "has":
        for path in files(target):
            try:
                p = Package(path)
            except Exception as e:  # noqa: BLE001 (report and go on: a scan of many packages)
                print("%s: ERROR %s" % (os.path.basename(path), e))
                continue
            names = set(p.names)
            if all(s in names for s in subs):
                print(os.path.basename(path))
        return 0
    p = Package(target)
    if cmd == "names":
        for n in p.names:
            if not subs or any(s.lower() in n.lower() for s in subs):
                print(n)
    elif cmd == "exports":
        for i in range(len(p.exports)):
            line = "%5d %-36s %s" % (i + 1, p.export_class(i), p.obj_path(i + 1))
            if not subs or any(s.lower() in line.lower() for s in subs):
                print(line)
    else:
        print(__doc__)
        return 2
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
