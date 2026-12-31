"""The Reel page: the game's demos (subfolders too) and saved replays are listed newest first with their map and length, a demo (or a saved
replay's ride) is exported as a .s3demo, a name is checked by the game's Rename Demo rule, and Render builds the game's hidden render
command (a saved replay's ride unpacked, with its take's or edit's trim). The exported videos are listed with them, with a frame of each."""
from __future__ import annotations

import base64
import json
import os
import struct
import time
from pathlib import Path

import pytest

from backend import reel
from backend.errors import ValidationError

VIDEO = base64.b64decode(  # 3 s of green, 64 x 36 (H.264, ffmpeg)
    "AAAAIGZ0eXBpc29tAAACAGlzb21pc28yYXZjMW1wNDEAAAAIZnJlZQAAAwBtZGF0AAACcgYF//9u3EXpvebZSLeWLNgg2SPu73gyNjQgLSBjb3JlIDE2NSByMzIyMyAwNDgwY2IwIC0gSC4yNjQvTV"
    "BFRy00IEFWQyBjb2RlYyAtIENvcHlsZWZ0IDIwMDMtMjAyNSAtIGh0dHA6Ly93d3cudmlkZW9sYW4ub3JnL3gyNjQuaHRtbCAtIG9wdGlvbnM6IGNhYmFjPTEgcmVmPTE2IGRlYmxvY2s9MTowOjAg"
    "YW5hbHlzZT0weDM6MHgxMzMgbWU9dW1oIHN1Ym1lPTEwIHBzeT0xIHBzeV9yZD0xLjAwOjAuMDAgbWl4ZWRfcmVmPTEgbWVfcmFuZ2U9MjQgY2hyb21hX21lPTEgdHJlbGxpcz0yIDh4OGRjdD0xIG"
    "NxbT0wIGRlYWR6b25lPTIxLDExIGZhc3RfcHNraXA9MSBjaHJvbWFfcXBfb2Zmc2V0PS0yIHRocmVhZHM9MSBsb29rYWhlYWRfdGhyZWFkcz0xIHNsaWNlZF90aHJlYWRzPTAgbnI9MCBkZWNpbWF0"
    "ZT0xIGludGVybGFjZWQ9MCBibHVyYXlfY29tcGF0PTAgY29uc3RyYWluZWRfaW50cmE9MCBiZnJhbWVzPTAgd2VpZ2h0cD0yIGtleWludD0yNTAga2V5aW50X21pbj0yIHNjZW5lY3V0PTQwIGludH"
    "JhX3JlZnJlc2g9MCByY19sb29rYWhlYWQ9NjAgcmM9Y3JmIG1idHJlZT0xIGNyZj0yMy4wIHFjb21wPTAuNjAgcXBtaW49MCBxcG1heD02OSBxcHN0ZXA9NCBpcF9yYXRpbz0xLjQwIGFxPTE6MS4w"
    "MACAAAAAJGWIggK//uzPfgUwnjL80EUVtvfnXjmNOmhXTodIYSFbFALjYQAAAApBmh2IK//+1qkOAAAADkGaK/BBkymEFP/+1pQtAAAAD0GaOTwQeTKYEFP//taULAAAAA9Bmkl8EH5MpgEFP/7WlC"
    "0AAAAQQZpZvBB/kymAEEv//rU5WQAAAx9tb292AAAAbG12aGQAAAAAAAAAAAAAAAAAAAPoAAALuAABAAABAAAAAAAAAAAAAAAAAQAAAAAAAAAAAAAAAAAAAAEAAAAAAAAAAAAAAAAAAEAAAAAAAAAA"
    "AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAACAAACbnRyYWsAAABcdGtoZAAAAAMAAAAAAAAAAAAAAAEAAAAAAAALuAAAAAAAAAAAAAAAAAAAAAAAAQAAAAAAAAAAAAAAAAAAAAEAAAAAAAAAAAAAAAAAAE"
    "AAAAAAQAAAACQAAAAAACRlZHRzAAAAHGVsc3QAAAAAAAAAAQAAC7gAAAAAAAEAAAAAAeZtZGlhAAAAIG1kaGQAAAAAAAAAAAAAAAAAAEAAAADAAFXEAAAAAAAtaGRscgAAAAAAAAAAdmlkZQAAAAAA"
    "AAAAAAAAAFZpZGVvSGFuZGxlcgAAAAGRbWluZgAAABR2bWhkAAAAAQAAAAAAAAAAAAAAJGRpbmYAAAAcZHJlZgAAAAAAAAABAAAADHVybCAAAAABAAABUXN0YmwAAADBc3RzZAAAAAAAAAABAAAAsW"
    "F2YzEAAAAAAAAAAQAAAAAAAAAAAAAAAAAAAAAAQAAkAEgAAABIAAAAAAAAAAEMTGF2YyBsaWJ4MjY0AAAAAAAAAAAAAAAAAAAAAAAAAAAY//8AAAA3YXZjQwFkAAr/4QAaZ2QACqxMIiP8+AiAAAAD"
    "AIAAAAMCB4kTCMABAAZo6EMPLIv9+PgAAAAAEHBhc3AAAAABAAAAAQAAABRidHJ0AAAAAAAAB+oAAAAAAAAAGHN0dHMAAAAAAAAAAQAAAAYAACAAAAAAFHN0c3MAAAAAAAAAAQAAAAEAAAAcc3RzYw"
    "AAAAAAAAABAAAAAQAAAAYAAAABAAAALHN0c3oAAAAAAAAAAAAAAAYAAAKeAAAADgAAABIAAAATAAAAEwAAABQAAAAUc3RjbwAAAAAAAAABAAAAMAAAAD11ZHRhAAAANW1ldGEAAAAAAAAAIWhkbHIA"
    "AAAAAAAAAG1kaXJhcHBsAAAAAAAAAAAAAAAACGlsc3Q=")


