"""The Clouds pack: `clouds` mods.

A plain package (no encryption), as the Weather pack: three shaders as SPIR-V under mod/shaders and the noise the clouds are made of,
mod/textures/cloud_noise.png. The game reads it from `gamedata\\clouds\\<mod>` (tools/deck_viewer/cloud_pack.hpp; the game's playtest
layout passes the folder as --clouds-dir) and lists the mod on Game Settings > Mods while it is there. At every launch the launcher makes
the packs it manages there equal to the active profile's enabled `clouds` mods (backend/cosmetics.py sync_pack_folder): a folder there
without the launcher's marker is the player's own and is left alone. The game uses the first pack there (by folder name).
"""
from __future__ import annotations

import struct
from pathlib import Path, PurePosixPath
from typing import Callable, Iterable

from .cosmetics import CosmeticsSync, sync_pack_folder
from .errors import ValidationError
from .game_folder import gamedata_of
from .weather import MAX_SHADER, SPIRV_MAGIC

CLOUDS_TYPE = "clouds"
CLOUDS_FOLDER = "clouds"  # in gamedata\ (clouds_folder), beside skate 3.exe in an older folder
SHADERS = ("clouds_march.frag.spv", "clouds_draw.frag.spv", "clouds_shadow.frag.spv")
NOISE = "mod/textures/cloud_noise.png"
NOISE_SIZE = (64, 4096)  # the 64 slices of a 64 x 64 x 64 volume, one below the other
MAX_NOISE = 4 << 20


def check_clouds(names: Iterable[str], read: Callable[[str], bytes]) -> None:
    """A `clouds` package: the game draws no clouds unless all three shaders (SPIR-V) and the noise (a 64 x 4096 PNG) are there, so a pack
    without one of them is refused."""
    files = {n.casefold(): n for n in names if ".." not in PurePosixPath(n).parts}
    for shader in SHADERS:
        name = files.get(f"mod/shaders/{shader}")
        if name is None:
            raise ValidationError(f"A clouds pack needs mod/shaders/{shader}.")
        data = read(name)
        if len(data) > MAX_SHADER or len(data) < 20 or len(data) % 4 or not data.startswith(SPIRV_MAGIC):
            raise ValidationError(f"{name}: not a SPIR-V shader")
    name = files.get(NOISE)
    if name is None:
        raise ValidationError(f"A clouds pack needs {NOISE}.")
    data = read(name)
    if len(data) > MAX_NOISE or data[:8] != b"\x89PNG\r\n\x1a\n" or data[12:16] != b"IHDR" or len(data) < 24 or struct.unpack_from(">II", data, 16) != NOISE_SIZE:
        raise ValidationError(f"{name}: not a {NOISE_SIZE[0]} x {NOISE_SIZE[1]} PNG")


def clouds_folder(game_dir: Path) -> Path:
    data = gamedata_of(game_dir)
    return (data if data is not None else game_dir) / CLOUDS_FOLDER


def sync_clouds(game_dir: Path, mods_root: Path, enabled: Iterable[tuple[str, str]]) -> CosmeticsSync:
    """Makes the game's clouds folder hold exactly the launcher's enabled `clouds` mods (as sync_weather does)."""
    return sync_pack_folder(clouds_folder(game_dir), mods_root, enabled)
