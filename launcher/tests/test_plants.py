"""The Plants pack (`plants` mods, backend/plants.py): a package whose plants.bin is whole and whose lists the
game can read installs, any other is refused, a launch puts the enabled pack in the game's plants folder (hard links, or copies where the
drive has none), takes it out again and puts the new files there after an update."""
from __future__ import annotations

import json
import os
import struct
import zipfile
from pathlib import Path

import pytest

from backend.errors import ConfirmationRequired, ValidationError
from backend.mod_validator import inspect_package
from backend.plants import PLANTS_TYPE, sync_plants
from backend.services import Services

from conftest import PNG


def words(*values: int) -> bytes:
    return struct.pack(f"<{len(values)}I", *values)


def text(name: str) -> bytes:
    return words(len(name)) + name.encode()


def model(name: str, kind: int) -> bytes:  # one row of pivots, three vertices, one triangle
    return text(name) + words(kind) + struct.pack("<2f", 9.0, 5.0) + words(1) + bytes(32) + words(3, 3) + bytes(3 * 56) + words(0, 1, 2)


def plants_bin(*models: bytes, picture: tuple[int, int] = (2, 2), colour: int = 1) -> bytes:
    return (b"S3TT" + words(3, 1) + text("oak_leaf") + words(*picture) + bytes(16) + words(1) + text("leaf_oak") + words(colour, 1, 1, 1) + struct.pack("<f", 0.42)
            + words(len(models)) + b"".join(models))


WHOLE = plants_bin(model("oak_a", 0), model("oak_a_far", 0), model("daisy_a", 2))
FILES = {"mod/plants.bin": WHOLE,
         "mod/rules.txt": b"# what grows on what\nground 0x1 lawn\nstrip 0x2 # an old tree\ncover lawn,bed daisy_a 0.5 1 0.4 6 120 0.5 0.7\nagain daisy_a 0.1 1 400\n",
         "mod/University.txt": b"tone oak_a 1 0.9 1.1\r\nplant oak_a 1.5 2 -3e1 90 1.1\r\nflowers daisy_a,daisy_a 1 2 1.5 12 1\r\n",
         "mod/trunks-University.txt": b"trunk 1.5 2 -30 0.3 0.25 0 0.01 3 # 0 m oak_a\n",
         "mod/LICENSES.md": b"CC0"}


def make_plants_sce(path: Path, change: dict[str, bytes | None] | None = None, version: str = "1.0.0") -> Path:
    with zipfile.ZipFile(path, "w", zipfile.ZIP_DEFLATED) as archive:
        archive.writestr("info.json", json.dumps({"id": "plants", "name": "Plants", "version": version, "type": PLANTS_TYPE}))
        archive.writestr("thumb.png", PNG)
        for name, data in (FILES | (change or {})).items():
            if data is not None:
                archive.writestr(name, data)
    return path


def test_a_plants_package_installs(services: Services, tmp_path: Path) -> None:
    package = make_plants_sce(tmp_path / "Plants.sce")
    assert inspect_package(package).warnings == []
    assert services.mods.install(package).type == PLANTS_TYPE
    assert (services.paths.mods / "plants" / "mod" / "plants.bin").read_bytes() == WHOLE


def test_a_pack_for_no_map_installs_with_a_warning(tmp_path: Path) -> None:
    assert "every map keeps its own plants" in inspect_package(make_plants_sce(tmp_path / "a.sce", {"mod/University.txt": None})).warnings[0]


