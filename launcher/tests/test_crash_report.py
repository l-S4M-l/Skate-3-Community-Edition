"""==== crash report ==== backend/crash_report.py, gui/crash_report_dialog.py and the ways the launcher comes to them."""
from __future__ import annotations

import ast
import datetime
import json
import os
import time
from pathlib import Path

import pytest
from PyQt5 import sip
from PyQt5.QtCore import QProcess, Qt
from PyQt5.QtWidgets import QApplication, QLabel, QMessageBox, QWidget

from backend import crash_report
from gui import crash_report_dialog, widgets
from gui.crash_report_dialog import CrashReportDialog, show_crash_report
from gui.main_window import MainWindow
from main import crashed

NAME = "crash-2026-12-30_14-16-05"
RAW = """SKATE 3 COMMUNITY EDITION CRASH REPORT
Build: 825969
Program made: 6954A1B2
Time: 2026-12-30 14:16:05.123 (UTC 2026-12-30 20:16:05)
Running for: 0:12:33
Exception: 0xC0000005 (access violation reading address 0x10)
Crashed in: igvk64.dll+0x5CFAB2
Thread: 13652
Shader compile running: compiling a map shader variant
Memory: the game used 4586 MB

STACK OF THE CRASHED THREAD (newest first)
   0  igvk64.dll+0x5CFAB2
   1  skate 3.exe+0x123456
"""
HIDDEN = RAW.replace("\n\n", "\nHidden run: yes\n\n", 1)
LOG = r"""Skate 3 Native playtest build 825969
PLAYTEST arguments: "C:\Users\Jo Doe\Games\S3 CE\skate 3.exe" "--game-data" "D:\Jo's stuff\Skate 3.iso\data\big"
PLAYTEST moved from C:\Users\Jo Doe\old to D:\Jo's stuff\new
CONFIG \\homeserver\games\config.ini: max_fps 500, online (unset: off), online_name Rad Rick, online_server 10.1.2.3:4000, online_challenge (unset: free skate), pad_poll_hz 60
GPU 0 "Intel(R) UHD Graphics 620" integrated vendor=0x8086 device=0x5917 driver="Intel Corporation 101.2111" (1660991) vulkan=1.3.215 memory_mb=8000(card)
ONLINE connecting to play.example.org:4000 as Rad Rick (build 1.2.3)
ONLINE signed in as Rad Rick
ONLINE joined game 4711 (type 3, phase 1) in slot 0 with 1 other player(s)
ONLINE this game's lobby code: 482915
ONLINE xX Bob Xx has joined
ONLINE chat [xX Bob Xx]: my number is 5550199
ONLINE chat sent: call me
ONLINE look of xX Bob Xx: 512 bytes
ONLINE something a later version writes about xX Bob Xx
ONLINE disconnected (kind 2, code 1): kicked by xX Bob Xx
PARTY_PLAY result 1: Grandma 500
WORLD xX Bob Xx stands at 1,2,3
SHADER_SAFE_MODE the driver crashed during "compiling a map shader variant": safe compiles from now on
CRASH code=0xC0000005 in igvk64.dll+0x5CFAB2 thread=13652
"""
# what the independent check got through the first version, in the game's own words (tools/deck_viewer/main.cpp, playtest_config.hpp)
LEAKS = r"""PLAYTEST arguments: "D:\a\skate 3.exe" "--discord-join" "s3ce:4711:482915" "--online-name" "Zed Zee" "--online" "--menu-open" "0"
PB_LEADERBOARD run u_spot (The Ledge, own the spot): Grandma 500
PB_LEADERBOARD auto demo: D:\a\Grandma falls.s3demo
CONFIG D:\a\config.ini: online_name = Zed Zee saved
MAGAZINE texts: team "Rad Lads", name index 2, logo yes
SKATER_SETUPS saved the current skater as grandma-1 'Grandma's twin' in D:\a
PARK loaded saved park 'Bob's yard' (12 pieces, 3 objects)
DEMO rename refused: too long: "Grandma at home"
DEMO name kept: Grandma
REPLAY rename refused (taken): "Bob"
VIDEO written to D:\a\Grandma falls.mp4
FRAME 12 ONLINE chat [Bob]: 5550199
FRAME 13 ONLINE this game's lobby code: 482915
Bob]: 5550199
WORLD home is C:\Users\Jo Doe
WORLD Zed Zee stands here
PB_GHOST reading Grandma.s3demo (Grandma, 3)
DEMO renamed Grandma to Bob
REPLAY Load Replay Grandma
DEMO_EDITOR   0: Grandma
Load Demo folder: Grandma
MOD no mod took the dropped file Grandma.sce
5ONLINE this game's lobby code: 482915
GPU 3 ONLINE chat [Bob]: call me
BOBBY]: call me
 my number is 5550199
A_KIND_OF_LATER Bob did it"""
PRIVATE = ("Jo Doe", "Jo's", "Users", "S3 CE", "homeserver", "Rad Rick", "10.1.2.3", "example.org", "482915", "4711", "Bob", "5550199", "call me", "Grandma", "grandma", "Zed", "Rad Lads", "yard")


@pytest.fixture
def game(services, monkeypatch) -> Path:
    """This launcher's game folder: skate 3.exe and gamedata. (Windows' own record: none, and no wait for one.)"""
    monkeypatch.setattr(crash_report, "_windows_events", lambda crash: []); monkeypatch.setattr(crash_report.time, "sleep", lambda s: None)
    exe = services.paths.root / "skate 3.exe"; exe.write_bytes(b"MZ")
    (exe.parent / "gamedata" / "crash-reports").mkdir(parents=True)
    settings = services.settings.load(); settings["game"]["executable"] = str(exe); services.settings.save(settings)
    return exe


