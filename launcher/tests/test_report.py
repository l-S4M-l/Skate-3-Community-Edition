"""Crash and problem reports (backend/crash_report.py, gui/crash_report_dialog.py): nothing private gets out, and nothing goes out by itself.
The crash itself, in the real game: tests/test_real_crash.py."""
from __future__ import annotations

import os
import time
from pathlib import Path
from urllib.parse import parse_qs, urlsplit

import pytest
from PyQt5.QtWidgets import QApplication

from backend import crash_report as report
from gui.crash_report_dialog import CrashReportDialog
from gui.main_window import MainWindow

CRASH = r'''SKATE 3 COMMUNITY EDITION CRASH REPORT
Build: 825969
Time: 2026-12-30 23:55:01.120 (UTC 2026-12-30 23:55:01)
Running for: 0:12:07
Exception: 0xC0000005 (access violation reading address 0x10)
Crashed in: igvk64.dll+0x5CFAB2

STACK OF THE CRASHED THREAD (newest first)
   0  igvk64.dll+0x5CFAB2
   1  skate 3.exe+0x7F28

OTHER THREADS
  thread 9
     0  ntdll.dll+0x165A24
'''
LOG = r'''Skate 3 Native playtest build 825969
PLAYTEST disc image from gamedata\iso.txt: C:\Users\Jamie Doe\Down loads\Skate_3.iso
PLAYTEST arguments: "C:\Users\Jamie Doe\Skate 3\skate 3.exe" "--game-data" "\\?\D:\My Secret Folder\big" "\\NAS-OF-JAMIE\share\maps\a.s3map" "--online-name" "SecretNick" "--mute"
GPU 0 "Intel(R) UHD Graphics 620" integrated vendor=0x8086 device=0x5917 driver="Intel Corporation 101.2111" (1660913) vulkan=1.3.215 memory_mb=8000(card)
ONLINE signed in as SecretNick
ONLINE connecting to play.example.net as SecretNick (build 825969)
ONLINE this game's lobby code: 424242
ONLINE chat [OtherKid]: meet me at the park
DISCORD joining the session of OtherKid
CONTACTS_ENGINE collONLINE hearing OtherKid
A_KIND_NOBODY_LOOKED_AT jamie doe wrote to jamie@example.com from 192.168.1.77
PARK "Jamie's park" saved
WORLD C:/Users/Jamie Doe/maps/University.skate stream=1
SPEED 12:00:01 fps=58.9 slowest_ms=31.0 frame=600 tick=1231 free_ram_mb=36715 commit_free_mb=40270
CRASH code=0xC0000005 in igvk64.dll+0x5CFAB2 thread=13652
'''
PRIVATE = ("jamie", "doe", "secret", "otherkid", "424242", "meet me", "192.168", "down loads", "nas-of", "@example", "play.example", "users")


@pytest.fixture
def game(tmp_path, monkeypatch) -> Path:
    """gamedata of a game that ran and closed."""
    monkeypatch.setattr(report.getpass, "getuser", lambda: "Jamie Doe"); monkeypatch.setattr(report, "_windows_events", lambda crash: [])
    folder = tmp_path / "game" / "gamedata"; folder.mkdir(parents=True)
    (folder / "last_run.log").write_text(LOG, encoding="utf-8")
    return folder


def crashed(game: Path, text: str = CRASH, log: str = LOG, second: int = 1) -> Path:
    """What the game leaves behind (tools/deck_viewer/crash_report.cpp)."""
    (game / report.FOLDER).mkdir(exist_ok=True); path = game / report.FOLDER / f"crash-2026-12-30_23-55-{second:02}.txt"
    path.with_suffix(".log").write_text(log, encoding="utf-8"); path.write_text(text, encoding="utf-8"); return path


def nothing_private(text: str) -> None:
    assert not [word for word in PRIVATE if word in text.lower()]


