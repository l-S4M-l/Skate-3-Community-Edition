"""The picture in one of the game's own texture files, a PS3 .psg or an Xbox 360 .rx2, for the Cosmetic Builder's slots (user 2026-12-30:
"make the cosmetic builder work off psg and rx2s dragged into the slot"). Colour only: the game reads a clothing texture's alpha as gloss
("make sure with them to strip alpha off"). Read here, not by the game, so it works before a game is set and at once.

Both are the same big-endian RW4 arena; the layouts are the game's (assets/src/ps3_buttons.cpp, rx2_world.cpp, xenos_texture.cpp). The
files come from strangers: every size and offset is checked before it is used."""
from __future__ import annotations

import struct
from array import array
from pathlib import Path

from .errors import ValidationError

CONSOLE_SUFFIXES = (".psg", ".rx2")
MAX_FILE = 128 * 1024 * 1024
MAX_ENTRIES = 100_000
MAX_SIDE = 4096  # (the game's largest clothing texture is 1024 a side; at this one the launcher waits a second or two)
TEXTURE = 0x000200E8
PS3_FORMATS = {0x86: 8, 0x87: 16, 0x88: 16, 0xA5: 4}   # DXT1, DXT3, DXT5, linear A8R8G8B8: bytes per block / pixel
XBOX_FORMATS = {18: 8, 19: 16, 20: 16, 6: 4}
SWAPS = {0: "", 1: "H", 2: "I", 3: "IH"}               # the Xbox texture's byte order, as array types to swap in turn


def read_console_texture(path: Path) -> tuple[int, int, bytes]:
    """(width, height, RGB rows from the top) of the largest texture in the file. ValidationError when there is none it can read."""
    if path.stat().st_size > MAX_FILE:
        raise ValidationError(f"{path.name} is too large for a texture file.")
    try:
        return _read(path.read_bytes())
    except struct.error:  # a field past the end of the file
        raise ValidationError(f"{path.name} is damaged: it ends too early.") from None
    except ValueError as exc:
        raise ValidationError(f"{path.name} {exc}") from None