@pytest.mark.parametrize("change, message", [
    ({"mod/plants.bin": None}, "needs mod/plants.bin"),
    ({"mod/plants.bin": b"PK\x03\x04 something else"}, "not a plants file"),
    ({"mod/plants.bin": WHOLE.replace(b"S3TT\x03", b"S3TT\x04")}, "not a plants file"),
    ({"mod/plants.bin": b"S3TT"}, "not a plants file"),
    ({"mod/plants.bin": WHOLE[:-1]}, "ends early"),
    ({"mod/plants.bin": WHOLE[:60]}, "ends early"),
    ({"mod/plants.bin": plants_bin(model("daisy_a", 2), picture=(65536, 65536))}, "size of its picture"),
    ({"mod/plants.bin": plants_bin(model("daisy_a", 2), colour=2)}, "has no picture"),
    ({"mod/plants.bin": plants_bin(model("oak_a", 0), model("daisy_a", 2))}, "no far version"),
    ({"mod/plants.bin": plants_bin(model("daisy_a", 9))}, "the kind of its plant"),
    ({"mod/plants.bin": plants_bin()}, "no plants in it"),
    ({"mod/University.txt": b"plant oak_a 1 2 3 90\n"}, "University.txt line 1: not a line"),
    ({"mod/University.txt": b"\nplant oak_a 1 2 three 90 1\n"}, "line 2: not a line"),
    ({"mod/University.txt": b"plant oak_a 1 2 nan 90 1\n"}, "line 1: not a line"),
    ({"mod/University.txt": b"plant oak_a 1 2 1e30 90 1\n"}, "line 1: not a line"),
    ({"mod/University.txt": b"plant elm_z 1 2 3 90 1\n"}, "has no plant 'elm_z'"),
    ({"mod/rules.txt": bytes(range(256))}, "rules.txt line"),
    ({"mod/University.txt": b"flowers daisy_a 1 2 1000 12 1\n"}, "line 1: a bed"),  # (these would keep the game loading for minutes)
    ({"mod/University.txt": b"flowers daisy_a 1 2 250 12 1\n" * 4}, "too many plants"),
    ({"mod/rules.txt": b"cover lawn daisy_a 100 1 0 1 400 0 0\n"}, "too many plants"),
    ({"mod/rules.txt": b"cover lawn daisy_a 50 1 0 1 400 0 0\n", "mod/University.txt": b"again daisy_a 50 1 400\n"}, "university.txt: too many plants"),
    ({"mod/rules.txt": b"cover lawn daisy_a .1 1 0 1 100 0 0\n" * 201}, "too many plants"),
])
def test_a_package_the_game_cannot_use_is_refused(tmp_path: Path, change: dict[str, bytes | None], message: str) -> None:
    with pytest.raises(ValidationError, match=message):
        inspect_package(make_plants_sce(tmp_path / "bad.sce", change))


def test_a_file_cut_off_or_changed_on_the_way_is_refused_and_the_installed_pack_stays(services: Services, tmp_path: Path) -> None:
    package = make_plants_sce(tmp_path / "Plants.sce")
    services.mods.install(package)
    whole = package.read_bytes()
    at = whole.index(b"mod/University.txt") + len("mod/University.txt") + 5
    for name, data in (("cut.sce", whole[:len(whole) // 2]), ("changed.sce", whole[:at] + bytes([whole[at] ^ 0xFF]) + whole[at + 1:])):
        (tmp_path / name).write_bytes(data)
        with pytest.raises(Exception):
            services.mods.install(tmp_path / name, replace=True)
    assert (services.paths.mods / "plants" / "mod" / "plants.bin").read_bytes() == WHOLE and services.mods.get("plants").version == "1.0.0"


@pytest.mark.parametrize("links", [True, False])
def test_a_launch_puts_the_enabled_pack_in_the_games_folder(services: Services, tmp_path: Path, monkeypatch, links: bool) -> None:
    if not links:  # a drive without hard links (exFAT, FAT32), or the launcher on another drive
        def refuse(source, target): raise OSError(1, "Incorrect function")
        monkeypatch.setattr(os, "link", refuse)
    game = tmp_path / "game"
    (game / "gamedata").mkdir(parents=True)
    services.mods.install(make_plants_sce(tmp_path / "Plants.sce"))
    placed, kept = game / "gamedata" / "plants" / "plants" / "mod" / "plants.bin", services.paths.mods / "plants" / "mod" / "plants.bin"
    first = sync_plants(game, services.paths.mods, [("plants", "1.0.0")])
    assert first.staged == first.copied == ("plants",) and placed.read_bytes() == WHOLE and placed.samefile(kept) == links
    assert sync_plants(game, services.paths.mods, [("plants", "1.0.0")]).copied == ()  # (nothing changed: nothing copied)
    # an update: the new files are there at the next launch
    newer = make_plants_sce(tmp_path / "Plants2.sce", {"mod/University.txt": b"plant daisy_a 1 2 3 0 1\n"}, "1.1.0")
    with pytest.raises(ConfirmationRequired):
        services.mods.install(newer)
    services.mods.install(newer, replace=True)
    assert sync_plants(game, services.paths.mods, [("plants", "1.1.0")]).copied == ("plants",)
    assert placed.with_name("University.txt").read_bytes() == b"plant daisy_a 1 2 3 0 1\n" and placed.read_bytes() == WHOLE
    # switched off: out of the game's folder, the installed mod untouched
    assert sync_plants(game, services.paths.mods, []).removed == ("plants",)
    assert not placed.exists() and kept.read_bytes() == WHOLE and [p.name for p in (game / "gamedata" / "plants").iterdir()] == []