def test_the_place_comes_from_the_games_own_line_first(game, monkeypatch):
    """The game began to die, wrote its CRASH line, and Windows ended it before the report: the watcher's report has no place."""
    monkeypatch.setattr(report, "_windows_place", lambda *a: "ntdll.dll+0x161DD4 (from Windows' own record)")
    outside = CRASH[:CRASH.index("Crashed in")].replace("(access violation reading address 0x10)", "(seen from outside: Windows ended the game before it could write more)")
    assert report.finish(crashed(game, outside)).facts["Crashed in"] == "igvk64.dll+0x5CFAB2"
    for second, line in enumerate(("CRASH code=0xC0000005 in plugin.dll+0x10 thread=1", "CRASH code=0xC0000005 in ?+0x7FF012345678 thread=1", ""), 2):
        found = report.finish(crashed(game, outside, LOG[:LOG.index("CRASH code")] + line + "\n", second)); assert found.facts["Crashed in"].startswith("ntdll.dll+0x161DD4")


def test_a_crash_is_explained_and_nothing_private_is_in_it(game):
    path = crashed(game); found = report.finish(path)
    assert found.crashed and found.what == "It used memory that was not there." and found.where == "igvk64.dll+0x5CFAB2 (Intel's graphics driver)"
    assert found.graphics == "Intel(R) UHD Graphics 620, Intel Corporation 101.2111" and found.facts["Mods"] == "none"
    text = found.said("It broke.\nMy file is C:\\Users\\Jamie Doe\\x.txt")
    nothing_private(text); nothing_private(path.read_text(encoding="utf-8")); assert not path.with_suffix(".log").exists()
    assert text.index("Crashed in") < text.index("It broke.") < text.index("STACK OF") and "SPEED 12:00:01 fps=58.9" in text and "Skate_3.iso" in text


def test_the_link_is_github_short_and_clean(game):
    found = report.finish(crashed(game))
    for note in ("", "It broke in C:\\Users\\Jamie Doe\\x.txt", "ü€😀 " * 2000, "a" * 5000):
        link = found.link(note)
        assert len(link) <= report.LINK_LIMIT and link.startswith(report.NEW_ISSUE + "?"); sent = parse_qs(urlsplit(link).query)
        assert sent["title"] == ["Crash in igvk64.dll+0x5CFAB2, build 825969"] and "skate 3.exe+0x7F28" in sent["body"][0]
        nothing_private(sent["body"][0])
    frozen = report.finish(crashed(game, CRASH[:CRASH.index("Exception")] + "Error: the game stopped answering\n", LOG[:LOG.index("CRASH code")], second=3))
    assert parse_qs(urlsplit(frozen.link("")).query)["title"] == ["The game stopped answering, build 825969"]
    huge = report.finish(crashed(game, CRASH.replace("825969", "9" * 5000).replace("0x5CFAB2", "0x" + "F" * 5000), second=2))
    assert len(huge.link("ü" * 5000)) <= report.LINK_LIMIT


def test_a_long_report_is_cut_to_what_an_issue_holds(game):
    many = "".join(f"SPEED 12:00:01 fps={n}\n" for n in range(9000))
    for text in (CRASH, CRASH + "     1  ntdll.dll+0x165A24\n" * 9000):
        found = report.finish(crashed(game, text, LOG + many)); sent = found.for_issue("It broke.")
        assert len(found.said("It broke.")) > 65536 > 65000 > len(sent) > 50000
        assert "skate 3.exe+0x7F28" in sent and "It broke." in sent and sent.endswith("fps=8999\n") and "cut here" in sent


def test_a_problem_report_and_the_crash_it_should_have_been(game):
    exe = game.parent / "skate 3.exe"; found = report.of_problem(exe)
    assert not found.crashed and found.what == "The player reported a problem." and found.path.name.startswith("problem-") and found.path.is_file()
    nothing_private(found.text); assert "SPEED 12:00:01 fps=58.9" in found.text and (game / "last_run.log").is_file()
    assert parse_qs(urlsplit(found.link("Low fps\nin the city")).query)["title"][0].startswith("Low fps, build ")
    crash = crashed(game); assert report.of_problem(exe).path == crash  # (the last run crashed)
    os.utime(crash, (time.time() - 900,) * 2); assert not report.of_problem(exe).crashed  # (an older one did)
    (game / "last_run.log").unlink(); assert "(there was none)" in report.of_problem(exe).text