def at_once(function, success, failure) -> None:
    """MainWindow._work without its thread."""
    try: result = function()
    except Exception as exc: failure(exc)
    else: success(result)


def game(tmp_path: Path) -> Path:
    exe = tmp_path / "game" / "skate 3.exe"
    (exe.parent / "gamedata").mkdir(parents=True)
    exe.write_bytes(b"MZ")
    return exe


def demo_text(map_name: str = "University.skate", clip: str | None = "600 3300", thumb: bytes = b"") -> bytes:
    lines = ["S3DEMO 2", "build dev", f"map {map_name}", "set record 1", "profile 2", "| select\tArm\t1\t2", "| map nope"]
    if clip: lines.append(f"clip {clip}")
    if thumb: lines.append(f"thumb {thumb.hex()}")
    return ("\n".join(lines) + "\ndata lzms 4 4\n").encode() + b"\x00\x01\x02\x03\nend 10\n"


def bundle(manifest: dict, files: dict[str, bytes]) -> bytes:
    """A saved replay as replay/studio bundle.cpp writes it."""
    body = json.dumps(manifest).encode()
    out = b"S3REPLAY 1\n" + b"manifest %d\n" % len(body) + body + b"\n"
    for name, data in files.items():
        out += f"file {name} {len(data)}\n".encode() + data + b"\n"
    return out + b"end\n"


def jpeg() -> bytes:
    """A 32 x 18 green JPEG (the game's 320 x 180 picture, smaller)."""
    from PyQt5.QtCore import QBuffer, QByteArray, QIODevice
    from PyQt5.QtGui import QColor, QImage
    image = QImage(32, 18, QImage.Format_RGB32); image.fill(QColor(0, 200, 0))
    data = QByteArray(); buffer = QBuffer(data); buffer.open(QIODevice.WriteOnly); image.save(buffer, "JPG")
    return bytes(data)


def hex_double(v: float) -> str:
    return int.from_bytes(struct.pack("<d", v), "little").to_bytes(8, "big").hex()


def write(path: Path, data: bytes, minutes_ago: int) -> Path:
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_bytes(data)
    stamp = time.time() - minutes_ago * 60
    os.utime(path, (stamp, stamp))
    return path


@pytest.fixture
def folder(tmp_path: Path) -> tuple[Path, Path, Path]:
    exe = game(tmp_path)
    demos, replays, _ = reel.folders(exe)
    assert demos == exe.parent / "gamedata" / "demos" and replays == exe.parent / "gamedata" / "replay-edits"
    write(demos / "University-20261219-101500.s3demo", demo_text(), 30)
    write(demos / "PBs" / "pb-run.s3demo", demo_text("DownTown.skate", "0 5400", jpeg()), 10)
    write(demos / "whole-run.s3demo", demo_text(clip=None), 50)
    write(demos / "broken.s3demo", b"not a demo\n", 5)
    (demos / "folder.s3demo").mkdir()
    take = f"take {hex_double(45.0)} {hex_double(0.0)} {hex_double(0.25)} {hex_double(0.75)}\ncamera 0\n".encode()
    write(replays / "my line.s3replay", bundle({"format": "skate3-replay-project", "name": "replay-x", "map": "Industrial.skate", "seconds": 12.5,
                                                "edit": {"format": "skate3-replay-edit", "length": 45.0, "in": 0, "out": 0, "camera": []}},
                                               {"clip.s3demo": demo_text("Industrial.skate"), "take.txt": take}), 20)
    write(replays / "junk.s3replay", b"S3REPLAY 1\nmanifest 99\n{", 1)
    return exe, demos, replays


