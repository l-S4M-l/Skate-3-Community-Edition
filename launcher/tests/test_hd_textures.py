"""HD texture packs (`hd_textures` mods, backend/hd_textures.py; docs/MODDING.md "HD textures"): a package with a pack file installs, one
without (or with something else under that name) is refused, only such a package may pass the usual size limit, and a launch puts the
enabled pack in the game's hd_textures folder and takes it out again."""
from __future__ import annotations

import json
import struct
import zipfile
from pathlib import Path

import pytest

import backend.mod_validator as mod_validator
from backend.errors import ValidationError
from backend.hd_textures import HD_TEXTURES_TYPE, MAGIC, sync_hd_textures
from backend.services import Services

from conftest import PNG

PACK = MAGIC + struct.pack("<IIQ", 1, 0, 24) + bytes(100)


def make_sce(path: Path, files: dict[str, bytes], kind: str = HD_TEXTURES_TYPE) -> Path:
    with zipfile.ZipFile(path, "w") as archive:
        archive.writestr("info.json", json.dumps({"id": "hd-textures", "name": "HD Textures", "version": "1.0.0", "type": kind}))
        archive.writestr("thumb.png", PNG)
        for name, data in files.items():
            archive.writestr(name, data)
    return path


def test_an_hd_texture_pack_installs(services: Services, tmp_path: Path) -> None:
    package = make_sce(tmp_path / "HD.sce", {"mod/skate3.s3hd": PACK})
    assert mod_validator.inspect_package(package).warnings == []
    assert services.mods.install(package).type == HD_TEXTURES_TYPE
    assert (services.paths.mods / "hd-textures" / "mod" / "skate3.s3hd").read_bytes() == PACK


@pytest.mark.parametrize("files, message", [
    ({"mod/readme.txt": b"hello"}, "needs a mod"),
    ({"mod/skate3.s3hd": b"not a pack"}, "not an HD texture pack"),
    ({"mod/skate3.s3hd": MAGIC + bytes(16)}, "not an HD texture pack"),
])
def test_a_package_the_game_cannot_use_is_refused(tmp_path: Path, files: dict[str, bytes], message: str) -> None:
    with pytest.raises(ValidationError, match=message):
        mod_validator.inspect_package(make_sce(tmp_path / "bad.sce", files))


def test_only_an_hd_pack_may_pass_the_size_limit(tmp_path: Path, monkeypatch) -> None:
    monkeypatch.setattr(mod_validator, "MAX_EXPANDED", 150)
    mod_validator.inspect_package(make_sce(tmp_path / "hd.sce", {"mod/skate3.s3hd": PACK}))
    with pytest.raises(ValidationError, match="expanded size limit"):
        mod_validator.inspect_package(make_sce(tmp_path / "files.sce", {"mod/other.bin": bytes(200)}, "files"))


def test_a_launch_puts_the_enabled_pack_in_the_games_folder(tmp_path: Path) -> None:
    game, mods = tmp_path / "game", tmp_path / "mods"
    (game / "gamedata").mkdir(parents=True)
    (game / "skate 3.exe").write_bytes(b"MZ")
    (mods / "hd-textures" / "mod").mkdir(parents=True)
    (mods / "hd-textures" / "info.json").write_text("{}", encoding="utf-8")
    (mods / "hd-textures" / "mod" / "skate3.s3hd").write_bytes(PACK)
    placed = game / "gamedata" / "hd_textures" / "hd-textures" / "mod" / "skate3.s3hd"
    assert sync_hd_textures(game, mods, [("hd-textures", "1.0.0")]).staged == ("hd-textures",)
    assert placed.read_bytes() == PACK
    # switched off: out of the game's folder, the installed mod untouched (the two can be one file on the drive)
    sync_hd_textures(game, mods, [])
    assert not placed.exists()
    assert (mods / "hd-textures" / "mod" / "skate3.s3hd").read_bytes() == PACK


def test_each_games_pack_is_a_mod_of_its_own(tmp_path: Path) -> None:
    ids = set()
    for folder in (Path(__file__).resolve().parents[2] / "assets" / "mods").glob("hd_textures*"):
        package = tmp_path / f"{folder.name}.sce"
        with zipfile.ZipFile(package, "w") as archive:
            for name in ("info.json", "thumb.png"):
                archive.write(folder / name, name)
            archive.writestr("mod/city.s3hd", PACK)
        inspected = mod_validator.inspect_package(package)
        assert inspected.warnings == [] and inspected.metadata.type == HD_TEXTURES_TYPE
        ids.add(inspected.metadata.id)
    assert ids == {"hd-textures", "hd-textures-skate-1", "hd-textures-skate-2", "hd-textures-skate-it"}