def test_what_counts_as_a_crash():
    assert report.is_crash(3221225477) and report.is_crash(-1073741819) and not report.is_crash(0) and not report.is_crash(1) and not report.is_crash(0xC000013A)


# ---- the window
@pytest.fixture
def opened(monkeypatch) -> list[str]:
    """What the window asked Windows to open, instead of opening it."""
    links: list[str] = []
    monkeypatch.setattr("gui.crash_report_dialog.QDesktopServices.openUrl", lambda url: links.append(bytes(url.toEncoded()).decode("ascii")) or True)
    return links


def test_the_window_shows_all_and_opens_github_only_on_send(qtbot, game, opened):
    found = report.finish(crashed(game)); dialog = CrashReportDialog(found); qtbot.addWidget(dialog); note = "I did a 360 & fell? 100% #1"
    dialog.note.setPlainText(note)
    assert note in dialog.text.toPlainText() and dialog.text.isReadOnly() and not opened; nothing_private(dialog.text.toPlainText())
    dialog.copy(); assert QApplication.clipboard().text() == found.said(note) and not opened
    dialog.send_button.click()
    assert opened == [found.link(note)] and note in parse_qs(urlsplit(opened[0]).query)["body"][0]  # (nothing lost on the way through Qt's address)
    assert QApplication.clipboard().text() == f"```\n{found.said(note)}\n```"


@pytest.fixture
def window(qtbot, services, game, monkeypatch) -> MainWindow:
    services.settings.set("game.executable", str(game.parent / "skate 3.exe"))
    window = MainWindow(services); qtbot.addWidget(window); window.shown = []
    monkeypatch.setattr(window, "show_and_raise", lambda: None)
    monkeypatch.setattr(CrashReportDialog, "exec_", lambda dialog: window.shown.append(dialog))
    return window


def test_after_a_crash_the_window_opens_until_the_player_turns_it_off(window, services, game, opened):
    window._on_game_exit(0); assert not window.shown
    first = crashed(game); window._on_game_exit(3221225477)
    assert [d.windowTitle() for d in window.shown] == ["Skate 3 crashed"] and not opened
    assert window.show_crash(first) and len(window.shown) == 1  # (the game asks for the same one: once is enough)
    window.shown[0].after_crash.setChecked(False); assert services.settings.get("reports.ask_after_crash") is False
    second = crashed(game, second=2); window._on_game_exit(3221225477)
    assert len(window.shown) == 1 and second.is_file() and not second.with_suffix(".log").exists()  # (kept, and the game that waits is told)
    window.report_button.click()  # the button still works, and can turn it on again
    assert len(window.shown) == 2 and not window.shown[1].after_crash.isChecked()
    window.shown[1].after_crash.setChecked(True); assert services.settings.get("reports.ask_after_crash") is True


def test_a_crash_windows_ended_at_once_and_a_file_that_is_no_report(qtbot, window, game):
    window._on_game_exit(0xC0000409); assert not window.shown  # (its watcher may still write)
    qtbot.waitUntil(lambda: bool(window.shown), timeout=5000); assert "ended itself" in window.shown[0].report.what
    other = game / "crash-2026-12-30_23-55-09.txt"; other.write_text("mine"); assert not window.show_crash(other) and other.read_text() == "mine"


def test_report_a_problem_without_a_game_folder(window, services, monkeypatch, tmp_path):
    said = []; monkeypatch.setattr("gui.main_window.QMessageBox.information", lambda *a: said.append(a[2]))
    services.settings.set("game.executable", str(tmp_path / "none" / "skate 3.exe")); window.report_problem()
    assert not window.shown and "No report could be made" in said[0]