def test_items_are_listed_newest_first_with_map_and_length(folder) -> None:
    exe, demos, replays = folder
    items = reel.list_items(demos, replays)
    assert [(i.name, i.demo, i.map, i.seconds, i.folder) for i in items] == [
        ("pb-run", True, "DownTown", 90.0, "PBs"), ("my line", False, "Industrial", 12.5, ""),
        ("University-20261219-101500", True, "University", 45.0, ""), ("whole-run", True, "University", None, "")]
    assert [reel.length_text(i.seconds) for i in items] == ["1 min 30 s", "12 s", "45 s", ""]
    assert items[0].thumb == jpeg() and items[0].thumb[:2] == b"\xff\xd8" and items[1].thumb == b"" and reel.thumb_of("zz") == b""
    assert reel.list_items(exe.parent / "none", exe.parent / "none") == []


def test_export_writes_the_demo_or_the_replays_ride(folder, tmp_path: Path) -> None:
    _, demos, replays = folder
    items = {i.name: i for i in reel.list_items(demos, replays)}
    (tmp_path / "out").mkdir()  # (the save dialog gives a folder that is there)
    out = reel.export(items["pb-run"], tmp_path / "out" / "copy")
    assert out.name == "copy.s3demo" and out.read_bytes() == (demos / "PBs" / "pb-run.s3demo").read_bytes()
    ride = reel.export(items["my line"], tmp_path / "out" / "ride.s3demo")
    assert ride.read_bytes() == demo_text("Industrial.skate") and reel.demo_header(ride)["map"] == "Industrial.skate"
    assert not list((tmp_path / "out").glob(".*.tmp"))


def test_adding_copies_under_a_free_name_and_never_twice(folder, tmp_path: Path) -> None:
    exe, demos, replays = folder
    sent = write(tmp_path / "sent" / "pb-run.S3DEMO", demo_text("Industrial.skate"), 600)
    assert reel.add(sent, exe) == (demos / "pb-run.s3demo", True) and sent.exists()  # (PBs has a pb-run of its own)
    assert (demos / "pb-run.s3demo").read_bytes() == sent.read_bytes() and reel.list_items(demos, replays)[0].path == demos / "pb-run.s3demo"
    other = write(tmp_path / "other" / "pb-run.s3demo", demo_text("Industrial.skate", "0 60"), 600)
    assert reel.add(other, exe) == (demos / "pb-run (2).s3demo", True)  # another run of that name: neither is lost
    assert (demos / "pb-run.s3demo").read_bytes() == sent.read_bytes() and (demos / "pb-run (2).s3demo").read_bytes() == other.read_bytes()
    files = {p: p.read_bytes() for p in demos.rglob("*") if p.is_file()}
    assert reel.add(sent, exe) == (demos / "pb-run.s3demo", False) and reel.add(other, exe) == (demos / "pb-run (2).s3demo", False)
    own = demos / "PBs" / "pb-run.s3demo"
    assert reel.add(own, exe) == (own, False)  # the game's own, from a folder in the demos folder
    for name, data, why in (("notes", b"hello", "not a demo"), ("cut", demo_text()[:-8], "cut short"), ("header", b"S3DEMO 2\nmap a\n", "cut short"),
                            ("odd", b"S3DEMO 2\nprofile many\n", "damaged"), ("huge", b"S3DEMO 2\nprofile 99999999999999\n", "cut short")):
        with pytest.raises(ValidationError, match=why): reel.add(write(tmp_path / f"{name}.s3demo", data, 0), exe)
    assert {p: p.read_bytes() for p in demos.rglob("*") if p.is_file()} == files  # nothing changed, no temporary file left
    assert reel.add(write(tmp_path / "my line.s3replay", bundle({"format": "skate3-replay-project"}, {}), 0), exe) == (replays / "my line (2).s3replay", True)
    with pytest.raises(ValidationError): reel.add(replays / "junk.s3replay", exe)


