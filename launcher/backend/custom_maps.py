"""Custom Maps (user 2026-12-26: "add a tab thats custom maps, that can install s3maps").

The game plays the maps in its gamedata\\maps (viewer/src/custom_map_world.cpp find_custom_maps: that folder and one folder deep): a .blend,
or the sealed .s3map pack a map is shared as (viewer/map_pack.hpp, docs/CUSTOM_MAPS.md "Share a map"). Installing a pack is a copy of it there.
Its file name is the map's name, and online only players whose map has the same name meet, so a name a download changed is put right."""
from __future__ import annotations

import os
import re
import shutil
import uuid
from dataclasses import dataclass
from pathlib import Path

from backend.errors import ValidationError
from backend.game_folder import game_file
from backend.reel import clean_name
from backend.storage import retry

PACK, BLEND = ".s3map", ".blend"


@dataclass
class CustomMap:
    path: Path
    name: str       # the game's name for it: the file's, without the extension
    size: int
    written: float  # the file's modification time


def maps_folder(executable: Path) -> Path:
    return game_file(Path(executable).parent, "maps")


def list_maps(folder: Path) -> list[CustomMap]:
    """The packs and .blend maps the game finds in `folder`, by name; a map's pack before its .blend."""
    out = []
    for path in (*folder.glob("*"), *folder.glob("*/*")):
        if path.suffix.lower() not in (PACK, BLEND) or path.parent.name.lower() in ("backup", "__macosx") or not path.is_file():
            continue
        info = path.stat()
        out.append(CustomMap(path, path.stem, info.st_size, info.st_mtime))
    return sorted(out, key=lambda m: (m.name.casefold(), m.path.suffix.lower() == BLEND))


def map_name(pack: Path) -> str:
    """The name `pack` is installed under: its file's, or the one it was packed under where a download only changed how that is written
    ("Zen_Plaza" from Discord, "Zen.Plaza" from GitHub, a browser's "Zen Plaza (1)"). Raises ValidationError for a file that is not a map
    pack. (Only the pack's header is read; whether it was changed since it was packed is for the game to say, which holds the key.)"""
    with open(pack, "rb") as f:
        head = f.read(32)  # "S3MP", u32 version, u8 id[16], u32 sections, u32 META size; META: key=value lines
        if len(head) < 32 or not head.startswith(b"S3MP"):
            raise ValidationError(f"{pack.name} is not a map pack.")
        meta = f.read(min(int.from_bytes(head[28:], "little"), 1 << 20)).decode("utf-8", "replace")
    packed = next((line[5:] for line in meta.split("\n") if line.startswith("name=")), "")

    def letters(name: str) -> str:
        return re.sub(r"[\W_]+", "", name.casefold())
    if letters(packed) in (letters(pack.stem), letters(re.sub(r" ?\(\d+\)$", "", pack.stem))):
        try:
            return clean_name(packed)
        except ValidationError:
            pass  # not a file's name: the file keeps the one it has
    return pack.stem


def target_for(pack: Path, folder: Path) -> Path:
    """Where `pack` goes in the maps folder: over the map of its name, beside that map's .blend (the two are one map), or in the folder itself."""
    name = map_name(pack)
    there = next((m.path for m in list_maps(folder) if m.name.casefold() == name.casefold()), None)
    return there.with_suffix(PACK) if there else folder / f"{name}{PACK}"


def install(pack: Path, target: Path) -> None:
    target.parent.mkdir(parents=True, exist_ok=True)
    temp = target.with_name(f"{target.name}.{uuid.uuid4().hex}.tmp")
    try:
        shutil.copyfile(pack, temp)  # not its date: of a pack and its .blend the game plays the newer, and this one was just picked
        retry(os.replace, temp, target)
    finally:
        temp.unlink(missing_ok=True)