def left(game: Path, name: str = NAME, raw: str = RAW, log: str | None = LOG) -> Path:
    path = game.parent / "gamedata" / "crash-reports" / f"{name}.txt"
    path.write_text(raw, encoding="utf-8")
    if log is not None: path.with_suffix(".log").write_text(log, encoding="utf-8")
    return path


def test_one_report_without_personal_details(game):
    path = left(game)
    report = crash_report.finish(path)
    for private in PRIVATE: assert private not in report.text, private
    for kept in ("igvk64.dll+0x5CFAB2", "skate 3.exe+0x123456", "UHD Graphics 620", "max_fps 500", "pad_poll_hz 60", r'"(folder)\skate 3.exe"', r"moved from (folder)\old to (folder)\new",
                 "ONLINE signed in\n", "ONLINE a player has joined\n", "ONLINE disconnected (kind 2, code 1)\n", "WORLD (player) stands", 'during "compiling a map shader variant"', "CRASH code=0xC0000005"):
        assert kept in report.text, kept
    assert path.read_text(encoding="utf-8") == report.text and [p.name for p in path.parent.iterdir()] == [path.name]  # one file; the raw log is gone
    assert crash_report.finish(path).text == report.text  # opened again: as it was


def test_what_the_check_found(game):
    text = crash_report.finish(left(game, log=LOG + LEAKS)).text
    for private in PRIVATE: assert private not in text, private
    for kept in ('"--discord-join" "(left out)" "--online-name" "(left out)" "--online" "--menu-open" "0"', "\nPARK (left out)\n", "\nDEMO (left out) x2\n", "PB_GHOST (left out)",
                 "GPU 3 ONLINE a chat line came", r"WORLD home is (folder)", "WORLD (player) stands here"): assert kept in text, kept


def test_a_name_seen_only_in_the_part_left_out(game):
    filler = [f"WORLD x{i}" for i in range(3000)]
    text = crash_report.finish(left(game, log="\n".join(["WORLD Bobby waves", *filler, "ONLINE Bobby has joined", *filler]))).text
    assert "lines left out" in text and "Bobby" not in text


def test_the_facts_stay_as_they_are(game, monkeypatch):
    """A player called Skate, a Windows user called Exception: the report's own lines are no place for names."""
    monkeypatch.setattr(crash_report.getpass, "getuser", lambda: "exception")
    report = crash_report.finish(left(game, log="ONLINE skate has joined\n"))
    assert "skate 3.exe+0x123456" in report.text and report.facts["Exception"].startswith("0xC0000005")


def test_no_log_or_a_held_one(qtbot, services, game, monkeypatch):
    raw = "HEAD\nError: cannot open C:\\Users\\Jo Doe\\x.big\n"
    path = left(game, raw=raw, log=None); text = crash_report.finish(path).text
    assert "Jo Doe" not in text and "(there was none)" in text and crash_report.finish(path).text == text
    monkeypatch.setattr("backend.storage.time.sleep", lambda s: None)
    path = left(game); log = path.with_suffix(".log"); real = Path.unlink
    monkeypatch.setattr(Path, "unlink", lambda self, missing_ok=False: (_ for _ in ()).throw(PermissionError(13, "held")) if self == log else real(self, missing_ok))
    first = crash_report.finish(path).text
    assert log.is_file() and crash_report.finish(path).text == first and first.count("PLAYTEST arguments") == 1  # joined once
    monkeypatch.undo(); crash_report.finish(path); assert not log.exists()


def test_a_crash_whose_window_never_came_is_cleaned_with_the_next(game):
    old = left(game, "crash-2026-12-29_00-00-00"); crash_report.finish(left(game))
    assert "Bob" not in old.read_text(encoding="utf-8") and not list(old.parent.glob("*.log"))


def test_a_game_folder_without_reports(qtbot, services, game, tmp_path, monkeypatch):
    shown = []; monkeypatch.setattr(CrashReportDialog, "exec_", lambda self: shown.append(1))
    other = tmp_path / "other"; (other / "gamedata").mkdir(parents=True); (other / "skate 3.exe").write_bytes(b"MZ")
    settings = services.settings.load(); settings["game"]["executable"] = str(other / "skate 3.exe"); services.settings.save(settings)
    assert show_crash_report(services, left(game)) and shown  # (the launcher's own folder, while another copy of the game is chosen)


def test_the_windows_users_name_goes(game, monkeypatch):
    monkeypatch.setattr(crash_report.getpass, "getuser", lambda: "jodoe")
    assert "jodoe" not in crash_report.clean_log(["CONFIG home of JoDoe", "WORLD C:/Users/jodoe"]).lower()


def test_what_and_where_in_words(game):
    report = crash_report.finish(left(game))
    assert report.what == "It used memory that was not there."
    assert report.where == "igvk64.dll+0x5CFAB2 (Intel's graphics driver), while it compiled shaders"
    assert report.graphics == "Intel(R) UHD Graphics 620, Intel Corporation 101.2111"
    second = LOG + 'GPU 1 "Other card" discrete driver="1.0"\n'
    assert crash_report.finish(left(game, log=second)).graphics.endswith("; Other card, 1.0")
    assert crash_report.finish(left(game, log=second + 'SHADER_COMPILE t=0.0s thread=1 system: cpu "A" gpu "Other card" vendor=0x1\n')).graphics == "Other card, 1.0"
    named = crash_report.finish(left(game, raw="HEAD\nBuild: 1\nError: Vulkan: out of memory\n\nLOADED FILES\n", log="nothing\n"))
    assert named.what == "Vulkan: out of memory" and named.where == "Not known" and named.graphics.startswith("Not known")


