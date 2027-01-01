# SPDX-License-Identifier: GPL-3.0-only
"""Packaging: takes the paths of the PC that made them out of the add-ons' skater files. Blender writes where a file and its pictures were
saved, C:\\Users\\<name>\\... included; the pictures are packed, so only the file names stay. tools/blender/build_cosmetic_kit.ps1 runs it:

    blender -b --factory-startup --python-exit-code 1 --python drop_paths.py -- FILE.blend [FILE.blend ...]"""
import io
import os
import re
import sys

import zstandard

ZSTD = b"\x28\xb5\x2f\xfd"
HOME_PATH = re.compile(rb"[a-z]:[\\/]+users[\\/][^\0]*", re.IGNORECASE)


def drop_paths(data):
    """The same bytes with every path under a user's folder cut to //its last name, in place: a .blend is read by offsets."""
    data = HOME_PATH.sub(lambda m: (b"//" + re.split(rb"[\\/]", m.group())[-1]).ljust(len(m.group()), b"\0"), data)
    if re.search(rb"[\\/]users[\\/]", data, re.IGNORECASE):
        raise ValueError("a user's folder is still named in it")
    return data


if __name__ == "__main__":
    sample = b"\1C:\\Users\\some one\\a/Arm.png\0\2c:/users/x\0"
    assert drop_paths(sample) == b"\1" + b"//Arm.png".ljust(27, b"\0") + b"\0\2" + b"//x".ljust(10, b"\0") + b"\0"
    for path in sys.argv[sys.argv.index("--") + 1:]:
        with open(path, "rb") as f:
            data = f.read()
        if data.startswith(ZSTD):
            data = zstandard.ZstdDecompressor().stream_reader(io.BytesIO(data), read_across_frames=True).read()
        if not data.startswith(b"BLENDER"):
            raise ValueError(path + " is no .blend file")
        with open(path + ".tmp", "wb") as f:
            f.write(zstandard.ZstdCompressor(level=9).compress(drop_paths(data)))
        os.replace(path + ".tmp", path)
        print("NO PATHS ->", path)