def test_dropped_demos_are_added_and_the_last_is_picked(qtbot, services, folder, tmp_path: Path, monkeypatch) -> None:
    from conftest import make_sce
    from PyQt5.QtCore import QMimeData, QPoint, QPointF, Qt, QUrl
    from PyQt5.QtGui import QDragEnterEvent, QDropEvent
    from gui.main_window import MainWindow
    exe, demos, _ = folder
    monkeypatch.setattr(MainWindow, "_ask", lambda *a: False)  # (the new mod stays off)
    window = MainWindow(services); qtbot.addWidget(window); page = window.reel

    def drop(*files: Path) -> None:
        mime = QMimeData(); mime.setUrls([QUrl.fromLocalFile(str(f)) for f in files])
        enter = QDragEnterEvent(QPoint(5, 5), Qt.CopyAction, mime, Qt.LeftButton, Qt.NoModifier); enter.ignore(); window.dragEnterEvent(enter)
        assert enter.isAccepted() and window.drop_overlay.isVisibleTo(window)
        window.dropEvent(QDropEvent(QPointF(5, 5), Qt.CopyAction, mime, Qt.LeftButton, Qt.NoModifier))
        assert not window.drop_overlay.isVisibleTo(window) and window.ui.pages.currentIndex() == window.REEL_PAGE and window.reel_button.isChecked()

    first, last = write(tmp_path / "first.s3demo", demo_text(clip="0 90"), 900), write(tmp_path / "last.s3demo", demo_text("Industrial.skate"), 900)
    drop(first); qtbot.waitUntil(lambda: "Choose skate 3.exe" in page.status.text(), timeout=5000)  # no game yet

    services.settings.set("game.executable", str(exe))
    page.refresh(); page.pbs_button.click(); page.search.setText("pb"); page.stack.setCurrentWidget(page.player)
    drop(first, write(tmp_path / "bad.s3demo", b"no demo", 0), make_sce(tmp_path / "a.sce", "mod_a"), last)
    qtbot.waitUntil(lambda: page.status.text().startswith("Added") and window.ui.importModButton.isEnabled(), timeout=5000)
    assert page.status.text() == "Added first, last.\nNot added: bad.s3demo is not a demo file." and "mod_a" in services.mods.list()
    assert page.stack.currentIndex() == 0 and page._selected().path == demos / "last.s3demo" and {e.name for e in page.items[:2]} == {"first", "last"}
    assert page.search.text() == "" and page.all_button.isChecked() and not page.list.topLevelItem(0).isHidden() and first.exists()

    drop(first); qtbot.waitUntil(lambda: page.status.text() == "Already here: first.", timeout=5000)
    assert page._selected().path == demos / "first.s3demo" and len(page.items) == 6
    more = [write(tmp_path / f"n{i}.s3demo", demo_text(clip=f"0 {i + 1}"), 900) for i in range(6)]
    drop(*more); qtbot.waitUntil(lambda: page.status.text() == "Added n0, n1, n2, n3 and 2 more.", timeout=5000)


def test_rename_follows_the_games_rule(folder) -> None:
    _, demos, replays = folder
    items = {i.name: i for i in reel.list_items(demos, replays)}
    for bad in ("", "  ..", "a/b", "what?", "CON", "com1.txt"):
        with pytest.raises(ValidationError):
            reel.rename(items["whole-run"], bad)
    with pytest.raises(ValidationError, match="already called"):
        reel.rename(items["whole-run"], "University-20261219-101500")
    target = reel.rename(items["whole-run"], "  my best line. ")
    assert target == demos / "my best line.s3demo" and target.exists() and not (demos / "whole-run.s3demo").exists()
    assert reel.rename(items["my line"], "kept").suffix == ".s3replay"


def test_render_runs_the_game_hidden_into_the_videos_folder(folder, tmp_path: Path) -> None:
    exe, demos, replays = folder
    items = {i.name: i for i in reel.list_items(demos, replays)}
    (exe.parent / "gamedata" / "videos").mkdir()
    (exe.parent / "gamedata" / "videos" / "pb-run.mp4").write_bytes(b"taken")
    run = reel.render_run(exe, items["pb-run"], tmp_path / "work")
    assert run.video == exe.parent / "gamedata" / "videos" / "pb-run (2).mp4" and run.work is None and run.cwd == exe.parent
    assert run.command == [str(exe), "--hidden", "--audio-out", "null", "--demo-child", "--demo-play", str(demos / "PBs" / "pb-run.s3demo"),
                           "--render", "1920x1080", "--fps", "60", "--output", str(run.video)]
    # a saved replay: its ride unpacked, its take with the take's trim (a quarter to three quarters of the clip's ticks 600..3300)
    run = reel.render_run(exe, items["my line"], tmp_path / "work")
    assert run.work is not None and (run.work / "clip.s3demo").read_bytes() == demo_text("Industrial.skate")
    assert run.command[6] == str(run.work / "clip.s3demo")
    assert run.command[-4:] == ["--render-trim", "1275,2625", "--render-take", str(run.work / "take.txt")]
    reel.finish(run)
    assert not run.work.exists()
    with pytest.raises(ValidationError):
        reel.render_run(exe.parent / "missing.exe", items["pb-run"], tmp_path / "work")