def test_a_very_long_log_keeps_its_start_and_end(game):
    text = crash_report.finish(left(game, log="".join(f"WORLD {i}\n" for i in range(10_000)))).text
    assert "WORLD 0\n" in text and "WORLD 9999\n" in text and "WORLD 5000\n" not in text and "6000 lines left out" in text


def test_old_reports_go(game):
    for i in range(crash_report.KEEP + 5): left(game, f"crash-2025-01-01_00-00-{i:02}", log=None)
    newest = left(game); mine = newest.with_name("my notes.txt"); mine.write_text("mine")
    crash_report.finish(newest)
    assert len(list(newest.parent.glob("crash-*.txt"))) == crash_report.KEEP and newest.is_file() and mine.is_file()


@pytest.mark.parametrize("code, crash", [(0, False), (1, False), (3, False), (0xC0000005, True), (-1073741819, True), (0xC0000409, True), (0xC000013A, False)])
def test_which_exit_codes_are_crashes(code, crash):
    assert crash_report.is_crash(code) is crash


def test_a_crash_the_game_could_not_write_down(game):
    (game.parent / "gamedata" / "last_run.log").write_text(LOG, encoding="utf-8")
    report = crash_report.finish(crash_report.from_exit_code(game, 0xC0000374))
    assert "heap corruption" in report.what and "UHD Graphics 620" in report.graphics and "Bob" not in report.text
    assert (game.parent / "gamedata" / "last_run.log").read_text(encoding="utf-8") == LOG  # the game's own log is left alone


def test_the_window(qtbot, game, monkeypatch):
    dialog = CrashReportDialog(crash_report.finish(left(game))); qtbot.addWidget(dialog)
    words = " ".join(label.text() for label in dialog.findChildren(QLabel))
    for part in ("Nothing was sent", "2026-12-30 14:16:05.123, after 0:12:33 of play", "It used memory", "825969"): assert part in words, part
    assert dialog.text.toPlainText().strip() == dialog.report.text.strip() and dialog.text.isReadOnly()
    dialog.copy_button.click()
    assert QApplication.clipboard().text() == dialog.report.text
    opened = []; monkeypatch.setattr(crash_report_dialog.QDesktopServices, "openUrl", opened.append)
    dialog.folder_button.click()
    assert [Path(url.toLocalFile()) for url in opened] == [dialog.report.path.parent]


def test_copy_says_so_and_a_window_closed_right_after_it_is_no_error(qtbot, game):
    for closed in (False, True):
        dialog = CrashReportDialog(crash_report.finish(left(game))); dialog.copied.setInterval(20)
        dialog.copy_button.click(); assert dialog.copy_button.text() == "Copied"
        if closed: sip.delete(dialog); qtbot.wait(60)
        else: qtbot.waitUntil(lambda: dialog.copy_button.text() == "Copy Report"); qtbot.addWidget(dialog)


def test_send_report_is_hooked_to_nothing(qtbot, game):
    dialog = CrashReportDialog(crash_report.finish(left(game))); qtbot.addWidget(dialog); dialog.show()
    QApplication.clipboard().setText("mine"); files = {p: p.read_bytes() for p in dialog.report.path.parent.iterdir()}
    assert dialog.send_button.text() == "Send Report"; dialog.send_button.click()
    assert dialog.status.text() == "Sending is not set up yet." and QApplication.clipboard().text() == "mine"
    assert {p: p.read_bytes() for p in dialog.report.path.parent.iterdir()} == files
    dialog.close_button.click(); assert not dialog.isVisible()


def test_only_this_games_reports_are_opened(qtbot, services, game, tmp_path, monkeypatch):
    shown = []; monkeypatch.setattr(CrashReportDialog, "exec_", lambda self: shown.append(self.report.path))
    outside = tmp_path / "elsewhere" / f"{NAME}.txt"; outside.parent.mkdir(); outside.write_text(RAW); outside.with_suffix(".log").write_text(LOG)
    other = game.parent / "gamedata" / "crash-reports" / "config.txt"; other.write_text("mine")
    for path in (outside, other, game, "", "nonsense"): show_crash_report(services, path)
    assert not shown and outside.read_text() == RAW and outside.with_suffix(".log").is_file()
    show_crash_report(services, left(game)); assert len(shown) == 1


def test_the_launcher_shows_a_crash_once(qtbot, services, game, monkeypatch):
    shown = []; monkeypatch.setattr(CrashReportDialog, "exec_", lambda self: shown.append(self.report))
    window = MainWindow(services); qtbot.addWidget(window)
    old = left(game, "crash-2026-01-01_00-00-00", log=None); os.utime(old, (1, 1))
    window._launched_at = time.time() - 5
    window._on_game_exit(0); window._on_game_exit(1); assert not shown
    path = left(game)
    window._on_game_exit(0xC0000005); window.show_crash(str(path)); window.show_crash(path)  # (the game's own call comes a moment later)
    assert [r.path for r in shown] == [path]
    window._launched_at = time.time() + 5  # the next game: nothing written since it started
    window._on_game_exit(0xC0000409)
    qtbot.waitUntil(lambda: len(shown) == 2, timeout=4000); assert "ended itself" in shown[1].what


def shown_by(qtbot, services, monkeypatch) -> tuple[MainWindow, list]:
    shown = []; monkeypatch.setattr(CrashReportDialog, "exec_", lambda self: shown.append(self.report))
    window = MainWindow(services); qtbot.addWidget(window); window._launched_at = time.time() - 5
    return window, shown


OUTSIDE = ("SKATE 3 COMMUNITY EDITION CRASH REPORT\nBuild: 825969\nTime: 2026-12-30 14:16:05.123 (UTC 2026-12-30 20:16:05)\n"
           "Exception: 0xC0000409 (seen from outside: Windows ended the game before it could write more)\nWindows: 10.0.22631\n")


