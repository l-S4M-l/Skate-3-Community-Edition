"""Custom Maps: a map pack is copied into the game's maps folder under its map's name (a download may have changed it), a map that is there is
replaced only after asking, a file that is no pack is refused, and a pack is removed to the Recycle Bin only."""
from __future__ import annotations

import os
import struct
from pathlib import Path

import pytest
from PyQt5.QtCore import QMimeData, QPointF, Qt, QUrl
from PyQt5.QtGui import QDropEvent
from PyQt5.QtWidgets import QFileDialog, QMessageBox

from backend import custom_maps
from backend.errors import ValidationError
from conftest import make_sce
from gui.custom_maps_page import CustomMapsPage


def pack(path: Path, name: str, body: bytes = b"sealed") -> Path:
    """A map pack as the game writes it (viewer/src/map_pack.cpp write_sealed): "S3MP", version, id, sections, META's size, META, the rest."""
    meta = f"name={name}\ntitle=A title\npacked=2026-12-26 15:54:53 UTC\ngameplay=00\n".encode()
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_bytes(b"S3MP" + struct.pack("<I16sII", 2, bytes(16), 2, len(meta)) + meta + body)
    return path


def game(tmp_path: Path) -> Path:
    exe = tmp_path / "game" / "skate 3.exe"
    (exe.parent / "gamedata").mkdir(parents=True)
    exe.write_bytes(b"MZ")
    return exe


@pytest.mark.parametrize("file, packed, name", [
    ("Zen Plaza", "Zen Plaza", "Zen Plaza"),
    ("Zen_Plaza", "Zen Plaza", "Zen Plaza"),        # Discord
    ("Zen.Plaza", "Zen Plaza", "Zen Plaza"),        # GitHub
    ("Zen_Plaza (1)", "Zen Plaza", "Zen Plaza"),    # a browser's second download
    ("Zen Plaza 2", "Zen Plaza", "Zen Plaza 2"),    # renamed by hand: another map
    ("Парк", "Двор", "Парк"),
    ("Zen Plaza", "..\\Zen Plaza", "Zen Plaza"),    # never a path out of the folder
    ("Zen Plaza", "", "Zen Plaza")])
def test_a_pack_is_installed_under_its_maps_name(tmp_path: Path, file: str, packed: str, name: str) -> None:
    assert custom_maps.target_for(pack(tmp_path / f"{file}.s3map", packed), tmp_path / "maps") == tmp_path / "maps" / f"{name}.s3map"


def test_a_file_that_is_not_a_pack_is_refused(tmp_path: Path) -> None:
    for body in (b"", b"S3MP", b"BLENDER-v405" + bytes(64)):
        (tmp_path / "park.s3map").write_bytes(body)
        with pytest.raises(ValidationError, match="park.s3map is not a map pack"):
            custom_maps.target_for(tmp_path / "park.s3map", tmp_path / "maps")


def test_the_maps_the_game_finds_are_listed(tmp_path: Path) -> None:
    folder = custom_maps.maps_folder(game(tmp_path))
    assert folder == tmp_path / "game" / "gamedata" / "maps" and custom_maps.list_maps(folder) == []
    pack(folder / "zen.s3map", "zen"); pack(folder / "Own" / "Grind.S3MAP", "Grind"); pack(folder / "too" / "deep" / "x.s3map", "x")
    pack(folder / "backup" / "old.s3map", "old")
    (folder / "Own" / "Grind.blend").write_bytes(b"BLENDER"); (folder / "Own" / "wall.png").write_bytes(b"PNG")
    assert [(m.name, m.path.suffix) for m in custom_maps.list_maps(folder)] == [("Grind", ".S3MAP"), ("Grind", ".blend"), ("zen", ".s3map")]


def test_a_map_is_replaced_where_it_is_and_joins_its_blend(tmp_path: Path) -> None:
    folder = tmp_path / "maps"
    pack(folder / "Own" / "Grind.s3map", "Grind", b"old"); (folder / "Mine").mkdir(); (folder / "Mine" / "Drydocks.blend").write_bytes(b"BLENDER")
    os.utime(folder / "Mine" / "Drydocks.blend", (1_000, 1_000))
    new = pack(tmp_path / "grind.s3map", "Grind", b"new"); os.utime(new, (500, 500))
    target = custom_maps.target_for(new, folder)
    assert target == folder / "Own" / "Grind.s3map"
    custom_maps.install(new, target)
    assert target.read_bytes() == new.read_bytes() and [p.name for p in target.parent.iterdir()] == ["Grind.s3map"]
    own = pack(tmp_path / "Drydocks.s3map", "Drydocks"); os.utime(own, (500, 500))
    target = custom_maps.target_for(own, folder)
    assert target == folder / "Mine" / "Drydocks.s3map"
    custom_maps.install(own, target)
    assert target.stat().st_mtime > 1_000  # the game plays the newer of the two: the pack that was just installed