def test_render_uses_an_advanced_edit_with_its_trim_and_packs(folder, tmp_path: Path) -> None:
    exe, _, replays = folder
    edit = {"format": "skate3-replay-edit", "length": 45.0, "in": 5.0, "out": 20.0, "camera": [{"t": 1.0}], "fx": []}
    path = write(replays / "edited.s3replay", bundle({"format": "skate3-replay-project", "map": "University.skate", "seconds": 45.0, "edit": edit},
                                                     {"clip.s3demo": demo_text(), "fx/pack/info.json": b"{}"}), 0)
    item = next(i for i in reel.list_items(*reel.folders(exe)[:2]) if i.path == path)
    run = reel.render_run(exe, item, tmp_path / "work")
    assert "--render-edit" in run.command and json.loads((run.work / "edit.json").read_text())["in"] == 5.0
    assert run.command[run.command.index("--render-fx-dir") + 1] == str(run.work / "fx") and (run.work / "fx" / "pack" / "info.json").exists()
    assert run.command[run.command.index("--render-trim") + 1] == "900,1800"  # 600 + 5 s, 600 + 20 s
    reel.finish(run)


@pytest.mark.parametrize("name", ["fx/../../planted/plugin.dll", "../plugin.dll", "fx\\..\\..\\plugin.dll", "/plugin.dll", "C:plugin.dll", "fx//a", "fx/ a", "fx/a\tb"])
def test_a_replays_files_stay_in_its_own_folder(folder, tmp_path: Path, name: str) -> None:
    exe, _, replays = folder
    edit = {"length": 45.0, "camera": [{"t": 1.0}]}
    path = write(replays / "shared.s3replay", bundle({"format": "skate3-replay-project", "edit": edit}, {"clip.s3demo": demo_text(), name: b"MZ"}), 0)
    item = next(i for i in reel.list_items(*reel.folders(exe)[:2]) if i.path == path)
    before = set(tmp_path.rglob("*"))
    with pytest.raises(ValidationError, match="not allowed"):
        reel.render_run(exe, item, tmp_path / "work")
    assert {p for p in set(tmp_path.rglob("*")) - before if p.is_file()} == set()


def test_progress_lines() -> None:
    assert reel.progress("DEMO rendering 42 % (frame 10 of 24, 3 a second)") == 42
    assert reel.progress("DEMO render done: x.mp4") is None


def test_the_page_lists_marks_demos_and_deletes_after_asking(qtbot, folder, tmp_path: Path, monkeypatch) -> None:
    from PyQt5.QtWidgets import QMessageBox
    from gui.reel_page import ReelPage
    exe, demos, _ = folder
    page = ReelPage(lambda: str(exe), tmp_path / "work", at_once); qtbot.addWidget(page)
    page.refresh()
    rows = [page.list.topLevelItem(i) for i in range(page.list.topLevelItemCount())]
    assert [r.text(0) for r in rows] == ["pb-run", "my line", "University-20261219-101500", "whole-run"]
    assert [r.text(1) for r in rows][:2] == ["DownTown", "Industrial"] and rows[0].text(2) == "1 min 30 s" and rows[3].text(2) == "-"
    # each row's picture (a dark tile without one) with the red dot in its corner for a demo; a saved replay has no dot
    first = rows[0].icon(0).pixmap(96, 54).toImage()
    dot, picture = first.pixelColor(11, 11), first.pixelColor(60, 30)
    assert (dot.red(), dot.green() < 100) == (224, True) and picture.green() > 150 and picture.red() < 60  # the green JPEG
    tile = rows[1].icon(0).pixmap(96, 54).toImage().pixelColor(11, 11)
    assert (tile.red(), tile.green(), tile.blue()) == (29, 32, 38)
    assert not page.delete_button.isEnabled()
    binned: list[str] = []
    page.trash = lambda path: binned.append(Path(path).name) or Path(path).unlink() is None  # (never the real Recycle Bin)
    answers = iter([QMessageBox.No])
    monkeypatch.setattr(QMessageBox, "question", lambda *a, **k: next(answers))
    rows[0].setSelected(True)
    assert page.delete_button.isEnabled() and page.render_button.text() == "Export Video" and page.play_button.isHidden()
    page.choose_delete()  # asked, kept
    assert (demos / "PBs" / "pb-run.s3demo").exists()
    answers = iter([QMessageBox.Yes])
    page.choose_delete()
    assert binned == ["pb-run.s3demo"] and page.list.topLevelItemCount() == 3 and "Recycle Bin" in page.status.text()
    page.list.topLevelItem(0).setSelected(True)
    page.rename_to(page._selected(), "bad/name")
    assert "Not renamed" in page.status.text()
    page.rename_to(page._selected(), "Best Line")
    assert page._selected().name == "Best Line" and (tmp_path / "game" / "gamedata" / "replay-edits" / "Best Line.s3replay").exists()


