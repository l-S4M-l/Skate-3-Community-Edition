#!/usr/bin/env python3
"""A game's own tuning values, read from its data/db/skater.vlt + .bin (the player's copy; nothing from it is kept in this repo).

  vault.py SOURCE [CLASS [COLLECTION]]     no class: the classes; one class: its collections and the fields of COLLECTION (default "default")
  SOURCE: a disc image (.iso), Skate 2's data/db/db.big, or a folder with skater.vlt and skater.bin

Same file layout as assets/src/attrib_vlt.cpp (from skate-3-rust-engine's vlt.py, GPL-3.0, after NFSTools/VaultLib, MIT)."""
import struct, sys
from pathlib import Path

CLASS, COLLECTION = 0x2A7895AC4A876152, 0xAD303B8F42B3307E
M = (1 << 64) - 1


def hash64(text):
    p, n = text.encode(), len(text)
    if not n:
        return 0
    a = b = 0xABCDEF0011223344
    c = 0x9E3779B97F4A7C13

    def mix(a, b, c):
        for s, t, u in ((43, 9, 8), (38, 23, 5), (35, 49, 11), (12, 18, 22)):
            a = ((a - b - c) & M) ^ (c >> s)
            b = ((b - c - a) & M) ^ (a << t & M)
            c = ((c - a - b) & M) ^ (b >> u)
        return a, b, c

    le = lambda s: int.from_bytes(s, "little")
    while len(p) >= 24:
        a, b, c = mix((a + le(p[:8])) & M, (b + le(p[8:16])) & M, (c + le(p[16:24])) & M)
        p = p[24:]
    a, b, c = mix((a + le(p[:8])) & M, (b + le(p[8:16])) & M, (c + n + (le(p[16:]) << 8)) & M)
    return c


def refpack(d):
    at, out = 6 if d[0] & 0x80 else 5, bytearray()
    while True:
        b = d[at]
        if b < 0x80:
            literal, length, back, at = b & 3, ((b & 0x1C) >> 2) + 3, ((b & 0x60) << 3) + d[at + 1] + 1, at + 2
        elif b < 0xC0:
            literal, length, back, at = d[at + 1] >> 6, (b & 0x3F) + 4, ((d[at + 1] & 0x3F) << 8) + d[at + 2] + 1, at + 3
        elif b < 0xE0:
            literal, length, back, at = b & 3, ((b & 0x0C) << 6) + d[at + 3] + 5, ((b & 0x10) << 12) + (d[at + 1] << 8) + d[at + 2] + 1, at + 4
        else:
            literal, length, back, at = ((b & 0x1F) << 2) + 4 if b < 0xFC else b & 3, 0, 0, at + 1
        out += d[at:at + literal]
        at += literal
        for _ in range(length):
            out.append(out[-back])
        if b >= 0xFC:
            return bytes(out)


def files(source):  # skater.vlt, skater.bin
    source = Path(source)
    if source.is_dir():
        return [(source / f"skater.{e}").read_bytes() for e in ("vlt", "bin")]
    if source.suffix.lower() == ".iso":
        sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "setup"))
        from xdvdfs import XdvdfsImage
        with XdvdfsImage(source) as disc:
            found = {f.path.lower(): f for f in disc.files()}
            return [disc.read(found[f"data/db/skater.{e}"]) for e in ("vlt", "bin")]
    data = source.read_bytes()
    if data[:4] not in (b"BIG4", b"BIGF"):
        raise ValueError(f"{source}: not a disc image, a BIG4 archive or a folder")
    at, found = 16, {}
    for _ in range(struct.unpack_from(">I", data, 8)[0]):
        offset, size = struct.unpack_from(">II", data, at)
        end = data.index(0, at + 8)
        found[data[at + 8:end].decode("latin1").lower()] = data[offset:offset + size]
        at = end + 1
    pair = [found[f"data\\db\\skater.{e}"] for e in ("vlt", "bin")]
    return [refpack(d) if d[1] == 0xFB and d[0] & 0x3E == 0x10 else d for d in pair]