def test_the_watchers_report_comes_a_moment_later(qtbot, services, game, monkeypatch):
    window, shown = shown_by(qtbot, services, monkeypatch)
    window._on_game_exit(0xC0000409); assert not shown  # (it is not there yet, and the window goes on)
    path = left(game, raw=OUTSIDE); window.show_crash(str(path)); assert len(shown) == 1
    qtbot.wait(2300); assert len(shown) == 1 and [p.name for p in path.parent.iterdir()] == [path.name]


def test_a_watcher_that_could_not_start_the_launcher(qtbot, services, game, monkeypatch):
    window, shown = shown_by(qtbot, services, monkeypatch)
    window._on_game_exit(0xC0000409); path = left(game, raw=OUTSIDE)
    qtbot.waitUntil(lambda: bool(shown), timeout=4000); assert [r.path for r in shown] == [path] and len(list(path.parent.iterdir())) == 1


def test_a_watcher_that_comes_too_late_is_no_second_crash(qtbot, services, game, monkeypatch):
    window, shown = shown_by(qtbot, services, monkeypatch)
    window._on_game_exit(0xC0000409); qtbot.waitUntil(lambda: bool(shown), timeout=4000)
    late = left(game, "crash-2030-01-01_00-00-00", raw=OUTSIDE); window.show_crash(str(late))
    assert len(shown) == 1 and [p.name for p in late.parent.iterdir()] == [shown[0].path.name]
    window.show_crash(str(left(game, "crash-2030-01-01_00-00-01"))); assert len(shown) == 2  # one the game wrote is another crash
    window._crash_made = None; window.show_crash(str(left(game, "crash-2030-01-01_00-00-02", raw=OUTSIDE))); assert len(shown) == 3  # and so is the next game's


def test_a_hidden_runs_report_is_not_the_games(game):
    folder = game.parent / "gamedata" / "crash-reports"
    mine = left(game); os.utime(mine, (time.time() - 5, time.time() - 5)); hidden = left(game, "crash-2026-12-30_14-16-09", raw=HIDDEN, log=None)
    assert crash_report.latest(folder, 0) == mine and crash_report.latest(folder, 0, hidden=True) == hidden


def test_no_report_can_be_made_or_read(qtbot, services, game, monkeypatch):
    said = []; monkeypatch.setattr(QMessageBox, "critical", lambda parent, title, text: said.append((title, text)))
    window, shown = shown_by(qtbot, services, monkeypatch)
    def full(*args, **kwargs): raise OSError(28, "No space left on device")
    monkeypatch.setattr(crash_report, "from_exit_code", full); window._on_game_exit(0xC0000374)
    qtbot.waitUntil(lambda: bool(said), timeout=4000); assert said == [("Skate 3 crashed", "Its memory was damaged (heap corruption).")] and not shown
    path = left(game); monkeypatch.setattr(crash_report, "_join", full); window._on_game_exit(0xC0000005)
    assert said[1:] == [("Skate 3 crashed", "It used memory that was not there.")] and path.is_file() and not shown


def test_a_report_that_cannot_be_written_is_still_shown(game, monkeypatch):
    path = left(game); real = Path.write_text
    monkeypatch.setattr(Path, "write_text", lambda self, *a, **k: (_ for _ in ()).throw(OSError(28, "full")) if self.suffix == ".part" else real(self, *a, **k))
    report = crash_report.finish(path)
    assert "THE GAME'S LOG" in report.text and "Bob" not in report.text and path.with_suffix(".log").is_file()  # (joined at the next chance)


def test_only_this_runs_log(game):
    run_log = game.parent / "gamedata" / "last_run.log"; run_log.write_text(LOG, encoding="utf-8"); os.utime(run_log, (1000, 1000))
    report = crash_report.finish(crash_report.from_exit_code(game, 0xC0000135, since=2000))
    assert "UHD Graphics" not in report.text and "(there was none)" in report.text and report.facts["Mods"] == "not known"
    assert "UHD Graphics" in crash_report.finish(crash_report.from_exit_code(game, 0xC0000135, since=500)).text


class HiddenRun:
    def __init__(self, game: Path): self.command, self.cwd = [str(game), "--hidden"], game.parent


class NotStarted(QProcess):
    def start(self, *_): pass


@pytest.mark.parametrize("wrote", [True, False])
def test_a_hidden_run_that_crashes_says_so(qtbot, services, game, monkeypatch, wrote):
    window, shown = shown_by(qtbot, services, monkeypatch); status = QLabel(window); process = NotStarted(window); codes = []
    (game.parent / "gamedata" / "last_run.log").write_text(LOG, encoding="utf-8")  # the last visible game's
    widgets.start_hidden_game(process, HiddenRun(game), lambda code: (codes.append(code), status.setText("Not exported.")), status)
    if wrote: left(game, raw=HIDDEN, log=None)
    process.finished.emit(-1073741819, QProcess.CrashExit)
    assert codes == [-1073741819] and status.text() == "Not exported.\nSkate 3 crashed. It used memory that was not there."
    qtbot.waitUntil(lambda: bool(shown)); assert len(shown) == 1 and shown[0].facts["Hidden run"] == "yes" and "UHD Graphics" not in shown[0].text
    assert len(list(shown[0].path.parent.iterdir())) == 1


def test_a_hidden_run_that_ends_or_is_stopped_is_left_alone(qtbot, game, monkeypatch):
    monkeypatch.setattr(widgets, "hidden_game_crashed", lambda *a: pytest.fail("no crash")); status = QLabel(); qtbot.addWidget(status); codes = []
    for code in (0, 1, 62097):  # (62097: what QProcess.kill leaves)
        process = NotStarted(status); widgets.start_hidden_game(process, HiddenRun(game), codes.append, status); process.finished.emit(code, QProcess.NormalExit)
    assert codes == [0, 1, 62097] and status.text() == ""


