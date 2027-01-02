#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""One .s3map out of a folder: several custom maps with their teleports' photos and challenges (the game opens it as a folder,
assets/include/skate3/assets/game_volume.hpp "map sets").

    python tools/make_map_set.py FOLDER "City.s3map"

FOLDER holds the packed maps (City - North.s3map, ...), photos/ (the photo mode's pictures, .jpg or .png) and challenges/<pack>/
(info.json and mod/challenges.json, as in a challenge pack's .sce). Everything in it goes in, unchanged."""
import shutil
import struct
import sys
from pathlib import Path


def write(folder, out):
    files = [(p, p.relative_to(folder).as_posix()) for p in sorted(folder.rglob("*")) if p.is_file()]
    maps = [n for _, n in files if "/" not in n and n.lower().endswith(".s3map")]
    if not maps:
        raise SystemExit(f"no packed map (.s3map) in {folder}")
    lines = [f"name={out.stem}", f"title={out.stem}", *(f"file={p.stat().st_size} {name}" for p, name in files)]
    meta = "".join(line + "\n" for line in lines).encode("utf-8")
    part = out.with_name(out.name + ".tmp")
    with open(part, "wb") as f:
        f.write(struct.pack("<4sI20xI", b"S3MP", 3, len(meta)) + meta)
        for p, _ in files:
            f.write(bytes(-f.tell() % 16))
            with open(p, "rb") as source:
                shutil.copyfileobj(source, f, 1 << 22)
    part.replace(out)
    print(f"{out.name}: {len(maps)} maps, {len(files)} files, {out.stat().st_size / 2**20:.1f} MB")


if __name__ == "__main__":
    if len(sys.argv) != 3:
        raise SystemExit(__doc__)
    write(Path(sys.argv[1]), Path(sys.argv[2]))