def _read(data: bytes) -> tuple[int, int, bytes]:
    ps3 = data[:7] == b"\x89RW4ps3"
    if not ps3 and data[:7] != b"\x89RW4xb2":
        raise ValueError("is not a PSG or RX2 texture.")
    (count,), (table,), (base,) = (struct.unpack_from(">I", data, at) for at in (0x20, 0x30, 0x44))
    if count > MAX_ENTRIES or table + 24 * count > len(data):
        raise ValueError("is damaged: its table does not fit.")
    entries = [struct.unpack_from(">6I", data, table + 24 * i) for i in range(count)]  # offset, _, size, _, _, type
    found = [(_ps3_texture if ps3 else _xbox_texture)(data, at) for at, _, _, _, _, kind in entries if kind == TEXTURE]
    if not found:
        raise ValueError("holds no texture (a model or another game file).")
    width, height, fmt, resource, *layout = max(found, key=lambda t: t[0] * t[1])
    unit = (PS3_FORMATS if ps3 else XBOX_FORMATS).get(fmt)
    if unit is None:
        raise ValueError(f"has a texture format that is not supported ({fmt:#x}): DXT1, DXT3, DXT5 and A8R8G8B8 are.")
    if not 0 < width <= MAX_SIDE or not 0 < height <= MAX_SIDE:
        raise ValueError(f"has a size that is not supported: {width} x {height}.")
    if resource >= count or base + entries[resource][0] + entries[resource][2] > len(data):
        raise ValueError("is damaged: its picture is missing or cut short.")
    start = base + entries[resource][0]
    raw = data[start:start + entries[resource][2]]
    columns, rows = (width, height) if unit == 4 else ((width + 3) // 4, (height + 3) // 4)
    units = (_ps3_units if ps3 else _xbox_units)(raw, columns, rows, unit, *layout)
    if unit == 4:
        rgb = bytearray(width * height * 3)
        for channel, at in enumerate((1, 2, 3) if ps3 else (2, 1, 0)):  # A R G B as stored; B G R A after the byte swap
            rgb[channel::3] = units[at::4]
        return width, height, bytes(rgb)
    return width, height, _decode_dxt(units, width, height, unit)


def _ps3_texture(data: bytes, at: int) -> tuple[int, ...]:
    """A CellGcmTexture: width, height, format, the pixels' table entry, then what _ps3_units needs."""
    width, height, _, _, pitch, offset, resource = struct.unpack_from(">HHHHIII", data, at + 8)
    return width, height, data[at], resource, offset, pitch


def _ps3_units(raw: bytes, columns: int, rows: int, unit: int, offset: int, pitch: int) -> bytes:
    row = columns * unit
    step = max(pitch, row) if unit == 4 else row  # only a plain picture has padded rows
    if offset + step * (rows - 1) + row > len(raw):
        raise ValueError("is damaged: its picture is cut short.")
    return b"".join(raw[at:at + row] for at in range(offset, offset + step * rows, step))


def _xbox_texture(data: bytes, at: int) -> tuple[int, ...]:
    """The same out of an Xbox 360 texture fetch constant."""
    fetch = struct.unpack_from(">6I", data, at + 28)
    width, height = (fetch[2] & 0x1FFF) + 1, (fetch[2] >> 13 & 0x1FFF) + 1
    return (width, height, fetch[1] & 0x3F, fetch[1] >> 12, fetch[0] >> 31, (fetch[0] >> 22 & 0x1FF) * 32, fetch[1] >> 6 & 3,
            0 if min(width, height) > 16 or not fetch[5] >> 11 & 1 else 1 if (width - 1).bit_length() <= (height - 1).bit_length() else 2)


def _xbox_units(raw: bytes, columns: int, rows: int, unit: int, tiled: int, pitch: int, order: int, packed: int) -> bytes:
    side = 1 if unit == 4 else 4
    pitch = max(columns, pitch // side) + 31 & ~31
    left, top = (16 // side if packed == n else 0 for n in (1, 2))  # a tiny texture sits beside its smaller sizes, right of or below the corner
    if (top + rows + 31 & ~31) * pitch * unit > len(raw):
        raise ValueError("is damaged: its picture is cut short.")
    if tiled:
        tile = [[_tiled(x, y, unit) for x in range(32)] for y in range(32)]
        at = ((y // 32 * (pitch // 32) + x // 32) * 1024 * unit + tile[y % 32][x % 32]
              for y in range(top, top + rows) for x in range(left, left + columns))
    else:
        at = ((y * pitch + x) * unit for y in range(top, top + rows) for x in range(left, left + columns))
    units = b"".join([raw[o:o + unit] for o in at])
    for kind in SWAPS[order]:
        swapped = array(kind, units); swapped.byteswap(); units = swapped.tobytes()
    return units


def _tiled(x: int, y: int, unit: int) -> int:
    """XGAddress2DTiledOffset inside one 32 x 32 tile, in bytes."""
    micro = ((x & 7) + ((y & 14) << 2)) * unit
    offset = ((micro & ~15) << 1) + (micro & 15) + ((y & 1) << 4)
    return ((offset & ~0x1FF) << 3) + ((y & 16) << 7) + ((offset & 0x1C0) << 2) + ((((y & 8) >> 2) + (x >> 3) & 3) << 6) + (offset & 0x3F)


def _decode_dxt(blocks: bytes, width: int, height: int, unit: int) -> bytes:
    """DXT1, or DXT3 / DXT5 without their alpha half."""
    columns, palettes, lines = (width + 3) // 4, {}, ([], [], [], [])
    for c0, c1, *indices in struct.iter_unpack("<HH4B" if unit == 8 else "<8xHH4B", blocks):
        colours = palettes.get((c0, c1))
        if colours is None:
            colours = palettes[c0, c1] = _palette(c0, c1, unit == 8)
        for line, i in zip(lines, indices):
            line.append(colours[i & 3] + colours[i >> 2 & 3] + colours[i >> 4 & 3] + colours[i >> 6])
    out = []
    for first in range(0, len(lines[0]), columns):
        out += [b"".join(line[first:first + columns])[:width * 3] for line in lines]
    return b"".join(out[:height])


def _palette(c0: int, c1: int, dxt1: bool) -> tuple[bytes, ...]:
    a, b = ([(r := c >> 11) << 3 | r >> 2, (g := c >> 5 & 63) << 2 | g >> 4, (l := c & 31) << 3 | l >> 2] for c in (c0, c1))
    if dxt1 and c0 <= c1:  # three colours and a clear one, stored black
        return bytes(a), bytes(b), bytes((p + q) // 2 for p, q in zip(a, b)), bytes(3)
    return bytes(a), bytes(b), bytes((2 * p + q) // 3 for p, q in zip(a, b)), bytes((p + 2 * q) // 3 for p, q in zip(a, b))
