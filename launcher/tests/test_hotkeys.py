"""Settings > Game > Hotkeys: config.ini's `hotkeys` line read as the game reads it, and a key (or a controller's buttons) picked, refused
and put back."""
from __future__ import annotations

import re
from pathlib import Path

import pytest

from backend import hotkeys
from backend.controllers.devices import DeviceListing
from backend.controllers.pad_config import Handler
from backend.controllers.pad_mapping import key_table
from backend.game_settings import GameSettings
from test_game_settings import CONFIG

GAME = Path(__file__).resolve().parents[2]


def test_the_game_has_the_same_keys() -> None:
    header = (GAME / "assets" / "include" / "skate3" / "assets" / "hotkeys.hpp").read_text(encoding="utf-8")
    game = [(action, int(code, 16), key) for action, code, key in re.findall(r'\{"([a-z_]+)", (0x[0-9A-F]+), "([^"]+)"\}', header)]
    assert [(h.id, hotkeys.CODES[h.key], h.key) for h in hotkeys.HOTKEYS] == game[:len(hotkeys.HOTKEYS)]
    assert [(h.id, hotkeys._buttons(h.key), hotkeys.label(h.id, h.key)) for h in hotkeys.PAD_HOTKEYS] == game[len(hotkeys.HOTKEYS):]
    buttons = re.findall(r'\{"([A-Z]\w*)", (0x[0-9A-F]+), "[^"]+"\}', header)
    assert [(name, int(bit, 16)) for name, bit in buttons] == list(hotkeys.PAD_BUTTONS.items())
    fixed = header.split("fixed_keys{", 1)[1].split("}", 1)[0]
    assert {int(code, 16) for code in re.findall(r"0x[0-9A-F]+", fixed)} == hotkeys.FIXED
    template = (GAME / "tools" / "deck_viewer" / "playtest_config.hpp").read_text(encoding="utf-8")
    assert '"hotkeys =\\n"' in template and all(h.id in template for h in hotkeys.HOTKEYS + hotkeys.PAD_HOTKEYS)


@pytest.mark.parametrize("line, changed", [  # the cases of the game's own test (tools/deck_viewer/playtest_config_tests.cpp)
    ("", {}), ("chat:Y record_clip:Num++", {"chat": "Y", "record_clip": "Num++"}),
    ("record_clip:F10 save_last_run:F9", {"record_clip": "F10", "save_last_run": "F9"}),
    ("chat", {}), ("chat:", {}), (":Y", {}), ("chat:Nope", {}), ("dance:Y", {}), ("chat:F4", {}), ("chat:Esc", {}), ("chat:Shift", {}),
    ("chat:Wheel Up", {}), ("chat:1", {}), ("chat = Y", {}), ("chat:Nope brighter:R", {"brighter": "R"}), ("chat:F9", {}),
    ("chat:Y brighter:Y", {"brighter": "Y"}), ("chat:F9 record_clip:F10", {}),
    ("chat:Y pad_restart:X+RB pad_free_camera:LT+RT+Down", {"chat": "Y", "pad_restart": "RB+X", "pad_free_camera": "LT+RT+Down"}),
    ("pad_restart", {}), ("pad_restart:", {}), ("pad_restart:X", {}), ("pad_restart:X+X", {}), ("pad_restart:X+", {}), ("pad_restart:RB+Start", {}),
    ("pad_restart:T", {}), ("pad_restart:LB+Down", {}), ("pad_restart:LB+RB+A", {}), ("chat:RB+X", {}), ("pad_restart:LB+X", {}),
    ("pad_restart:LB+RB+X", {}), ("pad_restart:Left+RS+A", {}), ("pad_spawn_on:RB+X pad_restart:LB+X", {"pad_spawn_on": "RB+X", "pad_restart": "LB+X"}),
])
def test_the_line_is_read_as_the_game_reads_it(line: str, changed: dict[str, str]) -> None:
    keys = hotkeys.read(line)
    assert keys == {**hotkeys.DEFAULTS, **changed}
    assert hotkeys.read(hotkeys.write(keys)) == keys and hotkeys.write(hotkeys.DEFAULTS) == ""