def test_a_game_that_stopped_answering(game):
    raw = ("HEAD\nBuild: 825969\nTime: 2026-12-30 14:16:05.123 (UTC 2026-12-30 20:16:05)\nError: the game stopped answering\n\nOTHER THREADS\n  thread 7\n     0  ntdll.dll+0x1\n"
           "  thread 12 (the game's main thread)\n     0  ntdll.dll+0x2\n     1  slow-pack\\plugin.dll+0x30\n     2  skate 3.exe+0x4\n  thread 13\n     0  quick-pack\\plugin.dll+0x5\n")
    report = crash_report.finish(left(game, raw=raw))
    assert report.what == "The game stopped answering" and report.where == "Not known" and report.facts["Mods"] == "none" and report.facts["Crash went through"] == "plugin slow-pack"
    assert crash_report.is_crash(0xCFFFFFFF) and crash_report.in_words(-805306369) == crash_report.in_words(0xCFFFFFFF) == "It stopped answering and was closed."


# ---- what the player added to the game
def pack(game: Path, folder: str, name: str, info: object = None, version: str = "1.0") -> Path:
    where = game.parent / "gamedata" / folder / name; (where / "mod").mkdir(parents=True)
    (where / "info.json").write_text(info if isinstance(info, str) else json.dumps(info or {"id": name, "version": version, "type": "x"}), encoding="utf-8")
    return where


CHOSEN = "CONFIG mod weather off\nCONFIG mod hud_style on\nCONFIG mod christmas on\n"
MODS_ON = CHOSEN + "MOD graphics-overhaul 1.13.0 loaded\nMOD hud-style 1.0.0 loaded\nMOD weather is switched off (the launcher's setting)\n"


def test_no_mods(game):
    facts = crash_report.finish(left(game)).facts
    assert facts["Mods"] == "none" and "Crash went through" not in facts and "Built-in mods on" not in facts and "Also loaded" not in facts


def test_only_built_in_mods(game):
    report = crash_report.finish(left(game, log=LOG + MODS_ON))
    assert report.facts["Mods"] == "none" and report.facts["Built-in mods on"] == "graphics-overhaul, hud-style"
    assert "MOD graphics-overhaul 1.13.0 loaded" in report.text  # (the line stays)
    assert crash_report.finish(left(game, log=LOG + CHOSEN)).facts["Built-in mods on"] == "christmas, hud-style"  # it crashed before it started them


def test_a_mod_switched_off_during_the_run(game):
    pack(game, "plugins", "some-pack", version="1.2.0")
    log = LOG + MODS_ON + ('PLUGIN "Some Pack" 1.2.0 (some-pack) from C:\\x\\some-pack, 3 settings\nMOD some-pack 1.2.0 loaded\nMOD hud-style switched off\nMOD weather 1.0.0 loaded\n'
                           "MOD weather switched on\nMOD some-pack switched off\n")
    facts = crash_report.finish(left(game, log=log)).facts
    assert facts["Built-in mods on"] == "graphics-overhaul, weather" and facts["Mods"] == "plugin some-pack 1.2.0 (switched off)"


def test_packs_by_kind(game):
    pack(game, "plugins", "some-pack", version="1.2.0"); pack(game, "cosmetics", "b-outfit"); pack(game, "cosmetics", "a-outfit", version="2.0"); pack(game, "tricks", "x-tricks")
    pack(game, "hd_textures", "y-hd"); (game.parent / "gamedata" / "hd_textures" / "loose" / "mod").mkdir(parents=True); (game.parent / "gamedata" / "weather" / "empty").mkdir(parents=True)
    fonts = game.parent / "gamedata" / "fonts"; fonts.mkdir(); (fonts / "Round.ttf").write_bytes(b""); (fonts / "note.txt").write_bytes(b"")
    log = LOG + ('CUSTOM_COSMETICS "Hat": its own mesh hat_male.glb, 28 vertices, 4 triangles, 1 joints, 0 body-shape targets\nCUSTOM_COSMETICS "Hat": its own mesh mesh.glb, 28 vertices\n'
                 "ONLINE custom item: 0a1b2c3d received and checked\nONLINE custom item 0a1b2c3d: x \"y\" is 0x0123 here\nONLINE custom item 99aabbcc: x \"y\" is 0x0124 here\n"
                 "HOST_SKY loaded sky C:\\Users\\Jo Doe\\skies\\Sunset.exr\n")
    report = crash_report.finish(left(game, log=log))
    assert report.facts["Mods"] == ("plugin some-pack 1.2.0; models a-outfit 2.0, b-outfit 1.0; trick pack x-tricks 1.0; HD textures loose (info.json cannot be read), y-hd 1.0; font Round.ttf; "
                                    "custom sky Sunset.exr; model files in use hat_male.glb; other players' custom items (2)")
    assert "ONLINE custom item: 0a1b2c3d received and checked\n" in report.text


def test_a_long_list_is_whole_further_down(game):
    for i in range(15): pack(game, "cosmetics", f"outfit-{i:02}")
    report = crash_report.finish(left(game))
    assert report.facts["Mods"].endswith("outfit-11 1.0; and 3 more (all under MODS)") and "outfit-14" not in report.facts["Mods"]
    assert "\n\nMODS\n  models outfit-00 1.0\n" in report.text and "  models outfit-14 1.0\n\nTHE GAME'S LOG" in report.text and report.facts["Build"] == "825969"
    assert crash_report.finish(report.path).text == report.text  # finished twice: as it was