def test_the_page_installs_packs_and_asks_before_replacing(qtbot, tmp_path: Path, monkeypatch) -> None:
    exe = game(tmp_path); chosen = {"exe": ""}
    page = CustomMapsPage(lambda: chosen["exe"], lambda function, success: success(function()))
    qtbot.addWidget(page)
    zen, grind = pack(tmp_path / "Zen_Plaza.s3map", "Zen Plaza"), pack(tmp_path / "Grind.s3map", "Grind", b"one")
    page.install([zen])
    assert "Settings > Launch" in page.status.text() and not (exe.parent / "gamedata" / "maps").exists()
    page.refresh()
    assert not page.install_button.isEnabled() and page.empty.title.text() == "No game chosen"

    chosen["exe"] = str(exe); page.refresh()
    assert page.install_button.isEnabled() and page.empty.title.text() == "No custom maps yet"
    (tmp_path / "notes.s3map").write_bytes(b"notes")
    monkeypatch.setattr(QFileDialog, "getOpenFileNames", lambda *a, **k: ([str(zen), str(grind), str(tmp_path / "notes.s3map")], ""))
    page.choose_install()
    assert [page.list.item(i).text() for i in range(page.list.count())] == ["Grind", "Zen Plaza"]
    assert page.status.text().startswith("Installed Zen Plaza, Grind.") and "Not installed: notes.s3map is not a map pack." in page.status.text()

    asked: list[str] = []
    answers = iter([QMessageBox.No, QMessageBox.Yes])
    monkeypatch.setattr(QMessageBox, "question", lambda *a, **k: asked.append(a[2]) or next(answers))
    installed = exe.parent / "gamedata" / "maps" / "Grind.s3map"
    pack(grind, "Grind", b"two")
    page.install([grind])  # No: kept
    assert installed.read_bytes().endswith(b"one") and "Already installed: Grind." in asked[0]
    page.install([grind])
    assert installed.read_bytes().endswith(b"two") and page.list.count() == 2


def test_the_page_removes_a_map_to_the_recycle_bin_only(qtbot, tmp_path: Path, monkeypatch) -> None:
    exe = game(tmp_path)
    grind = pack(exe.parent / "gamedata" / "maps" / "Grind.s3map", "Grind")
    page = CustomMapsPage(lambda: str(exe), lambda function, success: success(function()))
    qtbot.addWidget(page)
    (grind.parent / "Own.blend").write_bytes(b"BLENDER")  # the map maker's own file: not removed here
    page.refresh()
    assert not page.remove_button.isEnabled()
    page.list.setCurrentRow(1)
    assert not page.remove_button.isEnabled() and "Blender file" in page.remove_button.toolTip()
    page.list.setCurrentRow(0)
    assert page.remove_button.isEnabled() and not page.remove_button.toolTip()
    monkeypatch.setattr(QMessageBox, "question", lambda *a, **k: QMessageBox.No)
    page.trash = lambda path: pytest.fail("not asked for")
    page.choose_remove()
    monkeypatch.setattr(QMessageBox, "question", lambda *a, **k: QMessageBox.Yes)
    page.trash = lambda path: False  # no Recycle Bin there, or the file is in use: never deleted for good
    page.choose_remove()
    assert grind.exists() and page.status.text().startswith("Not removed")
    page.trash = lambda path: Path(path).unlink() is None  # (never the real Recycle Bin)
    page.choose_remove()
    assert not grind.exists() and page.list.count() == 1 and "Recycle Bin" in page.status.text()


def test_a_dropped_map_goes_to_the_custom_maps_page(qtbot, services, tmp_path: Path, monkeypatch) -> None:
    from gui.main_window import MainWindow
    monkeypatch.setattr(MainWindow, "_ask", lambda *a: False)  # (the new mod stays off)
    exe = game(tmp_path); services.settings.set("game.executable", str(exe))
    window = MainWindow(services); qtbot.addWidget(window)
    side = window.ui.sideLayout
    assert side.indexOf(window.custom_maps_button) == side.indexOf(window.ui.modsButton) + 1
    mime = QMimeData(); mime.setUrls([QUrl.fromLocalFile(str(f)) for f in (pack(tmp_path / "Zen.Plaza.s3map", "Zen Plaza"), make_sce(tmp_path / "a.sce", "mod_a"))])
    window.dropEvent(QDropEvent(QPointF(5, 5), Qt.CopyAction, mime, Qt.LeftButton, Qt.NoModifier))
    assert window.ui.pages.currentIndex() == window.CUSTOM_MAPS_PAGE and window.custom_maps_button.isChecked()
    qtbot.waitUntil(lambda: window.custom_maps.list.count() == 1 and window.ui.importModButton.isEnabled(), timeout=5000)
    assert (exe.parent / "gamedata" / "maps" / "Zen Plaza.s3map").is_file() and "mod_a" in services.mods.list()
