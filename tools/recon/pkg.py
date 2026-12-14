#!/usr/bin/env python3
"""Offline reader for BioShock Infinite's cooked packages (.xxx): names, imports, exports,
tagged properties, and the script packages' classes, functions, enums and bytecode references.

Read-only. Run with `python -I`. Verified on Legacy Edition (Steam build 26635214, CL 29795)
packages: UE3 version 727 / licensee 75. Content packages are chunk-compressed with LZO1X
(compression flag 2); script packages (Core, Engine, XCore, ...) are "fully compressed": the
whole file is one compressed stream (tag, block size 0x20000, sizes, LZO blocks) that holds an
ordinary uncompressed package. Pure Python, no modules.

  pkg.py names <file> [substring ...]          names containing any substring (all if none)
  pkg.py exports <file> [substring ...]        exports: index, class, path (+ archetype)
  pkg.py has <dir-or-file> <name> [name ...]   which packages have ALL these names (exact)
  pkg.py find <dir-or-file> <regex> [class-regex]   exports whose full path matches, per package
  pkg.py props <file> <regex> [--depth N]      tagged properties of every export whose path matches
  pkg.py dump <file> [class-regex]             every export (or those of matching classes) + props
  pkg.py kismet <file> [path-regex] [op-regex] Kismet graph: ops, values, outputs -> inputs, vars
  pkg.py actors <file> [class-regex] [path-regex]  placed actors: archetype, location, props
  pkg.py class <Class> [member-regex]          script DB: parent chain, properties, functions
  pkg.py func <Class.Function> [...]           one function: flags, native index, params, refs
  pkg.py enum <regex>                          enums whose name matches, with their values
  pkg.py search <regex>                        classes/functions/properties/enums/consts by name
  pkg.py callers <name-regex>                  script functions whose bytecode references it

The script DB (classes, structs, enums, functions with iNative and bytecode references) is
built from Core, Engine, GFxUI, KynapseEngine and XCore (the online packages are skipped on
purpose) and cached as JSON in $IT_RECON_CACHE (default: <repo>/dist/recon-cache). The game
folder is $IT_GAME_DIR or the default Steam path. Tagged properties use the DB for array inner
types and struct layouts, with self-checking fallbacks (a struct is tried as a tagged list
first; an array's elements as tagged structs, then names, then object references).
"""
import json
import os
import re
import struct
import sys

TAG = 0x9E2A83C1
GAME_DIR = os.environ.get(
    "IT_GAME_DIR", r"C:\Program Files (x86)\Steam\steamapps\common\BioShock Infinite")
HERE = os.path.dirname(os.path.abspath(__file__))
CACHE = os.environ.get("IT_RECON_CACHE",
                       os.path.normpath(os.path.join(HERE, "..", "..", "dist", "recon-cache")))
# Script packages read into the DB. IpDrv and OnlineSubsystemSteamworks are online code and are
# deliberately left out (project rule: no online code).
SCRIPT_PACKAGES = ["Core", "Engine", "GFxUI", "KynapseEngine", "XCore"]

# UFunction flags (stock UE3).
FUNC = {0x1: "Final", 0x2: "Defined", 0x4: "Iterator", 0x8: "Latent", 0x10: "PreOperator",
        0x20: "Singular", 0x40: "Net", 0x80: "NetReliable", 0x100: "Simulated",
        0x200: "Exec", 0x400: "Native", 0x800: "Event", 0x1000: "Operator", 0x2000: "Static",
        0x4000: "HasOptionalParms", 0x8000: "Const", 0x20000: "Public", 0x40000: "Private",
        0x80000: "Protected", 0x100000: "Delegate", 0x200000: "NetServer",
        0x400000: "HasOutParms", 0x800000: "HasDefaults", 0x1000000: "NetClient",
        0x2000000: "DLLImport", 0x4000000: "K2Call", 0x8000000: "K2Override",
        0x10000000: "K2Pure"}
# Property flags (stock UE3, low 32 bits are the ones that matter here).
CPF = {0x1: "Edit", 0x2: "Const", 0x4: "Input", 0x8: "ExportObject", 0x10: "OptionalParm",
       0x20: "Net", 0x40: "EditFixedSize", 0x80: "Parm", 0x100: "OutParm",
       0x200: "SkipParm", 0x400: "ReturnParm", 0x800: "CoerceParm", 0x1000: "Native",
       0x2000: "Transient", 0x4000: "Config", 0x8000: "Localized", 0x20000: "EditConst",
       0x40000: "GlobalConfig", 0x80000: "Component", 0x100000: "AlwaysInit",
       0x200000: "DuplicateTransient", 0x400000: "NeedCtorLink", 0x800000: "NoExport",
       0x1000000: "NoImport", 0x2000000: "NoClear", 0x4000000: "EditInline",
       0x10000000: "EditInlineUse", 0x20000000: "Deprecated", 0x40000000: "DataBinding",
       0x80000000: "SerializeText"}

# Struct layouts serialized as raw bytes (not as tagged lists) in cooked data, by size.
BINARY_STRUCTS = {
    "Vector": ("<3f", ("X", "Y", "Z")),
    "Rotator": ("<3i", ("Pitch", "Yaw", "Roll")),
    "Vector2D": ("<2f", ("X", "Y")),
    "Vector4": ("<4f", ("X", "Y", "Z", "W")),
    "Plane": ("<4f", ("X", "Y", "Z", "W")),
    "Quat": ("<4f", ("X", "Y", "Z", "W")),
    "LinearColor": ("<4f", ("R", "G", "B", "A")),
    "Color": ("<4B", ("B", "G", "R", "A")),
    "IntPoint": ("<2i", ("X", "Y")),
    "Guid": ("<4I", ("A", "B", "C", "D")),
    "TwoVectors": ("<6f", ("v1X", "v1Y", "v1Z", "v2X", "v2Y", "v2Z")),
    "Box": ("<6fB", ("MinX", "MinY", "MinZ", "MaxX", "MaxY", "MaxZ", "IsValid")),
    "BoxSphereBounds": ("<7f", ("OX", "OY", "OZ", "EX", "EY", "EZ", "Radius")),
    "Matrix": ("<16f", tuple("m%d" % i for i in range(16))),
}