def test_the_page_filters_by_pbs_map_challenge_and_search_in_both_views(qtbot, tmp_path: Path) -> None:
    from gui.reel_page import ReelPage
    exe = tmp_path / "game" / "skate 3.exe"; write(exe, b"MZ", 0)
    demos = exe.parent / "gamedata" / "demos"
    def demo(name: str, world: str, spot: str, age: int) -> None:
        line = f"set spot online|id|Session Spot|{spot}|\n" if spot else ""
        write(demos / name, demo_text(world).replace(b"map ", line.encode() + b"map ", 1), age)
    demo("line.s3demo", "University.skate", "", 1)
    demo("PBs/Megapark PB 10.s3demo", "University.skate", "Megapark", 2)
    demo("PBs/The Ditch PB 20.s3demo", "University.skate", "The Ditch", 3)
    demo("PBs/Bus Stop PB 30.s3demo", "DownTown.skate", "Bus Stop", 4)
    saved: list[str] = []
    page = ReelPage(lambda: str(exe), tmp_path / "work", at_once, "grid", saved.append); qtbot.addWidget(page); page.refresh()

    def shown() -> list[str]:
        rows = [e.name for i, e in enumerate(page.items) if not page.grid.item(i).isHidden()]
        assert rows == [e.name for i, e in enumerate(page.items) if not page.list.topLevelItem(i).isHidden()]
        return rows

    def names(box) -> list[str]:
        return [box.itemText(i) for i in range(box.count())]

    assert page.view is page.grid and len(shown()) == 4 and page.challenge_box.isHidden() and names(page.map_box) == ["All maps", "DownTown", "University"]
    page.pbs_button.click()
    assert len(shown()) == 3 and not page.challenge_box.isHidden() and names(page.challenge_box) == ["All challenges", "Bus Stop", "Megapark", "The Ditch"]
    page.map_box.setCurrentText("University")
    assert names(page.challenge_box) == ["All challenges", "Megapark", "The Ditch"]
    page.challenge_box.setCurrentText("The Ditch"); assert shown() == ["The Ditch PB 20"]
    page.map_box.setCurrentText("DownTown"); assert shown() == ["Bus Stop PB 30"]  # (no such challenge there: all of them again)
    page.map_box.setCurrentIndex(0); page.all_button.click(); page.search.setText("park mega"); assert shown() == ["Megapark PB 10"]
    page.grid.item(1).setSelected(True); assert page._selected().name == "Megapark PB 10"
    page.list_button.click()
    assert saved == ["list"] and page.view is page.list and page._selected().name == "Megapark PB 10"  # the pick stays
    page.search.setText("nothing like it")
    assert shown() == [] and page._selected() is None and not page.none.isHidden() and not page.delete_button.isEnabled()


