"""The Clouds pack (`clouds` mods, backend/clouds.py): a package with its three shaders and its noise installs,
one without any of them (or with something else under that name) is refused, and a launch puts the enabled pack in the game's clouds
folder and takes it out again."""
from __future__ import annotations

import json
import struct
import zipfile
from pathlib import Path

import pytest

from backend.clouds import CLOUDS_TYPE, NOISE, SHADERS, sync_clouds
from backend.cosmetics import MANAGED_MARKER
from backend.errors import ValidationError
from backend.mod_validator import inspect_package
from backend.services import Services

from conftest import PNG

SPIRV = b"\x03\x02\x23\x07" + b"\x00" * 28


def noise(wide: int = 64, high: int = 4096) -> bytes:
    return b"\x89PNG\r\n\x1a\n" + struct.pack(">I4sII", 13, b"IHDR", wide, high) + bytes(20)


FILES = {f"mod/shaders/{s}": SPIRV for s in SHADERS} | {NOISE: noise()}


def make_clouds_sce(path: Path, files: dict[str, bytes] = FILES, version: str = "1.0.0") -> Path:
    with zipfile.ZipFile(path, "w") as archive:
        archive.writestr("info.json", json.dumps({"id": "clouds", "name": "Clouds", "version": version, "type": CLOUDS_TYPE}))
        archive.writestr("thumb.png", PNG)
        for name, data in files.items():
            archive.writestr(name, data)
    return path


def test_a_clouds_package_installs(services: Services, tmp_path: Path) -> None:
    package = make_clouds_sce(tmp_path / "Clouds.sce")
    assert inspect_package(package).warnings == []
    assert services.mods.install(package).type == CLOUDS_TYPE
    assert (services.paths.mods / "clouds" / "mod" / "shaders" / SHADERS[0]).read_bytes() == SPIRV


@pytest.mark.parametrize("change, message", [
    ({f"mod/shaders/{SHADERS[1]}": None}, "needs mod/shaders/clouds_draw"),
    ({f"mod/shaders/{SHADERS[2]}": b"not spir-v at all, just text"}, "not a SPIR-V shader"),
    ({NOISE: None}, "needs mod/textures/cloud_noise.png"),
    ({NOISE: PNG}, "not a 64 x 4096 PNG"),
    ({NOISE: noise()[:18]}, "not a 64 x 4096 PNG"),
])
def test_a_package_the_game_cannot_use_is_refused(tmp_path: Path, change: dict[str, bytes | None], message: str) -> None:
    files = {k: v for k, v in (FILES | change).items() if v is not None}
    with pytest.raises(ValidationError, match=message):
        inspect_package(make_clouds_sce(tmp_path / "bad.sce", files))


def test_a_launch_puts_the_enabled_pack_in_the_games_folder(services: Services, tmp_path: Path) -> None:
    game = tmp_path / "game"
    (game / "gamedata").mkdir(parents=True)
    services.mods.install(make_clouds_sce(tmp_path / "Clouds.sce"))
    folder = game / "gamedata" / "clouds"
    (folder / "my-own").mkdir(parents=True)  # the player's own pack is never touched
    (folder / "my-own" / "info.json").write_text("{}", encoding="utf-8")
    assert sync_clouds(game, services.paths.mods, [("clouds", "1.0.0")]).staged == ("clouds",)
    assert (folder / "clouds" / "mod" / "textures" / "cloud_noise.png").read_bytes() == noise() and (folder / "clouds" / MANAGED_MARKER).is_file()
    sync_clouds(game, services.paths.mods, [])
    assert not (folder / "clouds").exists() and (folder / "my-own" / "info.json").is_file()
