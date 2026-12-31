"""==== crash report ==== The real thing: the launcher starts the real game, hidden and silent, memory is ripped out from under it
(tools/crash_game.py), and the crash window must open with a report worth reading. Only when SKATE3_CRASH_GAME names a packed game
(tools/make_playtest.py) under a name of its own, skate3_<what>_copy.exe, with no launcher.exe beside it; about 40 s each."""
from __future__ import annotations

import ctypes
import os
import re
from pathlib import Path

import pytest
from PyQt5.QtCore import QDir, Qt

from gui.crash_report_dialog import CrashReportDialog
from gui.main_window import MainWindow
from gui.theme import stylesheet

GAME = os.environ.get("SKATE3_CRASH_GAME", "")
pytestmark = pytest.mark.skipif(not GAME, reason="SKATE3_CRASH_GAME names no packed game to crash")
LAUNCHER = Path(__file__).parents[1]
AT_ONCE = 0  # not a share: Windows ends the game before it can write a word, as it does with a damaged heap


@pytest.mark.parametrize("share", [0.1, 2, 25, 100, AT_ONCE])
def test_memory_goes_and_the_crash_window_opens(qtbot, services, monkeypatch, tmp_path, share):
    monkeypatch.syspath_prepend(str(LAUNCHER.parent / "tools"))
    import crash_game
    assert not Path(GAME).with_name("launcher.exe").exists(), "the game would open it on the screen"
    ctypes.windll.kernel32.SetErrorMode(0x8003)  # (the game inherits it: no Windows error box on the screen)
    monkeypatch.setenv("SKATE3_TEST_CRASH", "1")  # (no message box, whose sound is heard: crash_report.cpp)
    services.settings.set("game.executable", GAME)
    services.settings.set("game.launch_arguments", "--hidden --mute-audio --no-controller --menu-open 0")
    QDir.addSearchPath("assets", str(LAUNCHER / "assets"))
    window = MainWindow(services); qtbot.addWidget(window); window.setStyleSheet(stylesheet(LAUNCHER)); shown, refused = [], []
    monkeypatch.setattr(window, "show_and_raise", lambda: None); monkeypatch.setattr(window.tray, "hide_for_game", lambda *a: None)
    monkeypatch.setattr("gui.main_window.QMessageBox.critical", lambda *a: refused.append(a[2]))
    monkeypatch.setattr(CrashReportDialog, "exec_", lambda dialog: shown.append(dialog))
    try:
        window.launch_game()
        qtbot.waitUntil(lambda: services.launcher.running or bool(refused), timeout=60000); assert not refused
        qtbot.wait(32000)  # in the park, with a SPEED line behind it (the game holds its log: only time tells)
        assert services.launcher.running
        if share == AT_ONCE: ctypes.windll.kernel32.TerminateProcess(ctypes.c_void_p(int(services.launcher._process._handle)), 0xC0000374)
        else: print(f"\n==== {share} %: {crash_game.rip(services.launcher._process.pid, share) / 1e6:.1f} MB taken")
        qtbot.waitUntil(lambda: bool(shown), timeout=60000)
    finally:
        if services.launcher.running: services.launcher._process.kill()
    dialog, text = shown[0], shown[0].report.text
    print(text[:2600])
    dialog.setAttribute(Qt.WA_DontShowOnScreen); dialog.show(); qtbot.wait(50); dialog.grab().save(str(tmp_path / "window.png")); dialog.hide()
    assert dialog.windowTitle() == "Skate 3 crashed" and "\nSPEED " in text and not re.search(r"[A-Za-z]:\\", text)
    Path(f"{dialog.report.path}.box").unlink(missing_ok=True)  # (without a launcher.exe beside the game a message box may have told the player)
    outside = "seen from outside" in text  # Windows ended the game before it could write its report: the watcher's
    if share == AT_ONCE: assert outside
    elif outside: assert "\nCRASH code=" not in text or "+0x" in dialog.report.facts["Crashed in"]  # (what the game did write is used)
    else: assert dialog.report.facts["Crashed in"] and "STACK OF THE CRASHED THREAD" in text and ("LOADED FILES" in text or "broke off here" in text)
    assert len(shown) == 1