def test_only_whole_videos_are_listed(folder) -> None:
    exe, demos, replays = folder
    videos = reel.folders(exe)[2]
    write(videos / "line.mp4", VIDEO, 15)
    at = VIDEO.index(b"moov") - 4  # (the header, after or before the picture data)
    size = int.from_bytes(VIDEO[at:at + 4], "big")
    data = VIDEO[:at] + VIDEO[at + size:]
    write(videos / "still rendering.mp4", data, 0)
    write(videos / "header first, cut.mp4", VIDEO[at:at + size] + data[:-9], 0)
    write(videos / "cut.mp4", VIDEO[:len(VIDEO) // 2], 0)
    write(videos / "empty.mp4", b"", 0); write(videos / "junk.mp4", b"no video at all" * 9, 0); write(videos / "notes.txt", b"x", 0)
    (videos / "folder.mp4").mkdir()
    listed = reel.list_items(demos, replays, videos)
    assert [(i.name, i.kind, i.seconds) for i in listed if i.kind != "demo"] == [("line", "video", 3.0), ("my line", "saved replay", 12.5)]
    assert [i.name for i in listed].index("line") == 1  # newest first, among the others


def test_a_video_is_copied_and_renamed(folder, tmp_path: Path) -> None:
    exe, demos, replays = folder
    path = write(reel.folders(exe)[2] / "line.mp4", VIDEO, 15)
    item = next(i for i in reel.list_items(demos, replays, path.parent) if i.video)
    assert reel.export(item, tmp_path / "copy") == tmp_path / "copy.mp4" and (tmp_path / "copy.mp4").read_bytes() == VIDEO and path.exists()
    assert reel.export(item, path).read_bytes() == VIDEO  # (over itself: still whole)
    write(path.with_name("taken.mp4"), VIDEO, 1)
    with pytest.raises(ValidationError, match="Another video"):
        reel.rename(item, "taken")
    assert reel.rename(item, "best line") == path.with_name("best line.mp4")


@pytest.mark.skipif(os.name != "nt", reason="Windows' own thumbnails")
def test_a_videos_picture_is_a_frame_of_it(tmp_path: Path) -> None:
    from PyQt5.QtCore import QSize
    from gui.video_frame import video_frame
    green = video_frame(write(tmp_path / "line.mp4", VIDEO, 0), QSize(416, 234))
    middle = green.pixelColor(green.width() // 2, green.height() // 2)
    assert green.width() * 9 == green.height() * 16 and middle.green() > 150 and middle.red() < 60 and middle.blue() < 60
    assert video_frame(write(tmp_path / "junk.mp4", b"no video", 0), QSize(416, 234)).isNull() and video_frame(tmp_path / "none.mp4", QSize(9, 9)).isNull()


def test_the_page_shows_plays_exports_and_deletes_videos(qtbot, folder, tmp_path: Path, monkeypatch) -> None:
    from PyQt5.QtCore import QSize
    from PyQt5.QtGui import QColor, QImage
    from PyQt5.QtWidgets import QFileDialog, QMessageBox
    from gui import reel_page
    exe, _, _ = folder
    videos = reel.folders(exe)[2]
    asked: list[str] = []
    def frame(path: Path, size: QSize) -> QImage:
        asked.append(path.name)
        if path.stem == "no codec": return QImage()
        picture = QImage(64, 36, QImage.Format_RGB32); picture.fill(QColor(0, 200, 0)); return picture
    monkeypatch.setattr(reel_page, "video_frame", frame)
    page = reel_page.ReelPage(lambda: str(exe), tmp_path / "work", at_once); qtbot.addWidget(page); page.refresh()
    page.videos_button.click()
    assert not page.none.isHidden() and "Export Video" in page.none.text() and page.map_box.isHidden()  # none yet: how to make one
    write(videos / "line.mp4", VIDEO, 15); write(videos / "no codec.mp4", VIDEO, 16); write(videos / "broken.mp4", b"x", 1)
    page.refresh()

    def shown() -> list[str]:
        return [e.name for i, e in enumerate(page.items) if not page.list.topLevelItem(i).isHidden()]

    assert shown() == ["line", "no codec"] and page.none.isHidden()
    row = page.list.topLevelItem(page.items.index(next(e for e in page.items if e.name == "line")))
    picture = row.icon(0).pixmap(96, 54).toImage()
    assert picture.pixelColor(60, 30).green() > 150 and picture.pixelColor(11, 12).red() > 200  # its frame, with the white play sign
    page.refresh()
    assert asked == ["line.mp4", "no codec.mp4"]  # (each asked for once)
    page.search.setText("CODEC"); assert shown() == ["no codec"]
    page.search.clear(); page.all_button.click(); assert len(shown()) == 6 and not page.map_box.isHidden()
    page.pbs_button.click(); assert shown() == ["pb-run"]
    page.videos_button.click()

    page.list.topLevelItem([e.name for e in page.items].index("line")).setSelected(True)
    assert not page.play_button.isHidden() and page.render_button.isHidden() and page.export_button.text() == "Export Copy…"
    opened: list[Path] = []
    monkeypatch.setattr(page.player, "open", lambda path, name: opened.append(path))
    page.play_button.click(); assert opened == [videos / "line.mp4"] and page.stack.currentWidget() is page.player
    page.player.back_button.click(); assert page.stack.currentIndex() == 0 and page._selected().name == "line"
    page.all_button.click(); page.list.clearSelection(); page.list.topLevelItem([e.name for e in page.items].index("pb-run")).setSelected(True)
    page.play(); assert len(opened) == 1 and page.stack.currentIndex() == 0  # (a double click on a demo plays nothing)
    page.videos_button.click(); page.list.topLevelItem([e.name for e in page.items].index("line")).setSelected(True)
    monkeypatch.setattr(QFileDialog, "getSaveFileName", lambda *a: (str(tmp_path / "mine.mp4"), ""))
    page.choose_export(); assert (tmp_path / "mine.mp4").read_bytes() == VIDEO and "Exported line" in page.status.text()
    page.rename_to(page._selected(), "Best Line"); assert page._selected().path == videos / "Best Line.mp4"
    page.trash = lambda path: Path(path).unlink() is None  # (never the real Recycle Bin)
    monkeypatch.setattr(QMessageBox, "question", lambda *a, **k: QMessageBox.Yes)
    page.choose_delete(); assert shown() == ["no codec"] and "Recycle Bin" in page.status.text()


def test_a_finished_export_is_listed_and_a_refresh_keeps_the_place(qtbot, folder, tmp_path: Path) -> None:
    from PyQt5.QtCore import Qt
    from gui.reel_page import ReelPage
    exe, demos, _ = folder
    for i in range(60): write(demos / f"d{i:02}.s3demo", demo_text(), 100 + i)
    for view in ("grid", "list"):
        page = ReelPage(lambda: str(exe), tmp_path / "work", at_once, view); qtbot.addWidget(page)
        page.setAttribute(Qt.WA_DontShowOnScreen, True); page.resize(1000, 600); page.show(); page.search.setText("d"); qtbot.wait(50)
        names = [e.name for e in page.items]
        (page.grid.item if view == "grid" else page.list.topLevelItem)(names.index("d30")).setSelected(True)
        bar = page.view.verticalScrollBar(); bar.setValue(bar.maximum() // 2); place = bar.value()
        assert place > 10 and page.render_button.isEnabled()
        page.rendering = page._selected(); page.run = reel.RenderRun([], exe.parent, write(reel.folders(exe)[2] / f"d30 {view}.mp4", VIDEO, 0), None)
        page._finished(0)
        assert f"d30 {view}" in [e.name for e in page.items] and "Video saved" in page.status.text()
        assert page._selected().name == "d30" and bar.value() == place and page.search.text() == "d"
        page.close()


def test_a_video_waits_for_the_graphics_drivers_off_the_windows_thread(qtbot, tmp_path: Path) -> None:
    from PyQt5.QtCore import Qt
    from gui import video_player
    path = write(tmp_path / "line.mp4", VIDEO, 0); jobs: list[tuple] = []
    player = video_player.VideoPlayer(lambda *job: jobs.append(job)); qtbot.addWidget(player); player.volume.setValue(0)
    player.setAttribute(Qt.WA_DontShowOnScreen, True); player.show(); player.open(path, "line")
    assert jobs[0][0] is video_player.load_drivers and player.player is None and player.picture.text.text() == "Loading…"
    player.slow.timeout.emit(); assert "busy" in player.picture.text.text()
    player.back_button.click(); jobs[0][1](None); assert player.player is None  # Back while it loads: nothing starts after
    player.open(path, "line"); player.hide(); jobs[1][2](OSError()); assert player.player is not None  # it failed: Qt still tries
    assert player.player.state() != player.player.PlayingState and player.pause_button.text() == "Play"  # hidden meanwhile: no sound
    player.close_video()


@pytest.mark.skipif(os.name != "nt", reason="Windows' Media Foundation")
def test_the_launcher_plays_a_video_and_frees_its_file(qtbot, tmp_path: Path, monkeypatch) -> None:
    from PyQt5.QtCore import Qt
    from gui import video_player
    path = write(tmp_path / "line.mp4", VIDEO, 0)  # (it has no sound)
    player = video_player.VideoPlayer(at_once); qtbot.addWidget(player); player.volume.setValue(0)
    player.setAttribute(Qt.WA_DontShowOnScreen, True); player.resize(800, 520); player.show()
    player.open(path, "line")
    assert player.time.text() == "0:00 / 0:00" and player.bar.value() == 0  # (Qt's position is any number until the video is loaded)
    qtbot.waitUntil(lambda: player.player.error() or player.player.position() > 200, timeout=20000)
    if player.player.error(): pytest.skip("no Media Foundation or no sound device here")
    assert player.pause_button.text() == "Pause" and player.bar.maximum() == 3000 and player.time.text().endswith("/ 0:03")
    green = player.picture.grab().toImage().pixelColor(400, 200)
    assert green.green() > 180 and green.red() < 30 and green.blue() < 30  # its frames are painted, in full range
    player.play_or_pause(); qtbot.waitUntil(lambda: player.pause_button.text() == "Play", timeout=5000)
    player.bar.setValue(2000); qtbot.waitUntil(lambda: player.player.position() == 2000, timeout=5000)
    player.play_or_pause(); player.hide()
    qtbot.waitUntil(lambda: player.pause_button.text() == "Play", timeout=5000)  # another page: no sound from a hidden video
    opened: list[str] = []
    monkeypatch.setattr(video_player.QDesktopServices, "openUrl", lambda url: opened.append(url.toLocalFile()) or True)
    player.open_outside(); assert [Path(p) for p in opened] == [path]
    with qtbot.waitSignal(player.closed): player.back_button.click()
    path.rename(tmp_path / "renamed.mp4")