@pytest.mark.parametrize("info, told", [("{", "odd (info.json cannot be read)"), ("[1]", "odd (info.json cannot be read)"), ("[" * 100_000, "odd (info.json cannot be read)"), ("\x00\xff", "odd (info.json cannot be read)"),
                                        ({"id": ["a"], "version": {"b": 1}}, "odd"), ({"id": 7, "version": 1.5}, "7 1.5"), ({"id": "a\nCrashed in: x+0x1", "version": "\u202e\u2028 2"}, "a Crashed in: x+0x1 2"),
                                        ('{"id": "\\ud800x"}', "x"), ({"id": "n" * 5000}, "n" * 80), ({"id": "by-Rad Rick", "version": "C:\\Users\\Jo Doe\\1"}, "by-(player) (folder)\\1")],
                         ids=["cut short", "a list", "deep", "not text", "odd types", "numbers", "two lines", "half a letter", "long", "names"])
def test_a_broken_info_json(game, info, told):
    pack(game, "cosmetics", "odd", info)
    report = crash_report.finish(left(game)); assert report.facts["Mods"] == f"models {told}" and report.facts["Crashed in"] == "igvk64.dll+0x5CFAB2"


def test_a_huge_info_json_and_a_folder_that_cannot_be_read(game, monkeypatch):
    pack(game, "cosmetics", "huge", '{"id": "huge", "x": "' + "x" * (9 << 20) + '"}'); (game.parent / "gamedata" / "plugins").mkdir(); real = Path.iterdir
    monkeypatch.setattr(Path, "iterdir", lambda self: (_ for _ in ()).throw(PermissionError(13, "held")) if self.name == "plugins" else real(self))
    assert crash_report.finish(left(game)).facts["Mods"] == "plugin (the folder could not be read); models huge (info.json cannot be read)"


def test_a_plugin_in_the_stack_and_one_that_is_not(game):
    pack(game, "plugins", "some-pack"); pack(game, "plugins", "other-pack")
    behind = RAW.replace("   1  skate 3.exe+0x123456", "   1  some-pack\\plugin.dll+0x1A40\n   2  skate 3.exe+0x123456")
    facts = crash_report.finish(left(game, raw=behind + "\nOTHER THREADS\n  thread 3\n     0  other-pack\\plugin.dll+0x1\n")).facts
    assert facts["Mods"] == "plugin other-pack 1.0, some-pack 1.0" and facts["Crash went through"] == "plugin some-pack"
    report = crash_report.finish(left(game, raw=RAW.replace("Crashed in: igvk64.dll", "Crashed in: skate-pack\\plugin.dll")))
    assert report.facts["Crash went through"] == "plugin skate-pack" and report.where.startswith("skate-pack\\plugin.dll+0x5CFAB2 (a plugin that was added to the game)")
    assert "Crash went through" not in crash_report.finish(left(game)).facts


START = 'LAST_POSITION start map C:\\Users\\Jo Doe\\maps\\Plaza.s3map (last skated there)\n'
GOING = "TRAVEL next map=D:\\a\\gamedata\\maps\\Big Plaza 2.blend id= resume_career=0 scene=0 leave_scene=0 character= physics_mode= park=1 teleport=0 skate_with=0\n"
HERE = "CUSTOM_MAP Big Plaza 2 'My park': sky DIST_University, render location university, 3 markers, Blender 4.2, from the cache\n"
SET = "TRAVEL next map=private/cas/CreateSkater.skate id= resume_career=0 scene=1 leave_scene=0 character= physics_mode= park=0 teleport=0 skate_with=0\n"
BACK = "TRAVEL next map= id= resume_career=0 scene=0 leave_scene=1 character= physics_mode= park=0 teleport=0 skate_with=0\n"
AWAY = "TRAVEL next map=D:\\a\\cache\\DownTown.skate id=fe:x resume_career=0 scene=0 leave_scene=0 character= physics_mode= park=0 teleport=0 skate_with=0\n"


@pytest.mark.parametrize("lines, told", [(START, "custom map Plaza"), (GOING, "custom map Big Plaza 2"), (START + GOING + HERE, "custom map Big Plaza 2"), (GOING + HERE + SET, "custom map Big Plaza 2"),
                                         (GOING + HERE + SET + BACK, "custom map Big Plaza 2"), (GOING + HERE + AWAY, "none"), (GOING + "CUSTOM_MAP failed: x\nWORLD dist_university stream=DIST_University\n", "none"),
                                         ("CUSTOM_MAP locations: 3 custom map(s) in the Challenge Map's Locations list\nCUSTOM_MAP exporting D:\\a\\b.blend with x\n", "none")])
def test_a_custom_map_counts_while_it_is_played(game, lines, told):
    (game.parent / "gamedata" / "maps").mkdir(); (game.parent / "gamedata" / "maps" / "Installed.s3map").write_bytes(b"")
    report = crash_report.finish(left(game, log=LOG + lines)); assert report.facts["Mods"] == told
    for private in PRIVATE: assert private not in report.text, private


def test_without_a_log(game):
    assert crash_report.finish(left(game, log=None)).facts["Mods"] == "not known"
    pack(game, "cosmetics", "a-outfit"); assert crash_report.finish(left(game, log=None)).facts["Mods"] == "models a-outfit 1.0"


def test_a_report_finished_long_after_says_so(game):
    pack(game, "cosmetics", "a-outfit"); old = left(game); os.utime(old, (1000, 1000))
    assert crash_report.finish(old).facts["Mods"] == f"models a-outfit 1.0 (as found on {datetime.date.today()}, not at the crash)"


def test_the_overlays(game):
    raw = RAW + "\nLOADED FILES (name, version, address, size)\n  graphics-hook64.dll                      1.8.6.0  00007FF 1\n  ReShade64.dll                            6.0  00007FF 1\n"
    assert crash_report.finish(left(game, raw=raw)).facts["Also loaded"] == "OBS, ReShade"