def lzo1x(src, expect):
    """LZO1X decompression (the algorithm of lzo1x_decompress_safe), bytes -> bytes."""
    out = bytearray()
    ip = 0
    n = len(src)

    def copy(dist, count):
        pos = len(out) - dist
        if pos < 0:
            raise ValueError("lzo: match before start")
        if dist >= count:
            out.extend(out[pos:pos + count])
        else:  # overlapping match: the pattern repeats with period dist
            seg = bytes(out[pos:])
            out.extend((seg * (count // dist + 1))[:count])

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


def inflate_stream(raw, compression):
    """One compressed stream: tag, block size, total compressed, total uncompressed, then
    (compressed, uncompressed) sizes per block and the blocks."""
    tag, block, _ctotal, utotal = struct.unpack_from("<4I", raw, 0)
    if tag != TAG:
        raise ValueError("bad compressed stream header")
    nblocks = (utotal + block - 1) // block
    sizes = [struct.unpack_from("<II", raw, 16 + 8 * b) for b in range(nblocks)]
    pos = 16 + 8 * nblocks
    out = bytearray()
    for cs, us in sizes:
        data = raw[pos:pos + cs]
        pos += cs
        if compression == 2:
            out += lzo1x(data, us)
        elif compression == 1:
            import zlib
            out += zlib.decompress(data)
        else:
            raise ValueError("compression flag %d not supported" % compression)
    if len(out) != utotal:
        raise ValueError("stream: got %d bytes, expected %d" % (len(out), utotal))
    return bytes(out)


class Export:
    __slots__ = ("cls", "sup", "outer", "name", "arch", "flags", "size", "off", "eflags")

    def __init__(self, cls, sup, outer, name, arch, flags, size, off, eflags):
        self.cls, self.sup, self.outer, self.name = cls, sup, outer, name
        self.arch, self.flags, self.size, self.off, self.eflags = arch, flags, size, off, eflags

    def __iter__(self):  # (cls, outer, name, size, off): the old tuple shape
        return iter((self.cls, self.outer, self.name, self.size, self.off))

    def __getitem__(self, i):
        return (self.cls, self.outer, self.name, self.size, self.off)[i]


class Package:
    def __init__(self, path):
        self.path = path
        self.pkgname = os.path.splitext(os.path.basename(path))[0]
        self._data = None
        self._cache = {}
        with open(path, "rb") as f:
            head = f.read(16)
            if len(head) < 16 or struct.unpack_from("<I", head, 0)[0] != TAG:
                raise ValueError("not a UE3 package")
            if struct.unpack_from("<I", head, 4)[0] == 0x20000:  # fully compressed (script)
                f.seek(0)
                self._data = inflate_stream(f.read(), 2)
                head = self._data[:65536]
            else:
                f.seek(0)
                head = f.read(65536)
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
            if self._data is not None:
                self.chunks = []
            self._f = f
            self._load_tables(f)
            if self._data is None and not self.chunks:
                f.seek(0)
                self._data = f.read()
        self._f = None

    # -- raw access ------------------------------------------------------------------------
    def _chunk(self, f, i):
        if i in self._cache:
            return self._cache[i]
        uoff, usize, coff, csize = self.chunks[i]
        f.seek(coff)
        raw = f.read(csize)
        data = inflate_stream(raw, self.compression)
        if len(data) != usize:
            raise ValueError("bad chunk size")
        self._cache[i] = data
        return data

    def _read(self, f, off, size):
        """Bytes [off, off+size) of the UNCOMPRESSED package."""
        if self._data is not None:
            return self._data[off:off + size]
        out = bytearray()
        for i, (uoff, usize, _, _) in enumerate(self.chunks):
            if off + size <= uoff or off >= uoff + usize:
                continue
            data = self._chunk(f, i)
            a = max(off, uoff) - uoff
            b = min(off + size, uoff + usize) - uoff
            out += data[a:b]
        return bytes(out)

    def read(self, off, size):
        if self._data is not None:
            return self._data[off:off + size]
        with open(self.path, "rb") as f:
            return self._read(f, off, size)

    def serial(self, i):
        """The serialized bytes of export i (0-based)."""
        e = self.exports[i]
        return self.read(e.off, e.size) if e.size > 0 else b""

    def _load_tables(self, f):
        end = self.total_header if self.total_header > self.export_off else self.depends_off
        if end <= self.export_off:
            end = self.export_off + 48 * self.export_count + 4096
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
        self.name_index = {}
        for i, s in enumerate(self.names):
            self.name_index.setdefault(s, i)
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
            (oflags,) = struct.unpack_from("<Q", blob, o + 24)
            ssize, soff, eflags, more = struct.unpack_from("<iiIi", blob, o + 32)
            o += 48
            if more:
                (ncount,) = struct.unpack_from("<i", blob, o)
                if ncount < 0 or ncount > 64:
                    raise ValueError("export table: unexpected entry layout")
                o += 4 + 4 * ncount + 16 + 4
            self.exports.append(Export(cls, sup, outer, self._nm(on, onum), arch, oflags,
                                       ssize, soff, eflags))
        self.exports_end = o + base
        self.none = self.name_index.get("None", -1)

    # -- names and paths -------------------------------------------------------------------
    def _nm(self, idx, num):
        s = self.names[idx] if 0 <= idx < len(self.names) else "?%d" % idx
        return s if num == 0 else "%s_%d" % (s, num - 1)

    def valid_ref(self, ref):
        return -len(self.imports) <= ref <= len(self.exports)

    def obj_name(self, ref):
        if ref > 0:
            return self.exports[ref - 1].name
        if ref < 0:
            return self.imports[-ref - 1][2]
        return ""

    def obj_path(self, ref, depth=0):
        """Path inside this package (exports) or the import's own full path."""
        if ref == 0 or depth > 64 or not self.valid_ref(ref):
            return "" if ref == 0 else "?ref%d" % ref
        if ref > 0:
            e = self.exports[ref - 1]
            outer, name = e.outer, e.name
        else:
            _, outer, name = self.imports[-ref - 1]
        p = self.obj_path(outer, depth + 1)
        return (p + "." if p else "") + name

    def ref_class(self, ref):
        if ref > 0:
            return self.export_class(ref - 1)
        if ref < 0:
            return self.imports[-ref - 1][0]
        return ""

    def full_path(self, ref):
        """The path GObjects would show: exports get this package's name in front, unless their
        outermost object is a (forced-export) package of its own."""
        if ref <= 0:
            return self.obj_path(ref)
        top = ref
        seen = 0
        while self.exports[top - 1].outer > 0 and seen < 64:
            top = self.exports[top - 1].outer
            seen += 1
        if self.export_class(top - 1) == "Package":
            return self.obj_path(ref)
        return self.pkgname + "." + self.obj_path(ref)

    def export_class(self, i):
        cls = self.exports[i].cls
        return self.obj_name(cls) if cls else "Class"

    def find_exports(self, pattern, cls_pattern=None):
        rx = re.compile(pattern, re.I)
        crx = re.compile(cls_pattern, re.I) if cls_pattern else None
        for i in range(len(self.exports)):
            path = self.full_path(i + 1)
            if rx.search(path) and (crx is None or crx.search(self.export_class(i))):
                yield i

    # -- tagged properties -----------------------------------------------------------------
    def props(self, i, db=None):
        """Tagged properties of export i: (prefix_bytes, [prop...]) or raises ValueError.
        A prop is a dict: name, type, index, value (and struct / enum when tagged)."""
        data = self.serial(i)
        cls = self.export_class(i)
        r = PropReader(self, data, db)
        # UObject: NetIndex (i32), then the tagged list. Components and some objects carry a
        # few more bytes first; find the first offset where a well-formed list starts.
        for start in (4, 0, 8, 12, 16, 20, 24, 28, 32):
            if start >= len(data):
                break
            try:
                props, end = r.tagged(start, len(data), cls)
                return data[:start], props, end, len(data)
            except (ValueError, struct.error, IndexError):
                continue
        raise ValueError("no tagged property list found")


class PropReader:
    def __init__(self, pkg, data, db):
        self.p = pkg
        self.d = data
        self.db = db

    def name(self, o):
        idx, num = struct.unpack_from("<ii", self.d, o)
        if not (0 <= idx < len(self.p.names)) or num < 0 or num > 1000000:
            raise ValueError("bad name")
        return self.p._nm(idx, num)

    def ref(self, v):
        if v == 0:
            return None
        if not self.p.valid_ref(v):
            raise ValueError("bad ref")
        return Ref(self.p, v)

    def fstring(self, o):
        (n,) = struct.unpack_from("<i", self.d, o)
        if n == 0:
            return "", o + 4
        if n > 0:
            if n > 65536:
                raise ValueError("bad string")
            s = self.d[o + 4:o + 4 + n]
            if len(s) != n or s[-1] != 0:
                raise ValueError("bad string")
            return s[:-1].decode("latin-1"), o + 4 + n
        n = -n
        if n > 65536:
            raise ValueError("bad string")
        s = self.d[o + 4:o + 4 + 2 * n]
        if len(s) != 2 * n:
            raise ValueError("bad string")
        return s[:-2].decode("utf-16-le", "replace"), o + 4 + 2 * n

    def tagged(self, o, end, owner):
        """A tagged property list from o, ending with None. Returns (props, offset after)."""
        out = []
        while True:
            if o + 8 > end:
                raise ValueError("no None")
            pname = self.name(o)
            if pname == "None":
                return out, o + 8
            ptype = self.name(o + 8)
            if not ptype.endswith("Property"):
                raise ValueError("bad type " + ptype)
            size, index = struct.unpack_from("<ii", self.d, o + 16)
            o += 24
            if size < 0 or index < 0 or index > 4096:
                raise ValueError("bad size")
            prop = {"name": pname, "type": ptype, "index": index}
            if ptype == "StructProperty":
                prop["struct"] = self.name(o)
                o += 8
            elif ptype == "BoolProperty":
                prop["value"] = bool(self.d[o])
                o += 1
                out.append(prop)
                continue
            elif ptype == "ByteProperty":
                prop["enum"] = self.name(o)
                o += 8
            if o + size > end:
                raise ValueError("value overruns")
            prop["value"] = self.value(ptype, o, size, owner, pname, prop)
            o += size
            out.append(prop)

    def value(self, ptype, o, size, owner, pname, prop):
        d = self.d
        if ptype == "IntProperty" and size == 4:
            return struct.unpack_from("<i", d, o)[0]
        if ptype == "FloatProperty" and size == 4:
            return struct.unpack_from("<f", d, o)[0]
        if ptype == "QwordProperty" and size == 8:
            return struct.unpack_from("<Q", d, o)[0]
        if ptype == "NameProperty" and size == 8:
            return self.name(o)
        if ptype == "StrProperty":
            s, e = self.fstring(o)
            if e != o + size:
                raise ValueError("bad string size")
            return s
        if ptype == "ByteProperty":
            if size == 8:
                return self.name(o)
            if size == 1:
                return d[o]
        if ptype in ("ObjectProperty", "ClassProperty", "ComponentProperty",
                     "InterfaceProperty") and size == 4:
            return self.ref(struct.unpack_from("<i", d, o)[0])
        if ptype == "DelegateProperty" and size == 12:
            return {"object": self.ref(struct.unpack_from("<i", d, o)[0]),
                    "function": self.name(o + 4)}
        if ptype == "StructProperty":
            return self.struct(prop.get("struct", ""), o, o + size, owner)
        if ptype == "ArrayProperty":
            return self.array(o, o + size, owner, pname)
        if ptype == "XWeakReferenceProperty" and size >= 17:
            v, e = self.weak(o)
            if e == o + size:
                return v
        if ptype == "XWeakReferenceProperty" and size == 4:
            try:
                return self.ref(struct.unpack_from("<i", d, o)[0])
            except ValueError:
                pass
        return Raw(d[o:o + size])

    def weak(self, o):
        """Irrational's XWeakReference: package FName, group FName, a byte; byte 0: the object's
        FName follows (25 bytes); byte 1: an i32 count and that many FNames (the path inside the
        package, e.g. TheWorld.PersistentLevel.<actor>). Returns (WeakRef or None, end)."""
        pk, grp, flag = self.name(o), self.name(o + 8), self.d[o + 16]
        if flag == 0:
            parts = [self.name(o + 17)]
            e = o + 25
        elif flag == 1:
            (n,) = struct.unpack_from("<i", self.d, o + 17)
            if n < 0 or n > 64:
                raise ValueError("bad weak ref")
            parts = [self.name(o + 21 + 8 * k) for k in range(n)]
            e = o + 21 + 8 * n
        else:
            raise ValueError("bad weak ref flag")
        path = [x for x in [pk, grp] + parts if x != "None"]
        return (WeakRef(".".join(path), flag) if path else None), e

    def struct(self, sname, o, end, owner):
        if end == o:
            return {}
        # Tagged first (it checks itself: names, types and exact length).
        try:
            props, e = self.tagged(o, end, sname)
            if e == end:
                return Struct(sname, props)
        except (ValueError, struct.error, IndexError):
            pass
        fmt = BINARY_STRUCTS.get(sname)
        if fmt and struct.calcsize(fmt[0]) == end - o:
            return BinStruct(sname, dict(zip(fmt[1], struct.unpack_from(fmt[0], self.d, o))))
        if self.db:  # a struct of binary members (all fixed size) laid out in order
            v = self.db.binary_struct(self, sname, o, end)
            if v is not None:
                return v
        return Raw(self.d[o:end], sname)

    def array(self, o, end, owner, pname):
        (count,) = struct.unpack_from("<i", self.d, o)
        o += 4
        if count < 0 or count > 1000000:
            raise ValueError("bad count")
        if count == 0:
            return []
        rest = end - o
        inner = self.db.array_inner(owner, pname) if self.db else None
        kind = inner.get("kind") if inner else None
        # Known inner type.
        if kind in ("ObjectProperty", "ClassProperty", "ComponentProperty",
                    "InterfaceProperty") and rest == 4 * count:
            try:
                return [self.ref(v) for v in struct.unpack_from("<%di" % count, self.d, o)]
            except ValueError:
                pass
        if kind == "IntProperty" and rest == 4 * count:
            return list(struct.unpack_from("<%di" % count, self.d, o))
        if kind == "FloatProperty" and rest == 4 * count:
            return list(struct.unpack_from("<%df" % count, self.d, o))
        if kind == "ByteProperty" and rest == count:
            return list(self.d[o:end])
        if kind == "ByteProperty" and rest == 8 * count:
            try:
                return [self.name(o + 8 * k) for k in range(count)]
            except ValueError:
                pass
        if kind == "BoolProperty" and rest in (count, 4 * count):
            w = rest // count
            return [bool(self.d[o + w * k]) for k in range(count)]
        if kind == "NameProperty" and rest == 8 * count:
            return [self.name(o + 8 * k) for k in range(count)]
        if kind == "XWeakReferenceProperty":
            try:
                out, p = [], o
                for _ in range(count):
                    v, p = self.weak(p)
                    out.append(v)
                if p == end:
                    return out
            except (ValueError, struct.error, IndexError):
                pass
        if kind == "StrProperty":
            out, p = [], o
            for _ in range(count):
                s, p = self.fstring(p)
                out.append(s)
            if p == end:
                return out
        if kind == "StructProperty":
            sname = inner.get("struct", "")
            fmt = BINARY_STRUCTS.get(sname)
            if fmt and struct.calcsize(fmt[0]) * count == rest:
                n = struct.calcsize(fmt[0])
                return [BinStruct(sname, dict(zip(fmt[1], struct.unpack_from(fmt[0], self.d, o + n * k))))
                        for k in range(count)]
            try:
                out, p = [], o
                for _ in range(count):
                    props, p = self.tagged(p, end, sname)
                    out.append(Struct(sname, props))
                if p == end:
                    return out
            except (ValueError, struct.error, IndexError):
                pass
            if rest % count == 0:
                n = rest // count
                out = []
                for k in range(count):
                    v = self.db.binary_struct(self, sname, o + n * k, o + n * (k + 1)) if self.db else None
                    out.append(v if v is not None else Raw(self.d[o + n * k:o + n * (k + 1)], sname))
                return out
        # Unknown inner type: guess, each guess checks itself.
        try:
            out, p = [], o
            for _ in range(count):
                props, p = self.tagged(p, end, "")
                out.append(Struct("?", props))
            if p == end:
                return out
        except (ValueError, struct.error, IndexError):
            pass
        if rest == 8 * count:
            try:
                return [self.name(o + 8 * k) for k in range(count)]
            except ValueError:
                pass
        try:
            out, p = [], o
            for _ in range(count):
                v, p = self.weak(p)
                out.append(v)
            if p == end and any(out):
                return out
        except (ValueError, struct.error, IndexError):
            pass
        if rest == 4 * count:
            vals = struct.unpack_from("<%di" % count, self.d, o)
            if all(v != 0 and self.p.valid_ref(v) for v in vals):
                return [Ref(self.p, v) for v in vals]
            return list(vals)
        try:
            out, p = [], o
            for _ in range(count):
                s, p = self.fstring(p)
                out.append(s)
            if p == end:
                return out
        except (ValueError, struct.error, IndexError):
            pass
        return Raw(self.d[o - 4:end], "array of %d" % count)


class Ref:
    __slots__ = ("p", "v")

    def __init__(self, p, v):
        self.p, self.v = p, v

    def __str__(self):
        return self.p.full_path(self.v)

    def path(self):
        return self.p.full_path(self.v)

    def cls(self):
        return self.p.ref_class(self.v)


class WeakRef:
    __slots__ = ("p", "flag")

    def __init__(self, path, flag):
        self.p, self.flag = path, flag

    def __str__(self):
        return "weak:" + self.p

    def path(self):
        return self.p


class Raw:
    def __init__(self, b, what=""):
        self.b, self.what = b, what

    def __str__(self):
        h = self.b[:64].hex()
        return "<raw%s %d bytes: %s%s>" % (" " + self.what if self.what else "", len(self.b), h,
                                           "..." if len(self.b) > 64 else "")


class Struct:
    def __init__(self, name, props):
        self.name, self.props = name, props


class BinStruct:
    def __init__(self, name, fields):
        self.name, self.fields = name, fields

    def __str__(self):
        return "(" + ", ".join("%s=%s" % (k, fmt_num(v)) for k, v in self.fields.items()) + ")"


def fmt_num(v):
    if isinstance(v, float):
        return ("%.4f" % v).rstrip("0").rstrip(".") if v == v else "nan"
    return str(v)


def fmt_value(v, depth, indent):
    """Text for a property value; structs and arrays one entry per line below their name."""
    pad = "  " * indent
    if isinstance(v, Struct):
        if depth <= 0:
            return "{%s: %d props}" % (v.name, len(v.props))
        lines = ["{" + v.name + "}"]
        for p in v.props:
            lines.append(pad + "  " + fmt_prop(p, depth - 1, indent + 1))
        return "\n".join(lines)
    if isinstance(v, list):
        if not v:
            return "[]"
        if depth <= 0:
            return "[%d items]" % len(v)
        if all(isinstance(x, (int, float)) and not isinstance(x, bool) for x in v) and len(v) > 8:
            head = ", ".join(fmt_num(x) for x in v[:6])
            return "[%d numbers: %s, ..., %s]" % (len(v), head, fmt_num(v[-1]))
        if all(not isinstance(x, (Struct, list)) for x in v) and len(v) <= 8 and \
                sum(len(str(x)) for x in v) < 160:
            return "[" + ", ".join(fmt_value(x, depth - 1, indent) for x in v) + "]"
        lines = ["[%d]" % len(v)]
        for k, x in enumerate(v):
            lines.append("%s  [%d] %s" % (pad, k, fmt_value(x, depth - 1, indent + 1)))
        return "\n".join(lines)
    if isinstance(v, dict):
        return "{" + ", ".join("%s=%s" % (k, fmt_value(x, depth - 1, indent)) for k, x in v.items()) + "}"
    if v is None:
        return "None"
    if isinstance(v, float):
        return fmt_num(v)
    if isinstance(v, str):
        return repr(v) if not v.isidentifier() else v
    return str(v)


def fmt_prop(p, depth=6, indent=0):
    idx = "[%d]" % p["index"] if p.get("index") else ""
    extra = ""
    if p["type"] == "StructProperty":
        extra = ""
    return "%s%s = %s%s" % (p["name"], idx, fmt_value(p.get("value"), depth, indent), extra)


# -- script DB ---------------------------------------------------------------------------------
class ScriptDB:
    """Classes, structs, enums, consts and functions of the script packages."""

    def __init__(self, data):
        self.d = data
        self.classes = data["classes"]
        self.structs = data["structs"]
        self.enums = data["enums"]
        self.lower = {k.lower(): k for k in self.classes}

    @staticmethod
    def load(rebuild=False):
        path = os.path.join(CACHE, "scriptdb.json")
        if not rebuild and os.path.exists(path):
            with open(path, "r", encoding="utf-8") as f:
                return ScriptDB(json.load(f))
        data = build_script_db()
        os.makedirs(CACHE, exist_ok=True)
        with open(path, "w", encoding="utf-8") as f:
            json.dump(data, f)
        return ScriptDB(data)

    def cls(self, name):
        k = self.lower.get(name.lower())
        return self.classes.get(k) if k else None

    def chain(self, name):
        out = []
        c = self.cls(name)
        while c and len(out) < 64:
            out.append(c["name"])
            c = self.cls(c["super"]) if c.get("super") else None
        return out

    def find_prop(self, owner, pname):
        """A property of a class (through its parents) or of a struct (through its parents)."""
        seen = 0
        o = owner
        while o and seen < 64:
            seen += 1
            c = self.cls(o)
            if c:
                for p in c["props"]:
                    if p["name"] == pname:
                        return p
                o = c.get("super")
                continue
            s = self.struct_def(o)
            if s:
                for p in s["props"]:
                    if p["name"] == pname:
                        return p
                o = s.get("super")
                continue
            break
        return None

    def struct_def(self, name):
        if not name:
            return None
        s = self.structs.get(name)
        if s:
            return s
        for k, v in self.structs.items():  # qualified names (Class.Struct)
            if k.endswith("." + name):
                return v
        return None

    def array_inner(self, owner, pname):
        p = self.find_prop(owner, pname) if owner else None
        if p is None and self.d.get("propindex"):
            cands = self.d["propindex"].get(pname)
            if cands and len(cands) == 1:
                p = cands[0]
        if p and p.get("kind") == "ArrayProperty":
            return p.get("inner")
        return None

    def binary_struct(self, reader, sname, o, end):
        """A struct whose members are all fixed-size scalars, read in member order."""
        s = self.struct_def(sname)
        if not s:
            return None
        sizes = {"IntProperty": ("<i", 4), "FloatProperty": ("<f", 4), "NameProperty": (None, 8),
                 "ObjectProperty": ("ref", 4), "ByteProperty": ("<B", 1),
                 "BoolProperty": ("<I", 4)}
        members = list(self.struct_members(sname))
        fields = {}
        p = o
        for m in members:
            k = m["kind"]
            if k == "StructProperty" and m.get("struct") in BINARY_STRUCTS:
                fmt = BINARY_STRUCTS[m["struct"]]
                n = struct.calcsize(fmt[0])
                if p + n > end:
                    return None
                fields[m["name"]] = BinStruct(m["struct"], dict(zip(fmt[1], struct.unpack_from(fmt[0], reader.d, p))))
                p += n
                continue
            if k not in sizes:
                return None
            fmt, n = sizes[k]
            if m.get("dim", 1) != 1 or p + n > end:
                return None
            if fmt is None:
                fields[m["name"]] = reader.name(p)
            elif fmt == "ref":
                v = struct.unpack_from("<i", reader.d, p)[0]
                fields[m["name"]] = reader.ref(v)
            else:
                fields[m["name"]] = struct.unpack_from(fmt, reader.d, p)[0]
            p += n
        if p != end:
            return None
        return BinStruct(sname, fields)

    def struct_members(self, sname):
        s = self.struct_def(sname)
        chain = []
        while s and len(chain) < 16:
            chain.append(s)
            s = self.struct_def(s.get("super")) if s.get("super") else None
        for s in reversed(chain):
            for p in s["props"]:
                yield p


def flags_text(v, table):
    return "|".join(n for b, n in sorted(table.items()) if v & b) or "0"


def build_script_db():
    classes, structs, enums, consts = {}, {}, {}, {}
    propindex = {}
    func_by_path = {}
    for name in SCRIPT_PACKAGES:
        path = os.path.join(GAME_DIR, "XGame", "CookedPCConsole_FR", name + ".xxx")
        p = Package(path)
        ScriptParser(p, name, classes, structs, enums, consts, func_by_path).run()
    for c in classes.values():
        for pr in c["props"]:
            propindex.setdefault(pr["name"], []).append(pr)
    for s in structs.values():
        for pr in s["props"]:
            propindex.setdefault(pr["name"], []).append(pr)
    return {"classes": classes, "structs": structs, "enums": enums, "consts": consts,
            "propindex": {k: v for k, v in propindex.items() if len(v) == 1}}


class ScriptParser:
    PROP_EXTRA = {"ByteProperty": ("enum",), "ObjectProperty": ("cls",),
                  "ComponentProperty": ("cls",), "ClassProperty": ("cls", "meta"),
                  "StructProperty": ("struct",), "ArrayProperty": ("inner",),
                  "InterfaceProperty": ("cls",), "DelegateProperty": ("func", "source"),
                  "MapProperty": ("key", "value"), "XWeakReferenceProperty": ("cls",)}

    def __init__(self, p, pkgname, classes, structs, enums, consts, func_by_path):
        self.p = p
        self.pkg = pkgname
        self.classes, self.structs, self.enums, self.consts = classes, structs, enums, consts
        self.func_by_path = func_by_path
        self.children = {}

    def run(self):
        p = self.p
        for i, e in enumerate(p.exports):
            self.children.setdefault(e.outer, []).append(i + 1)
        for i, e in enumerate(p.exports):
            c = p.export_class(i)
            if c == "Class":
                self.parse_class(i + 1)
        for i, e in enumerate(p.exports):
            c = p.export_class(i)
            if c == "ScriptStruct":
                self.parse_struct(i + 1)
            elif c == "Enum":
                self.parse_enum(i + 1)
            elif c == "Const":
                self.parse_const(i + 1)

    def owner_class(self, ref):
        """Name of the class an export belongs to (walking outers)."""
        r = ref
        for _ in range(16):
            e = self.p.exports[r - 1]
            if e.outer <= 0:
                return None
            if self.p.export_class(e.outer - 1) == "Class":
                return self.p.exports[e.outer - 1].name
            r = e.outer
        return None

    def ustruct_head(self, data, has_props):
        """Offsets of a UStruct: returns dict with super, children, script bytes, end."""
        o = 4
        if has_props:
            idx, num = struct.unpack_from("<ii", data, o)
            if idx != self.p.none:
                # skip a tagged list (struct defaults live later; objects of these classes have none)
                r = PropReader(self.p, data, None)
                _, o = r.tagged(o, len(data), "")
            else:
                o += 8
        nxt, sup, text, children, cpp, line, pos, bsize, ssize = struct.unpack_from("<9i", data, o)
        o += 36
        script = data[o:o + ssize]
        o += ssize
        return {"next": nxt, "super": sup, "children": children, "line": line,
                "script": script, "bsize": bsize, "end": o}

    def parse_property(self, ref):
        p = self.p
        data = p.serial(ref - 1)
        kind = p.export_class(ref - 1)
        o = 4
        idx, num = struct.unpack_from("<ii", data, o)
        o += 8 if idx == p.none else 0
        nxt, dim = struct.unpack_from("<ii", data, o)
        (flags,) = struct.unpack_from("<Q", data, o + 8)
        o += 16
        o += 8  # category
        o += 4  # array size enum
        if flags & 0x20:
            o += 2  # RepOffset
        info = {"name": p.exports[ref - 1].name, "kind": kind, "dim": dim,
                "flags": flags & 0xFFFFFFFF}
        for field in self.PROP_EXTRA.get(kind, ()):
            if o + 4 > len(data):
                break
            (v,) = struct.unpack_from("<i", data, o)
            o += 4
            if field == "inner":
                info["inner"] = self.parse_property(v) if v > 0 else None
            elif field in ("cls", "meta", "enum", "struct", "func", "source"):
                info[field] = p.obj_name(v) if v else None
            else:
                info[field] = self.parse_property(v) if v > 0 else None
        if kind == "BoolProperty":
            pass
        return info

    def child_list(self, first):
        out = []
        r = first
        seen = set()
        while r > 0 and r not in seen and len(out) < 4096:
            seen.add(r)
            out.append(r)
            data = self.p.serial(r - 1)
            o = 4
            idx, _ = struct.unpack_from("<ii", data, o)
            if idx == self.p.none:
                o += 8
            (r,) = struct.unpack_from("<i", data, o)
        return out

    def parse_function(self, ref, owner):
        p = self.p
        data = p.serial(ref - 1)
        h = self.ustruct_head(data, True)
        o = h["end"]
        inative, prec = struct.unpack_from("<HB", data, o)
        (fflags,) = struct.unpack_from("<I", data, o + 3)
        o += 7
        if fflags & 0x40:
            o += 2
        friendly = PropReader(p, data, None).name(o) if o + 8 <= len(data) else ""
        params = []
        locals_ = []
        for r in self.child_list(h["children"]):
            if p.export_class(r - 1).endswith("Property"):
                info = self.parse_property(r)
                if info["flags"] & 0x80:
                    params.append(info)
                else:
                    locals_.append(info)
        refs = scan_bytecode(p, h["script"])
        f = {"name": p.exports[ref - 1].name, "inative": inative, "flags": fflags,
             "params": params, "locals": [l["name"] for l in locals_],
             "script_size": len(h["script"]), "friendly": friendly,
             "super": p.obj_path(h["super"]) if h["super"] else None,
             "calls": refs["calls"], "vars": refs["vars"], "names": refs["names"],
             "objects": refs["objects"]}
        self.func_by_path[owner + "." + f["name"]] = f
        return f

    def parse_class(self, ref):
        p = self.p
        e = p.exports[ref - 1]
        data = p.serial(ref - 1)
        h = self.ustruct_head(data, False)
        c = {"name": e.name, "pkg": self.pkg,
             "super": p.obj_name(h["super"]) if h["super"] else None,
             "props": [], "funcs": [], "states": [], "structs": [], "enums": [], "consts": []}
        # ClassFlags etc. follow the UState part; the within class and config name are parsed
        # best-effort.
        for r in self.child_list(h["children"]):
            k = p.export_class(r - 1)
            if k.endswith("Property"):
                c["props"].append(self.parse_property(r))
            elif k == "Function":
                c["funcs"].append(self.parse_function(r, e.name))
            elif k == "State":
                c["states"].append(self.parse_state(r, e.name))
            elif k == "ScriptStruct":
                c["structs"].append(p.exports[r - 1].name)
            elif k == "Enum":
                c["enums"].append(p.exports[r - 1].name)
            elif k == "Const":
                c["consts"].append(p.exports[r - 1].name)
        self.classes[e.name] = c

    def parse_state(self, ref, owner):
        p = self.p
        data = p.serial(ref - 1)
        h = self.ustruct_head(data, True)
        st = {"name": p.exports[ref - 1].name, "super": p.obj_name(h["super"]) if h["super"] else None,
              "funcs": []}
        for r in self.child_list(h["children"]):
            if p.export_class(r - 1) == "Function":
                st["funcs"].append(self.parse_function(r, owner + "." + st["name"]))
        return st

    def parse_struct(self, ref):
        p = self.p
        e = p.exports[ref - 1]
        data = p.serial(ref - 1)
        h = self.ustruct_head(data, True)
        props = [self.parse_property(r) for r in self.child_list(h["children"])
                 if p.export_class(r - 1).endswith("Property")]
        o = h["end"]
        (sflags,) = struct.unpack_from("<I", data, o) if o + 4 <= len(data) else (0,)
        owner = p.exports[e.outer - 1].name if e.outer > 0 else ""
        key = (owner + "." + e.name) if owner else e.name
        s = {"name": e.name, "owner": owner, "super": p.obj_name(h["super"]) if h["super"] else None,
             "flags": sflags, "props": props}
        self.structs[key] = s
        self.structs.setdefault(e.name, s)

    def parse_enum(self, ref):
        p = self.p
        e = p.exports[ref - 1]
        data = p.serial(ref - 1)
        o = 4
        idx, _ = struct.unpack_from("<ii", data, o)
        if idx == p.none:
            o += 8
        o += 4  # Next
        (n,) = struct.unpack_from("<i", data, o)
        o += 4
        r = PropReader(p, data, None)
        vals = [r.name(o + 8 * k) for k in range(n)]
        owner = p.exports[e.outer - 1].name if e.outer > 0 else ""
        self.enums[(owner + "." if owner else "") + e.name] = {"name": e.name, "owner": owner,
                                                               "values": vals, "pkg": self.pkg}

    def parse_const(self, ref):
        p = self.p
        e = p.exports[ref - 1]
        data = p.serial(ref - 1)
        o = 4
        idx, _ = struct.unpack_from("<ii", data, o)
        if idx == p.none:
            o += 8
        o += 4
        try:
            v, _ = PropReader(p, data, None).fstring(o)
        except (ValueError, struct.error):
            v = None
        owner = p.exports[e.outer - 1].name if e.outer > 0 else ""
        self.consts[(owner + "." if owner else "") + e.name] = v


def scan_bytecode(p, script):
    """Best-effort references in UnrealScript bytecode (not a full disassembler): final calls
    (0x1C + object ref of a Function), virtual/global calls (0x1B/0x37 + FName of a function
    name), variables (0x00/0x01/0x02/0x48/0x29/0x35 + ref of a Property), object constants
    (0x20 + ref), name constants (0x21 + FName). Each hit is checked against the package's
    tables, so false positives need a matching opcode byte AND a valid typed reference."""
    calls, vars_, names, objects = [], [], [], []
    n = len(script)
    nn = len(p.names)
    i = 0
    while i < n:
        b = script[i]
        if b in (0x1C, 0x20, 0x00, 0x01, 0x02, 0x48, 0x29, 0x35, 0x2E, 0x13, 0x51) and i + 5 <= n:
            (v,) = struct.unpack_from("<i", script, i + 1)
            if v != 0 and p.valid_ref(v):
                k = p.ref_class(v)
                path = p.obj_path(v)
                if b == 0x1C and k == "Function":
                    calls.append(path)
                    i += 5
                    continue
                if b in (0x00, 0x01, 0x02, 0x48, 0x29, 0x35) and k.endswith("Property"):
                    vars_.append(path)
                    i += 5
                    continue
                if b in (0x20, 0x2E, 0x13, 0x51) and k:
                    objects.append(path)
                    i += 5
                    continue
        if b in (0x1B, 0x37, 0x21, 0x4B) and i + 9 <= n:
            idx, num = struct.unpack_from("<ii", script, i + 1)
            if 0 <= idx < nn and num == 0:
                nm = p.names[idx]
                if b in (0x1B, 0x37):
                    calls.append("*" + nm)
                else:
                    names.append(nm)
                i += 9
                continue
        i += 1

    def uniq(xs):
        seen, out = set(), []
        for x in xs:
            if x not in seen:
                seen.add(x)
                out.append(x)
        return out
    return {"calls": uniq(calls), "vars": uniq(vars_), "names": uniq(names), "objects": uniq(objects)}


# -- command line ------------------------------------------------------------------------------
def files(arg):
    if os.path.isdir(arg):
        return sorted(os.path.join(arg, n) for n in os.listdir(arg) if n.lower().endswith(".xxx"))
    return [arg]


def param_text(pr):
    t = pr["kind"].replace("Property", "")
    if pr.get("cls"):
        t += "<%s>" % pr["cls"]
    if pr.get("struct"):
        t += "<%s>" % pr["struct"]
    if pr.get("enum"):
        t += "<%s>" % pr["enum"]
    if pr.get("inner"):
        t = "Array<%s>" % param_text(pr["inner"])
    fl = []
    if pr["flags"] & 0x10:
        fl.append("optional")
    if pr["flags"] & 0x100:
        fl.append("out")
    if pr["flags"] & 0x400:
        fl.append("return")
    return "%s%s %s" % (" ".join(fl) + " " if fl else "", t, pr["name"])


def func_text(cls, f, verbose=False):
    params = [x for x in f["params"] if not x["flags"] & 0x400]
    ret = [x for x in f["params"] if x["flags"] & 0x400]
    line = "%s%s.%s(%s)  iNative=%d  flags=%s" % (
        (param_text(ret[0]).split(" ")[-2] + " ") if ret else "", cls, f["name"],
        ", ".join(param_text(x) for x in params), f["inative"], flags_text(f["flags"], FUNC))
    if f["inative"]:
        line += "  [numbered native: NOT callable via ProcessEvent]"
    elif f["flags"] & 0x400:
        line += "  [unnumbered native]"
    else:
        line += "  [script, %d bytes]" % f["script_size"]
    if verbose:
        if f["calls"]:
            line += "\n      calls: " + ", ".join(f["calls"])
        if f["vars"]:
            line += "\n      vars: " + ", ".join(f["vars"])
        if f["objects"]:
            line += "\n      objects: " + ", ".join(f["objects"])
        if f["names"]:
            line += "\n      names: " + ", ".join(f["names"])
    return line


def print_props(p, i, db, depth):
    try:
        prefix, props, end, size = p.props(i, db)
    except ValueError as e:
        print("    <props: %s>" % e)
        return
    for pr in props:
        print("    " + fmt_prop(pr, depth, 2))
    if end != size:
        print("    <+%d bytes after the property list>" % (size - end))


KISMET_BORING = {"ObjInstanceVersion", "ParentSequence", "ObjPosX", "ObjPosY", "DrawWidth",
                 "DrawHeight", "OutputLinks", "VariableLinks", "InputLinks", "EventLinks",
                 "bClientSideOnly", "ObjComment"}


def short(path):
    """Kismet objects by their name after Main_Sequence (sub-sequences keep their prefix)."""
    if not path:
        return "None"
    i = path.find("Main_Sequence.")
    return path[i + len("Main_Sequence."):] if i >= 0 else path


def prop_map(props):
    m = {}
    for pr in props:
        m.setdefault(pr["name"], []).append(pr)
    return m


def kismet(p, db, seq_rx=None, op_rx=None):
    """Kismet graph of a level package: every sequence object, its values, outputs and
    variables, one block per op."""
    seq_classes = re.compile(r"^(X?Seq|Sequence|Prefab|X?SeqAct|X?SeqEvent|X?SeqCond|X?SeqVar)|Sequence$")
    ops = []
    info = {}
    for i in range(len(p.exports)):
        c = p.export_class(i)
        path = p.full_path(i + 1)
        if ".Main_Sequence" not in path and not seq_classes.search(c):
            continue
        if not seq_classes.search(c) and "Seq" not in c:
            continue
        if seq_rx and not re.search(seq_rx, path, re.I):
            continue
        try:
            _, props, _, _ = p.props(i, db)
        except ValueError:
            props = []
        info[path] = (c, prop_map(props))
        ops.append((i, path, c, props))
    for i, path, c, props in ops:
        if op_rx and not re.search(op_rx, path + " " + c, re.I):
            continue
        m = prop_map(props)
        if c.endswith("SeqVar_Object") or "SeqVar" in c:
            continue  # shown where they are used
        comment = m.get("ObjComment", [{}])[0].get("value")
        vals = ["%s=%s" % (pr["name"] + ("[%d]" % pr["index"] if pr.get("index") else ""),
                           fmt_value(pr["value"], 1, 0).replace("\n", " "))
                for pr in props if pr["name"] not in KISMET_BORING]
        print("%s [%s]%s" % (short(path), c, ("  // " + comment) if comment else ""))
        for v in vals:
            if len(v) > 220:
                v = v[:217] + "..."
            print("    " + v)
        for link in (m.get("InputLinks", [{}])[0].get("value") or []):
            if isinstance(link, Struct):
                lm = prop_map(link.props)
                nm = lm.get("XLinkName", lm.get("LinkDesc", [{}]))[0].get("value")
                print("    in  %r" % nm)
        for link in (m.get("OutputLinks", [{}])[0].get("value") or []):
            if not isinstance(link, Struct):
                continue
            lm = prop_map(link.props)
            nm = lm.get("XLinkName", lm.get("LinkDesc", [{}]))[0].get("value")
            targets = []
            for t in (lm.get("Links", [{}])[0].get("value") or []):
                if not isinstance(t, Struct):
                    continue
                tm = prop_map(t.props)
                op = tm.get("LinkedOp", [{}])[0].get("value")
                idx = tm.get("InputLinkIdx", [{}])[0].get("value", 0)
                tpath = str(op) if op else ""
                tname = ""
                if tpath in info:
                    ins = info[tpath][1].get("InputLinks", [{}])[0].get("value") or []
                    if isinstance(idx, int) and 0 <= idx < len(ins) and isinstance(ins[idx], Struct):
                        im = prop_map(ins[idx].props)
                        tname = im.get("XLinkName", im.get("LinkDesc", [{}]))[0].get("value") or ""
                targets.append("%s:%s" % (short(tpath), repr(tname) if tname else idx))
            delay = lm.get("ActivateDelay", [{}])[0].get("value")
            if targets:
                print("    out %r%s -> %s" % (nm, (" (delay %s)" % fmt_num(delay)) if delay else "",
                                             ", ".join(targets)))
        for link in (m.get("VariableLinks", [{}])[0].get("value") or []):
            if not isinstance(link, Struct):
                continue
            lm = prop_map(link.props)
            nm = lm.get("XLinkName", lm.get("LinkDesc", [{}]))[0].get("value")
            vs = []
            for v in (lm.get("LinkedVariables", [{}])[0].get("value") or []):
                vpath = str(v) if v else ""
                vc, vm = info.get(vpath, ("?", {}))
                shown = []
                for pr_list in vm.values():
                    for pr in pr_list:
                        if pr["name"] not in KISMET_BORING:
                            shown.append("%s=%s" % (pr["name"], fmt_value(pr["value"], 1, 0).replace("\n", " ")))
                vs.append("%s<%s>%s" % (short(vpath), vc, ("(" + ", ".join(shown)[:200] + ")") if shown else ""))
            if vs:
                print("    var %r: %s" % (nm, "; ".join(vs)))
        for link in (m.get("EventLinks", [{}])[0].get("value") or []):
            if isinstance(link, Struct):
                lm = prop_map(link.props)
                evs = [short(str(x)) for x in (lm.get("LinkedEvents", [{}])[0].get("value") or []) if x]
                if evs:
                    print("    event %r: %s" % (lm.get("XLinkName", lm.get("LinkDesc", [{}]))[0].get("value"), ", ".join(evs)))


def actors(p, db, cls_rx=None, name_rx=None):
    """Actors placed in a level: class, name, archetype, location, rotation, scale, and their
    other set properties (components and long arrays shortened)."""
    for i in range(len(p.exports)):
        e = p.exports[i]
        if e.outer <= 0 or not p.exports[e.outer - 1].name == "PersistentLevel":
            continue
        c = p.export_class(i)
        if c in ("Model", "XLevelDataContainer") or "Seq" in c:
            continue
        if cls_rx and not re.search(cls_rx, c, re.I):
            continue
        path = p.full_path(i + 1)
        if name_rx and not re.search(name_rx, path, re.I):
            continue
        try:
            _, props, _, _ = p.props(i, db)
        except ValueError:
            props = []
        m = prop_map(props)
        loc = m.get("XPrivateLocalLocation", [{}])[0].get("value")
        rot = m.get("XPrivateLocalRotation", [{}])[0].get("value")
        print("%s [%s]%s" % (path, c, ("  archetype " + p.full_path(e.arch)) if e.arch else ""))
        print("    at %s rot %s" % (loc, rot))
        for pr in props:
            if pr["name"] in ("XPrivateLocalLocation", "XPrivateLocalRotation"):
                continue
            v = fmt_value(pr["value"], 2, 2)
            if "\n" in v and len(v) > 600:
                v = v[:600] + " ..."
            print("    %s%s = %s" % (pr["name"], ("[%d]" % pr["index"]) if pr.get("index") else "", v))


def main(argv):
    if len(argv) < 2:
        print(__doc__)
        return 2
    cmd = argv[1]
    args = [a for a in argv[2:] if not a.startswith("--")]
    depth = 6
    if "--depth" in argv:
        depth = int(argv[argv.index("--depth") + 1])
        args = [a for a in args if a != str(depth)]
    if cmd in ("class", "func", "enum", "search", "callers", "rebuild"):
        db = ScriptDB.load(rebuild=(cmd == "rebuild"))
        if cmd == "rebuild":
            print("classes %d, structs %d, enums %d" % (len(db.classes), len(db.structs), len(db.enums)))
            return 0
        if cmd == "class":
            c = db.cls(args[0])
            if not c:
                print("no such class")
                return 1
            rx = re.compile(args[1], re.I) if len(args) > 1 else None
            print("class %s.%s  chain: %s" % (c["pkg"], c["name"], " > ".join(db.chain(c["name"]))))
            for pr in c["props"]:
                if rx and not rx.search(pr["name"]):
                    continue
                print("  prop  %s  [%s]" % (param_text(pr), flags_text(pr["flags"], CPF)))
            for f in c["funcs"]:
                if rx and not rx.search(f["name"]):
                    continue
                print("  func  " + func_text(c["name"], f, "--refs" in argv))
            for st in c["states"]:
                if rx and not rx.search(st["name"]) and not any(rx.search(f["name"]) for f in st["funcs"]):
                    continue
                print("  state %s (super %s)" % (st["name"], st["super"]))
                for f in st["funcs"]:
                    print("    func " + func_text(c["name"] + "." + st["name"], f, "--refs" in argv))
            for k in ("structs", "enums", "consts"):
                xs = [x for x in c[k] if not rx or rx.search(x)]
                if xs:
                    print("  %s: %s" % (k, ", ".join(xs)))
            return 0
        if cmd == "func":
            for a in args:
                cname, _, fname = a.rpartition(".")
                c = db.cls(cname.split(".")[0])
                found = False
                for cc in db.chain(cname.split(".")[0]) if c else []:
                    cd = db.cls(cc)
                    for f in cd["funcs"] + [g for st in cd["states"] for g in st["funcs"]]:
                        if f["name"].lower() == fname.lower():
                            found = True
                            print(func_text(cc, f, True))
                            for pr in f["params"]:
                                print("      param %s  [%s]" % (param_text(pr), flags_text(pr["flags"], CPF)))
                            if f["locals"]:
                                print("      locals: " + ", ".join(f["locals"]))
                    if found:
                        break
                if not found:
                    print("%s: not found" % a)
            return 0
        if cmd == "enum":
            rx = re.compile(args[0], re.I)
            for k, e in sorted(db.enums.items()):
                if rx.search(k):
                    print("%s (%s): %s" % (k, e["pkg"], ", ".join("%d=%s" % (i, v) for i, v in enumerate(e["values"]))))
            return 0
        if cmd == "search":
            rx = re.compile(args[0], re.I)
            for cn, c in sorted(db.classes.items()):
                if rx.search(cn):
                    print("class    %s.%s : %s" % (c["pkg"], cn, c["super"]))
                for pr in c["props"]:
                    if rx.search(pr["name"]):
                        print("prop     %s.%s  %s" % (cn, pr["name"], param_text(pr)))
                for f in c["funcs"] + [g for st in c["states"] for g in st["funcs"]]:
                    if rx.search(f["name"]):
                        print("func     " + func_text(cn, f))
                for st in c["states"]:
                    if rx.search(st["name"]):
                        print("state    %s.%s" % (cn, st["name"]))
            for k, s in sorted(db.structs.items()):
                if "." in k and rx.search(k):
                    print("struct   %s (%d members)" % (k, len(s["props"])))
            for k, e in sorted(db.enums.items()):
                if rx.search(k) or any(rx.search(v) for v in e["values"]):
                    print("enum     %s: %s" % (k, ", ".join(e["values"])))
            for k, v in sorted(db.d["consts"].items()):
                if rx.search(k):
                    print("const    %s = %r" % (k, v))
            return 0
        if cmd == "callers":
            rx = re.compile(args[0], re.I)
            for cn, c in sorted(db.classes.items()):
                for f in c["funcs"] + [g for st in c["states"] for g in st["funcs"]]:
                    hits = [x for x in f["calls"] + f["vars"] + f["objects"] + f["names"] if rx.search(x)]
                    if hits:
                        print("%s.%s: %s" % (cn, f["name"], ", ".join(hits)))
            return 0
    if len(argv) < 3:
        print(__doc__)
        return 2
    target, subs = argv[2], args[1:]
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
    if cmd == "index":
        # pkg.py index <out.tsv> <dir> [dir ...]: one line per export of every package:
        # package, export index, class, full path, archetype path (for grep).
        out_path = target
        with open(out_path, "w", encoding="utf-8", newline="\n") as out:
            for d in subs:
                for path in files(d):
                    try:
                        p = Package(path)
                    except Exception as e:  # noqa: BLE001
                        print("%s: ERROR %s" % (os.path.basename(path), e))
                        continue
                    np_, gd = os.path.normcase(os.path.normpath(path)), os.path.normcase(os.path.normpath(GAME_DIR))
                    rel = os.path.relpath(os.path.normpath(path), os.path.normpath(GAME_DIR)) if np_.startswith(gd) else path
                    for i in range(len(p.exports)):
                        a = p.exports[i].arch
                        out.write("%s\t%d\t%s\t%s\t%s\n" % (rel, i + 1, p.export_class(i), p.full_path(i + 1),
                                                           p.full_path(a) if a else ""))
        return 0
    if cmd == "find":
        rx = subs[0]
        crx = subs[1] if len(subs) > 1 else None
        for path in files(target):
            try:
                p = Package(path)
            except Exception as e:  # noqa: BLE001
                print("%s: ERROR %s" % (os.path.basename(path), e))
                continue
            for i in p.find_exports(rx, crx):
                print("%s  %5d %-32s %s" % (os.path.basename(path), i + 1, p.export_class(i), p.full_path(i + 1)))
        return 0
    p = Package(target)
    if cmd == "names":
        for n in p.names:
            if not subs or any(s.lower() in n.lower() for s in subs):
                print(n)
    elif cmd == "exports":
        for i in range(len(p.exports)):
            a = p.exports[i].arch
            line = "%5d %-36s %s%s" % (i + 1, p.export_class(i), p.full_path(i + 1),
                                       ("  (archetype %s)" % p.full_path(a)) if a else "")
            if not subs or any(s.lower() in line.lower() for s in subs):
                print(line)
    elif cmd == "kismet":
        kismet(p, ScriptDB.load(), subs[0] if subs else None, subs[1] if len(subs) > 1 else None)
    elif cmd == "actors":
        actors(p, ScriptDB.load(), subs[0] if subs else None, subs[1] if len(subs) > 1 else None)
    elif cmd in ("props", "dump"):
        db = ScriptDB.load()
        if cmd == "props":
            sel = list(p.find_exports(subs[0]))
        else:
            crx = re.compile(subs[0], re.I) if subs else None
            sel = [i for i in range(len(p.exports)) if not crx or crx.search(p.export_class(i))]
        for i in sel:
            a = p.exports[i].arch
            print("%5d %s %s%s" % (i + 1, p.export_class(i), p.full_path(i + 1),
                                   ("  (archetype %s)" % p.full_path(a)) if a else ""))
            print_props(p, i, db, depth)
    else:
        print(__doc__)
        return 2
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