def _press(button, code: int, key: int = 0) -> None:
    from PyQt5.QtCore import QEvent, Qt
    from PyQt5.QtGui import QKeyEvent
    from PyQt5.QtWidgets import QApplication
    QApplication.sendEvent(button, QKeyEvent(QEvent.KeyPress, key, Qt.NoModifier, 0, code, 0))


def test_a_key_is_picked_refused_and_put_back(qtbot, tmp_path: Path) -> None:
    from PyQt5.QtCore import QEvent, Qt
    from PyQt5.QtGui import QFocusEvent
    from PyQt5.QtWidgets import QApplication, QLabel, QPushButton
    from gui.game_settings_panel import GameSettingsPanel
    path = tmp_path / "config.ini"  # (an older game's: no hotkeys line yet)
    path.write_text(CONFIG.replace("0 = uncapped.", "0 = uncapped. F3 turns the cap off and on while playing."), encoding="utf-8")
    panel = GameSettingsPanel(); qtbot.addWidget(panel); panel.set_file(path)
    assert "Hotkeys" in [panel.categories.item(i).text() for i in range(panel.categories.count())]
    buttons = panel._hotkey_buttons
    shown = lambda: {action: button.text().replace(" + ", "+").replace("D-pad ", "") for action, button in buttons.items()}
    saved = lambda: GameSettings(path).load().find("", "hotkeys").value
    assert shown() == hotkeys.DEFAULTS and saved() == ""

    buttons["chat"].click()
    assert buttons["chat"].text() == "Press a key…"
    _press(buttons["chat"], ord("Y"), Qt.Key_Y)
    assert shown() == {**hotkeys.DEFAULTS, "chat": "Y"} and saved() == "chat:Y" and "Online chat saved: Y." in panel.note.text()
    _press(buttons["chat"], ord("U"), Qt.Key_U)  # (not clicked: nothing waits)
    buttons["frame_cap"].click(); _press(buttons["frame_cap"], 0x54, Qt.Key_T)  # the key chat left is free
    assert saved() == "chat:Y frame_cap:T"
    assert any("T turns the cap off and on" in label.text() for label in panel.findChildren(QLabel))  # the cap's own row says so

    for code, key, why in ((ord("Y"), Qt.Key_Y, "Y is already used for Online chat"), (0x09, Qt.Key_Tab, "Tab is already used for PB Leaderboard"),
                           (0x73, Qt.Key_F4, "needs that key"), (0x0D, Qt.Key_Return, "needs that key"), (0x10, Qt.Key_Shift, "needs that key")):
        before = path.read_bytes()
        buttons["record_clip"].click(); _press(buttons["record_clip"], code, key)
        assert buttons["record_clip"].text() == "F9" and path.read_bytes() == before and why in panel.note.text() and "Not changed" in panel.note.text()
    assert "TAS" not in panel.note.text()

    buttons["record_clip"].click(); _press(buttons["record_clip"], 0x1B, Qt.Key_Escape)  # Esc, and going somewhere else, keep the key
    assert buttons["record_clip"].text() == "F9" and not buttons["record_clip"].waiting
    buttons["record_clip"].click(); QApplication.sendEvent(buttons["record_clip"], QFocusEvent(QEvent.FocusOut))
    assert buttons["record_clip"].text() == "F9" and not buttons["record_clip"].waiting

    again = GameSettingsPanel(); qtbot.addWidget(again); again.set_file(path)  # what a new start of the launcher shows
    assert {a: b.text() for a, b in again._hotkey_buttons.items() if a not in hotkeys.PADS} == {**{h.id: h.key for h in hotkeys.HOTKEYS}, "chat": "Y", "frame_cap": "T"}
    panel.findChild(QPushButton, "resetHotkeys").click()
    assert shown() == hotkeys.DEFAULTS and saved() == ""
    assert path.read_text(encoding="utf-8").count("hotkeys =") == 1


class _Pads:
    """An Xbox pad whose held inputs the test sets, in place of the launcher's pad reader."""
    def __init__(self, down: list[str]):
        self.down, self.started = down, 0

    def start(self) -> None:
        self.started += 1

    def stop(self) -> None:
        self.started = 0

    def devices(self) -> list:
        return [DeviceListing(Handler.xinput, "XInput Pad #2")]

    def raw_values(self, handler: Handler, device: str) -> list[int]:
        return [255 if k.name in self.down else 0 for k in key_table(handler).keys] if handler is Handler.xinput else []