def test_every_folder_the_launcher_fills_is_looked_at():
    names = [line.split('"')[1] for f in Path(crash_report.__file__).parent.glob("*.py") for line in f.read_text(encoding="utf-8").splitlines() if "_FOLDER = \"" in line]
    assert len(names) >= 9 and set(names) <= set(crash_report.PACKS)


def test_the_values_of_typed_settings(game):
    line = ("CONFIG D:\\a\\config.ini: debug_camera off, controller_profile Bob's, pad one, pad_trace off, button_prompts auto, ps3_files D:\\Games, Bob\\Grandma, v10_bounce_pop on, "
            "online (unset: off), online_name Zed, Zee, online_server (unset: the build's), online_challenge Rad Lads, x y, pad_poll_hz 60\n")
    text = crash_report.finish(left(game, log=line + "CONFIG D:\\a\\config.ini: controller_profile = Bob's pad saved\nCONFIG D:\\a\\config.ini: max_fps = 60 saved\n")).text
    assert ("controller_profile (left out), pad_trace off, button_prompts auto, ps3_files (left out), v10_bounce_pop on, online (unset: off), online_name (left out), online_server (left out), "
            "online_challenge (left out), pad_poll_hz 60\n") in text and "max_fps = 60 saved" in text
    for private in (*PRIVATE, "pad one", "x y"): assert private not in text, private
    assert "controller_profile (unset), pad_trace" in crash_report.finish(left(game, log="CONFIG D:\\a\\c.ini: controller_profile (unset), pad_trace off\n")).text


# ---- Windows' own record (Application Error, 1000)
def event(game: Path, code: str = "c0000409", file: str = r"C:\WINDOWS\System32\ucrtbase.dll", offset: str = "000000000007286e") -> list[str]:
    return [game.name, "1.0", "6954a1b2", file.rpartition("\\")[2], "1.0", "1", code, offset, "0x1a", "0x1", str(game), file, "id", "", ""]


def test_windows_own_record(game, monkeypatch):
    def finished(*events, raw=OUTSIDE):
        monkeypatch.setattr(crash_report, "_windows_events", lambda crash: list(events)); return crash_report.finish(left(game, raw=raw))
    report = finished(event(game, code="c0000005"), event(game.parent / "elsewhere" / game.name), ["odd"], event(game))
    assert report.facts["Crashed in"] == "ucrtbase.dll+0x7286E (from Windows' own record)" and report.where == "ucrtbase.dll+0x7286E"
    assert finished(event(game, file=str(game))).where == "skate 3.exe+0x7286E (the game's own code)"
    report = finished(event(game, file=r"D:\Jo's\gamedata\plugins\some-pack\mod\plugin.dll"))
    assert report.facts["Crashed in"].startswith("some-pack\\plugin.dll+0x7286E") and report.facts["Crash went through"] == "plugin some-pack" and "Jo's" not in report.text.partition("THE GAME'S LOG")[0]
    assert finished(event(game, file="unknown", offset="00007ffd12345678")).where == "Not in any loaded file"
    assert "Crashed in" not in finished().facts and finished(event(game), raw=RAW).facts["Crashed in"] == "igvk64.dll+0x5CFAB2"


def test_what_windows_prints(game, monkeypatch):
    """With named values, and as an older Windows 10 prints them."""
    monkeypatch.undo(); asked = []; values = event(game); values[11] = "C:\\a &amp; b\\c.dll"
    for form in ("<Data Name='x'>{}</Data>", "<Data>{}</Data>"):
        out = "<Event><EventData>" + "".join(form.format(v) if v else "<Data/>" for v in values) + "</EventData></Event>\r\n"
        monkeypatch.setattr(crash_report.subprocess, "run", lambda command, **how: asked.append((command, how)) or type("Done", (), {"stdout": (out * 2).encode("utf-16")}))
        assert crash_report._windows_events(datetime.datetime(2026, 12, 30, 20, 16, 5)) == [values[:11] + ["C:\\a & b\\c.dll"] + values[12:]] * 2
    command, how = asked[0]; assert "2026-12-30T20:15:05.000Z" in command[3] and "2026-12-30T20:17:05.000Z" in command[3] and how["timeout"] <= 2
    monkeypatch.setattr(crash_report.subprocess, "run", lambda *a, **k: (_ for _ in ()).throw(crash_report.subprocess.TimeoutExpired("wevtutil", 2)))
    assert crash_report._windows_events(datetime.datetime(2026, 12, 30)) == []


def test_the_command_line():
    assert crashed(["--crash-report", "a b.txt"]) == "a b.txt" and crashed([]) == "" and crashed(["--crash-report"]) == ""


def test_one_old_report_that_cannot_be_finished_does_not_stop_the_new_one(game, monkeypatch):
    old = left(game, "crash-2026-12-29_00-00-00"); new = left(game); real = crash_report._join
    monkeypatch.setattr(crash_report, "_join", lambda path: (_ for _ in ()).throw(PermissionError(13, "held")) if path == old else real(path))
    assert crash_report.finish(new).facts["Build"] == "825969"


