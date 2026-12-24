"""HD texture packs: `hd_textures` mods (docs/MODDING.md "HD textures", research/modding/HD_TEXTURES.md; user, 2026-12-22).

A package with one or more mod/*.s3hd: larger copies of the game's own textures, each locked to the bytes of the texture it stands for
(assets/include/skate3/assets/hd_textures.hpp), so only the player's own game files open them. The game reads it from
`gamedata\\hd_textures\\<mod>` (the playtest layout passes the folder as --hd-textures-dir). At every launch the launcher makes the packs
it manages there equal to the active profile's enabled `hd_textures` mods, as it does for the Weather pack.
"""
from __future__ import annotations

import os
import shutil
import struct
from pathlib import Path
from typing import Callable, Iterable

from .cosmetics import CosmeticsSync, sync_pack_folder
from .errors import ValidationError
from .game_folder import gamedata_of

HD_TEXTURES_TYPE = "hd_textures"
HD_TEXTURES_FOLDER = "hd_textures"  # in gamedata\, beside skate 3.exe in an older folder
SUFFIX = ".s3hd"
MAGIC = b"S3HDTEX1"
HEAD = 24  # bytes: the magic, the number of pictures, 0, where their list is


def is_pack_file(name: str) -> bool:
    return name.startswith("mod/") and name.count("/") == 1 and name.endswith(SUFFIX)


def check_hd_textures(names: Iterable[str], head: Callable[[str], bytes]) -> None:
    """Refuses a package the game cannot use: no mod/*.s3hd, or one that is not a pack file. `head` gives a file's first HEAD bytes (the
    file itself can be gigabytes)."""
    packs = [n for n in names if is_pack_file(n)]
    if not packs:
        raise ValidationError(f"An HD texture pack needs a mod/*{SUFFIX} file.")
    for name in packs:
        data = head(name)
        if len(data) < HEAD or not data.startswith(MAGIC) or not struct.unpack_from("<I", data, len(MAGIC))[0]:
            raise ValidationError(f"{name}: not an HD texture pack the game reads")


def hd_textures_folder(game_dir: Path) -> Path:
    data = gamedata_of(game_dir)
    return (data if data is not None else game_dir) / HD_TEXTURES_FOLDER


def _link(source: str, target: str) -> None:
    """A second name for the same file (a pack can be gigabytes); a copy where the drive has none or it is another drive."""
    try:
        os.link(source, target)
    except OSError:
        shutil.copy2(source, target)


def sync_hd_textures(game_dir: Path, mods_root: Path, enabled: Iterable[tuple[str, str]]) -> CosmeticsSync:
    """Makes the game's hd_textures folder hold exactly the launcher's enabled `hd_textures` mods (as sync_weather does)."""
    return sync_pack_folder(hd_textures_folder(game_dir), mods_root, enabled, copy=_link)