def test_a_controllers_buttons_are_picked_by_holding_them(qtbot, tmp_path: Path) -> None:
    from PyQt5.QtCore import Qt
    from gui.game_settings_panel import GameSettingsPanel
    path = tmp_path / "config.ini"
    path.write_text(CONFIG, encoding="utf-8")
    panel = GameSettingsPanel(); qtbot.addWidget(panel); panel.set_file(path)
    down: list[str] = []
    saved = lambda: GameSettings(path).load().find("", "hotkeys").value

    def hold(action: str, *steps: list[str]):
        button = panel._hotkey_buttons[action]
        pads = button._devices = _Pads(down)
        button.click()
        assert button.waiting and "Hold the buttons" in button.text() and pads.started == 1
        button._timer.stop()  # (the test is the clock)
        for step in steps:
            down[:] = step
            button._read()
        return button, pads

    button, pads = hold("pad_restart", [], ["RB"], ["RB", "X"], ["X"])
    assert button.waiting and saved() == ""  # until all are let go
    down[:] = []; button._read()
    assert not button.waiting and pads.started == 0 and button.text() == "RB + X" and saved() == "pad_restart:RB+X"
    assert "Controller: fast restart saved: RB + X." in panel.note.text()
    hold("pad_free_camera", ["LT"], ["LT", "RT", "Down"], [])
    assert saved() == "pad_free_camera:LT+RT+Down pad_restart:RB+X" and panel._hotkey_buttons["pad_free_camera"].text() == "LT + RT + D-pad Down"

    for pressed, why in ((["A"], "two or more"), (["LB", "Down"], "LB menu"), (["RB", "Start"], "Start and Back"), (["RB", "X", "Y"], "fast restart (RB + X)")):
        button, _ = hold("pad_watch_next", pressed, [])
        assert button.text() == "LB + B" and saved() == "pad_free_camera:LT+RT+Down pad_restart:RB+X" and "Not changed" in panel.note.text() and why in panel.note.text()
    hold("pad_watch_next", ["LB", "B"], [])  # its own buttons again
    assert "pad_watch_next" not in saved() and "Not changed" not in panel.note.text()

    button, pads = hold("pad_spawn_on", [], [])  # nothing in 5 s, and Esc
    button._capture.remaining = 0; button._read()
    assert not button.waiting and pads.started == 0 and "No controller button was pressed" in panel.note.text()
    button, pads = hold("pad_spawn_on", ["RB"])
    _press(button, ord("Q"), Qt.Key_Q)
    assert button.waiting
    _press(button, 0x1B, Qt.Key_Escape)
    assert not button.waiting and pads.started == 0 and button.text() == "LB + X"


def test_texts_name_the_players_keys(tmp_path: Path) -> None:
    keys = hotkeys.read("record_clip:R pb_leaderboard:P brighter:Num++ darker:Num+-")
    assert hotkeys.in_text("press F9 / F10, Tab opens", keys) == "press R / F10, P opens"
    assert hotkeys.in_text("The Up and Down arrow keys change it.", keys) == "The Num++ and Num+- keys change it."
    assert hotkeys.in_text("The Up and Down arrow keys, F4 and F9.", hotkeys.DEFAULTS) == "The Up and Down arrow keys, F4 and F9."
    text = "F2 or D-pad Left + right stick click; LB + D-pad Up resets, LB + D-pad up is the marker, LB + B"
    assert hotkeys.in_text(text, hotkeys.DEFAULTS) == text
    assert hotkeys.in_text(text, hotkeys.read("pad_free_camera:RS+Down pad_restart:RB+X pad_watch_next:LB+RB")) == "F2 or D-pad Down + RS; RB + X resets, LB + D-pad up is the marker, LB + RB"
    exe = tmp_path / "skate 3.exe"; exe.write_bytes(b"MZ")
    assert hotkeys.of_game(str(exe)) == hotkeys.of_game("") == hotkeys.DEFAULTS
    (tmp_path / "config.ini").write_text("max_fps = 60\nhotkeys = chat:Y\n", encoding="utf-8")
    assert hotkeys.of_game(str(exe))["chat"] == "Y"
