"""The launcher refreshes itself whenever its data folder changes (each minute the game runs, an update check, ...): what you
are typing in Settings > Launch and your place in the Mods list stay as they are."""
from __future__ import annotations

import pytest
from PyQt5.QtCore import Qt

from conftest import make_sce
from gui.main_window import MainWindow


def _window(qtbot, services, monkeypatch, page: int) -> MainWindow:
    from backend.controllers import devices
    monkeypatch.setattr(devices, "WINDOWS", False)  # never the user's pads
    window = MainWindow(services); qtbot.addWidget(window)
    window.setAttribute(Qt.WA_DontShowOnScreen, True)
    window.resize(1300, 800); window.show(); window.navigate(page)
    qtbot.wait(300)  # (the setup's own writes are refreshed)
    return window


def _game_ran_a_minute(qtbot, services, window) -> None:
    """What the game's monitor thread writes each minute; Home's Play Time shows that the window's own watcher and timer refreshed."""
    before = window.ui.playTimeLabel.text()
    services.play_time.credit("default", 60)
    qtbot.waitUntil(lambda: window.ui.playTimeLabel.text() != before, timeout=5000)
    qtbot.wait(50)  # (the list's delayed layout)


@pytest.mark.parametrize("box, key", [("args_edit", "launch_arguments"), ("exe_edit", "executable")])
def test_a_refresh_keeps_what_is_being_typed(qtbot, services, monkeypatch, box, key) -> None:
    window = _window(qtbot, services, monkeypatch, MainWindow.SETTINGS_PAGE)
    edit = getattr(window, box)
    qtbot.keyClicks(edit, "--no")
    _game_ran_a_minute(qtbot, services, window)
    assert edit.text() == "--no"
    qtbot.keyClicks(edit, "-aa "); qtbot.keyClick(edit, Qt.Key_Return)
    assert services.settings.get(f"game.{key}") == edit.text() == "--no-aa"
    services.settings.set(f"game.{key}", "--other")  # saved from elsewhere (the console) with nothing typed since: shown
    qtbot.waitUntil(lambda: edit.text() == "--other", timeout=5000)


def test_a_refresh_keeps_the_cursor_in_the_launch_options(qtbot, services, monkeypatch) -> None:
    services.settings.set("game.launch_arguments", "--no-aa")
    window = _window(qtbot, services, monkeypatch, MainWindow.SETTINGS_PAGE)
    window.args_edit.setSelection(2, 2)
    _game_ran_a_minute(qtbot, services, window)
    assert window.args_edit.selectedText() == "no"


@pytest.mark.parametrize("mode", ["grid", "list"])
@pytest.mark.parametrize("case", ["nothing selected", "details open", "details open, on another page"])
def test_a_refresh_keeps_the_place_in_the_mods_list(qtbot, services, tmp_path, monkeypatch, mode, case) -> None:
    for i in range(30): services.mods.install(make_sce(tmp_path / f"mod{i}.sce", mod_id=f"mod_{i:02}"))
    services.settings.set("ui.mod_view", mode)
    window = _window(qtbot, services, monkeypatch, 1)
    view = window.ui.modList; bar = view.verticalScrollBar()
    if case != "nothing selected":
        qtbot.mouseClick(view.viewport(), Qt.LeftButton, pos=view.visualItemRect(view.item(1)).center())
        qtbot.waitUntil(lambda: window.ui.modDetails.maximumWidth() == 380, timeout=5000); qtbot.wait(50)
        assert window.selected_mod == "mod_01"
    bar.setValue(bar.maximum() // 2); place = bar.value()
    assert place > 200
    if "another page" in case: window.navigate(0)
    _game_ran_a_minute(qtbot, services, window)
    window.navigate(1); qtbot.wait(50)
    current = view.currentItem()
    assert (current.data(Qt.UserRole) if current else "") == window.selected_mod == ("" if case == "nothing selected" else "mod_01")
    assert bar.value() == place