def test_nothing_here_opens_a_connection():
    """What the crash report's files may import; nothing else in the launcher knows the folder (the game: tools/test_crash_names.py)."""
    launcher = Path(crash_report.__file__).parents[1]
    allowed = {"__future__", "datetime", "getpass", "logging", "os", "re", "shutil", "dataclasses", "pathlib", "game_folder", "verification", "PyQt5.QtCore", "PyQt5.QtGui",
               "PyQt5.QtWidgets", "backend", "backend.crash_report", "backend.services", "widgets", "titlebar", "storage", "itertools", "html", "json", "time",
               "subprocess",  # (for wevtutil, which reads this PC's event log)
               "ctypes"}      # (for SetWindowPos, which puts the window in front)
    imported = {file: {name for n in ast.walk(ast.parse((launcher / file).read_text(encoding="utf-8"))) if isinstance(n, (ast.Import, ast.ImportFrom))
                       for name in ([a.name for a in n.names] if isinstance(n, ast.Import) else [n.module, *(f"{n.module}.{a.name}" for a in n.names if n.module == "PyQt5")])}
                for file in ("backend/crash_report.py", "gui/crash_report_dialog.py", "gui/widgets.py")}
    for file in ("backend/crash_report.py", "gui/crash_report_dialog.py"): assert imported[file] <= allowed, imported[file] - allowed
    for file, names in imported.items(): assert not {name for name in names if name.split(".")[0] in ("urllib", "http", "socket", "ssl", "requests") or name.startswith(("PyQt5.QtNetwork", "PyQt5.QtWeb"))}, file
    text = (launcher / "backend/crash_report.py").read_text(encoding="utf-8"); assert text.count("subprocess.run(") == text.count("wevtutil.exe") == 1 and "Popen" not in text
    text = (launcher / "gui/crash_report_dialog.py").read_text(encoding="utf-8"); assert text.count("ctypes.windll") == text.count("ctypes.windll.user32.SetWindowPos(") == 1
    assert "ctypes" not in imported["backend/crash_report.py"]
    know = {f.relative_to(launcher).as_posix() for part in ("backend", "gui") for f in (launcher / part).rglob("*.py") if "crash_report" in f.read_text(encoding="utf-8") or "crash-reports" in f.read_text(encoding="utf-8")}
    assert know == {"backend/crash_report.py", "gui/crash_report_dialog.py", "gui/main_window.py", "gui/widgets.py"}


# ---- the window's own title bar (gui/titlebar.py), as the launcher's
def test_the_window_has_the_launchers_title_bar(qtbot, game):
    dialog = CrashReportDialog(crash_report.finish(left(game))); qtbot.addWidget(dialog); dialog.show()
    assert dialog.windowFlags() & Qt.FramelessWindowHint and dialog.titlebar.isVisible() and dialog.titlebar.minimise.isVisible()
    dialog.titlebar.maximise.click(); qtbot.waitUntil(lambda: dialog.form.property("square") is True)
    dialog.titlebar.maximise.click(); qtbot.waitUntil(lambda: dialog.form.property("square") is False)
    dialog.titlebar.close.click(); assert not dialog.isVisible()


def test_over_the_launcher_it_cannot_be_minimised(qtbot, game):  # the launcher waits for it, and would be locked with nothing on the screen
    launcher = QWidget(); qtbot.addWidget(launcher)
    dialog = CrashReportDialog(crash_report.finish(left(game)), "", launcher); dialog.show()
    assert not dialog.titlebar.minimise.isVisible() and dialog.titlebar.close.isVisible()


def test_a_report_that_cannot_be_read_is_told(qtbot, services, game, monkeypatch):
    told = []; monkeypatch.setattr(crash_report_dialog.QMessageBox, "critical", lambda *words: told.append(words[-1]))
    def broken(_path): raise OSError("held")
    monkeypatch.setattr(crash_report_dialog, "finish", broken)
    assert show_crash_report(services, left(game)) is False and told == ["Skate 3 crashed. Its report could not be read."]


# ---- what the last review found
OUTSIDE_NOW = "SKATE 3 COMMUNITY EDITION CRASH REPORT\nBuild: 1\nTime: 2026-12-30 14:16:25 (UTC 2026-12-30 20:16:25)\nException: 0xC0000409 (seen from outside: Windows ended the game before it could write more)\n"


def test_the_next_crash_within_seconds_is_a_crash_of_its_own(qtbot, services, game, monkeypatch):
    shown = []; monkeypatch.setattr(CrashReportDialog, "exec_", lambda self: shown.append(self.report.path.name))
    window = MainWindow(services); qtbot.addWidget(window); window._launched_at = time.time() - 5
    first = left(game); window._on_game_exit(0xC0000005)
    second = left(game, "crash-2026-12-30_14-16-25", raw=OUTSIDE_NOW); window.show_crash(str(second))
    assert second.exists() and shown == [first.name, second.name]


def test_an_old_report_finished_late_keeps_its_time(game):
    old = left(game, "crash-2026-12-01_10-00-00"); os.utime(old, (time.time() - 86400,) * 2)
    since = time.time() - 5; crash_report.finish(left(game, raw=HIDDEN))
    assert crash_report.latest(old.parent, since) is None and "THE GAME'S LOG" in old.read_text(encoding="utf-8")


def test_typed_names_in_the_start_arguments_go(game):
    cleaned = crash_report.clean_log([r'PLAYTEST arguments: "D:\S3\skate 3.exe" "--controller-profile" "Grandmas pad" "--tas-open" "D:\runs\Grandmas run.s3tas" "--hidden"'])
    assert "Grandma" not in cleaned and '"--hidden"' in cleaned


def test_another_games_exit_code_is_left_alone(qtbot, services, game, monkeypatch, tmp_path):  # a game of another kind: no gamedata, no reports
    told = []; monkeypatch.setattr(QMessageBox, "critical", lambda *words: told.append(words))
    other = tmp_path / "other" / "skate3.exe"; other.parent.mkdir(); other.write_bytes(b"MZ")
    settings = services.settings.load(); settings["game"]["executable"] = str(other); services.settings.save(settings)
    window = MainWindow(services); qtbot.addWidget(window); window._on_game_exit(0xC0000005); qtbot.wait(2300)
    assert not told and not list(other.parent.glob("**/crash-*"))