class Collection:
    def __init__(self, vault, key, cls, parent, layout, own):
        self.vault, self.key, self.cls, self.parent, self.layout, self.own = vault, key, cls, parent, layout, own

    def raw(self, field):  # (bytes of the value, the collection it comes from)
        at = self
        while at:
            if field in at.own:
                return at.own[field], at
            at = self.vault.collections.get((self.cls, at.parent)) if at.parent else None
        return None, None

    def floats(self, name):
        raw, _ = self.raw(hash64(name))
        if raw is None:
            raise KeyError(name)
        return struct.unpack(f">{len(raw) // 4}f", raw[:len(raw) // 4 * 4])

    def f(self, name):
        return self.floats(name)[0]

    def graph(self, name, x):
        """The game's curve reading (Skate 1 util/PointGraph.h): straight lines between points, flat past both ends."""
        v = self.floats(name)
        if len(v) in (12, 20, 36):  # the "Neg" kind starts with its own bounds
            v = v[4:]
        n = len(v) // 2
        xs, ys = v[:n], v[n:]
        if x < xs[0]:
            return ys[0]
        for i in range(1, n):
            if x < xs[i]:
                return ys[i - 1] + (ys[i] - ys[i - 1]) * (x - xs[i - 1]) / (xs[i] - xs[i - 1])
        return ys[-1]


class Vault:
    def __init__(self, source):
        vlt, bin_ = map(bytearray, files(source))
        exports, at = [], 0
        while at < len(vlt):
            tag, size = bytes(vlt[at:at + 4]), struct.unpack_from(">I", vlt, at + 4)[0]
            if size < 8 or at + size > len(vlt):
                raise ValueError(f"bad chunk at {at:#x}")
            if tag == b"PtrN":
                target = bin_
                for p in range(at + 8, at + size, 16):
                    offset, kind, index, dest = struct.unpack_from(">IHHQ", vlt, p)
                    if kind == 0:
                        break
                    if kind == 2:
                        target = vlt if index == 0 else bin_
                    elif kind in (1, 3):
                        struct.pack_into(">I", target, offset, dest if kind == 3 else 0)
            elif tag == b"ExpN":
                n, = struct.unpack_from(">Q", vlt, at + 8)
                exports = [struct.unpack_from(">QQII", vlt, at + 16 + 24 * i) for i in range(n)]
            at += size
            if tag == b"EndC":
                break
        self.vlt, self.bin, self.classes, self.collections, self.names = bytes(vlt), bytes(bin_), {}, {}, {}
        for _, kind, size, at in exports:
            if kind == CLASS:
                key, _, n, defs, static, _, _ = struct.unpack_from(">QIIIIII", vlt, at)
                fields = []
                for i in range(n):
                    k, t, off, sz, count, flags, align = struct.unpack_from(">QQHHHBB", bin_, defs + 24 * i)
                    fields.append(dict(key=k, type=t, offset=off, size=sz, count=count, flags=flags, align=align,
                                       array=bool(flags & 1), layout=bool(flags & 2)))
                self.classes[key] = dict(fields=fields, size=static)
        for _, kind, size, at in exports:
            if kind != COLLECTION:
                continue
            key, cls, parent, _, _, n, _, types, layout = struct.unpack_from(">QQQIIIHHI", vlt, at)
            c, own = self.classes[cls], {}
            if layout:
                for f in c["fields"]:
                    if f["layout"]:
                        size_ = f["size"] * max(f["count"], 1) + (8 if f["array"] else 0)
                        own[f["key"]] = self.bin[layout + f["offset"]:layout + f["offset"] + size_]
            by_key = {f["key"]: f for f in c["fields"]}
            for i in range(n):
                pos = at + 48 + 8 * types + 16 * i
                k, ptr = struct.unpack_from(">QI", vlt, pos)
                f = by_key[k]
                own[k] = self.vlt[pos + 8:pos + 12] if f["size"] <= 4 and not f["array"] else self.bin[ptr:ptr + f["size"] * max(f["count"], 1) + 8]
            self.collections[cls, key] = Collection(self, key, cls, parent, layout, own)

    def get(self, cls, name="default"):
        return self.collections[hash64(cls), hash64(name)]


def main():
    v = Vault(sys.argv[1])
    if len(sys.argv) < 3:
        for k, c in v.classes.items():
            print(f"{k:016x} fields {len(c['fields']):4} layout {c['size']:5} bytes, {sum(q[0] == k for q in v.collections)} collections")
        return
    cls = hash64(sys.argv[2])
    if cls not in v.classes:
        sys.exit("no such class")
    print("collections:", *(f"{q[1]:016x}" for q in v.collections if q[0] == cls))
    c = v.get(sys.argv[2], *sys.argv[3:4])
    for f in sorted(v.classes[cls]["fields"], key=lambda f: f["offset"]):
        raw, src = c.raw(f["key"])
        shown = "-" if raw is None else (f"{raw[0]}" if f["size"] == 1 else " ".join(f"{x:g}" for x in struct.unpack(f">{len(raw) // 4}f", raw[:len(raw) // 4 * 4])[:8]))
        print(f"[{f['offset'] // 4:4}] +{f['offset']:4} size {f['size']:3} x{f['count']} flags {f['flags']:02x} {f['key']:016x}  {shown}")


if __name__ == "__main__":
    main()
