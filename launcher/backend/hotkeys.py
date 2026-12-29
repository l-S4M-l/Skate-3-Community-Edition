"""The game's keyboard keys and controller buttons a player can change: Settings > Game > Hotkeys (gui/game_settings_panel.py) and
config.ini's `hotkeys` line, which holds the changed ones only ("chat:Y pad_restart:RB+X"; empty = the game's own).

The game reads the same line with the same tables (assets/include/skate3/assets/hotkeys.hpp; tests/test_hotkeys.py compares them).
"""
from __future__ import annotations

import re
from dataclasses import dataclass

from .controllers.pad_config import Handler
from .controllers.pad_mapping import XboxPad, key_table
from .game_settings import GameSettings, config_for


@dataclass(frozen=True)
class Hotkey:
    id: str    # its word in config.ini
    key: str   # the key the game gives it, or the buttons held together ("LB+Up")
    title: str
    text: str


HOTKEYS = (
    Hotkey("free_camera", "F2", "Free camera", "Needs Debug Camera on (in the game: Control Settings)."),
    Hotkey("record_clip", "F9", "Record a clip", "Starts a demo. Press it again to save it."),
    Hotkey("save_last_run", "F10", "Save last run", "Saves your last run as a demo, or the last two minutes in free skate."),
    Hotkey("chat", "T", "Online chat", "Type a line to the other players."),
    Hotkey("pb_leaderboard", "Tab", "PB Leaderboard", "Opens and closes your scores (the bracket in a tournament)."),
    Hotkey("online_games", "F6", "Find online games", "Shows the games you can join."),
    Hotkey("realistic_window", "F12", "Realistic Mod window", "Opens and closes the mod's settings while you skate."),
    Hotkey("controller_setup", "F8", "Controller setup", "Opens the controller settings."),
    Hotkey("bounce_pop", "F5", "1.0 Bounce Pop", "Turns it on and off."),
    Hotkey("frame_cap", "F3", "Frame-rate cap", "Turns it off and on."),
    Hotkey("brighter", "Up", "Brightness up", "Hold it for more."),
    Hotkey("darker", "Down", "Brightness down", "Hold it for more."),
)
PAD_HOTKEYS = (
    Hotkey("pad_free_camera", "Left+RS", "Controller: free camera", "Needs Debug Camera on (in the game: Control Settings)."),
    Hotkey("pad_restart", "LB+Up", "Controller: fast restart", "Starts your Party Play run again at once. Needs Better Party Play on."),
    Hotkey("pad_watch_next", "LB+B", "Controller: watch the next player", "In online free skate."),
    Hotkey("pad_spawn_on", "LB+X", "Controller: spawn on that player", "While you watch them."),
)
PADS = {h.id for h in PAD_HOTKEYS}
PAD_BUTTONS = {"LB": 0x100, "RB": 0x200, "LT": 0x10000, "RT": 0x20000, "Up": 0x1, "Down": 0x2, "Left": 0x4, "Right": 0x8, "LS": 0x40, "RS": 0x80,
               "A": 0x1000, "B": 0x2000, "X": 0x4000, "Y": 0x8000}  # XInput's bits, and one of the game's own for each trigger
MENU_BUTTONS = {"Start": 0x10, "Back": 0x20}  # no hotkey: they open the game's menus
TRIGGER = 30  # XINPUT_GAMEPAD_TRIGGER_THRESHOLD, as the game has it
DEFAULTS = {h.id: h.key for h in HOTKEYS + PAD_HOTKEYS}
# Windows virtual keys no hotkey can have: the mouse, the modifiers, the keys the game's screens use themselves, and the punctuation keys
# that are another character on another country's keyboard.
FIXED = frozenset((
    0x01, 0x02, 0x04, 0x05, 0x06, 0x08, 0x0D, 0x10, 0x11, 0x12, 0x1B, 0x21, 0x22, 0x24, 0x2C, 0x2D, 0x2E, 0x31, 0x32, 0x33, 0x34, 0x5B, 0x5C, 0x5D,
    0x70, 0x73, 0x76, 0x7A, 0x90, 0xA0, 0xA1, 0xA2, 0xA3, 0xA4, 0xA5, 0xBA, 0xBF, 0xC0, 0xDB, 0xDC, 0xDD, 0xDE))
CODES = {k.name: k.native for k in key_table(Handler.keyboard).keys if 0 < k.native <= 0xFF and k.native not in FIXED}  # key name -> virtual key
NAMES = {code: name for name, code in reversed(CODES.items())}  # (a key with two names: its first)


def _buttons(name: str) -> int:
    """"LB+Up" -> its bits; 0 when one is no button of a hotkey, or for one button only (each does something in the game by itself)."""
    bits = {PAD_BUTTONS.get(part, 0) for part in name.split("+")}
    return sum(bits) if 0 not in bits and len(bits) > 1 else 0


def _quick_menu(bits: int) -> bool:
    return bool(bits & PAD_BUTTONS["LB"] and bits & 0xB00F)  # LB with the D-pad, A, B or Y: the game's marker, music, dropper and reset


def _meet(a: str, a_key: str, b: str, b_key: str) -> bool:
    """One press sets off both (LB+RB with LB+RB+X too)."""
    if a in PADS and b in PADS:
        x, y = _buttons(a_key), _buttons(b_key)
        return x & y in (x, y)
    return a not in PADS and b not in PADS and CODES[a_key] == CODES[b_key]


def label(action: str, key: str) -> str:
    """The key as texts have it: the buttons one by one."""
    return " + ".join(("D-pad " if b in ("Up", "Down", "Left", "Right") else "") + b for b in key.split("+")) if action in PADS else key


def held(pad: XboxPad) -> list[str]:
    """The buttons held on a controller, as the game sees them."""
    bits = pad.buttons | (PAD_BUTTONS["LT"] if pad.left_trigger > TRIGGER else 0) | (PAD_BUTTONS["RT"] if pad.right_trigger > TRIGGER else 0)
    return [name for name, bit in (PAD_BUTTONS | MENU_BUTTONS).items() if bits & bit]


def read(text: str) -> dict[str, str]:
    """Each action's key from config.ini's line, as the game makes them of it."""
    keys = dict(DEFAULTS)
    for word in text.split():
        action, _, name = word.partition(":")
        if action in PADS:
            if (bits := _buttons(name)) and not _quick_menu(bits):
                keys[action] = "+".join(b for b, bit in PAD_BUTTONS.items() if bits & bit)
        elif action in keys and name in CODES:
            keys[action] = name

    def shared(action: str) -> bool:
        return keys[action] != DEFAULTS[action] and any(_meet(action, keys[action], b, key) for b, key in keys.items() if b != action)
    while (clash := next(filter(shared, keys), None)) is not None:  # one press for two actions: the first goes back to its own
        keys[clash] = DEFAULTS[clash]
    return keys


def write(keys: dict[str, str]) -> str:
    return " ".join(f"{action}:{key}" for action, key in keys.items() if key != DEFAULTS[action])


def pick(keys: dict[str, str], action: str, code: int) -> str:
    """The name of the key with virtual key `code`, for `action`. ValueError, in the player's words, when it cannot have that key."""
    if code not in NAMES:
        raise ValueError("The game needs that key for something else. Pick another one.")
    for other in HOTKEYS:
        if other.id != action and CODES[keys[other.id]] == code:
            raise ValueError(f"{NAMES[code]} is already used for {other.title}. Pick another key, or change that one first.")
    return NAMES[code]


def pick_buttons(keys: dict[str, str], action: str, pressed: list[str]) -> str:
    """The buttons `pressed` together on a controller, for `action`. ValueError, in the player's words, when it cannot have them."""
    if not pressed:
        raise ValueError("No controller button was pressed. Is the controller on and connected?")
    if any(b in MENU_BUTTONS for b in pressed):
        raise ValueError("Start and Back open the game's own menus. Pick other buttons.")
    key = "+".join(b for b in PAD_BUTTONS if b in pressed)
    if key == DEFAULTS[action]:
        pass
    elif not _buttons(key):
        raise ValueError("Hold two or more buttons together: each one does something in the game by itself.")
    elif _quick_menu(_buttons(key)):
        raise ValueError(f"{label(action, key)} is in the game's own LB menu. Pick other buttons.")
    for other in PAD_HOTKEYS:
        if other.id != action and _meet(action, key, other.id, keys[other.id]):
            raise ValueError(f"{label(action, key)} would also set off {other.title.partition(': ')[2]} ({label(other.id, keys[other.id])}). "
                             "Pick other buttons, or change that one first.")
    return key


def in_text(text: str, keys: dict[str, str]) -> str:
    """`text` of config.ini or the launcher, which names the game's own keys, with the player's."""
    now = {h.key: keys[h.id] for h in HOTKEYS}
    if (now["Up"], now["Down"]) != ("Up", "Down"):
        text = text.replace("Up and Down arrow keys", f"{now['Up']} and {now['Down']} keys")
    for action, named in (("pad_free_camera", "D-pad Left + right stick click"), ("pad_restart", "LB + D-pad Up"), ("pad_watch_next", "LB + B")):
        if keys[action] != DEFAULTS[action]:
            text = text.replace(named, label(action, keys[action]))
    return re.sub(r"\bF\d+\b|\bTab\b", lambda m: now.get(m[0], m[0]), text)


def of_config(settings: GameSettings) -> dict[str, str]:
    """The keys of a loaded config.ini."""
    return read(next((s.value for section in settings.sections for s in section.settings if s.key == "hotkeys"), ""))


def of_game(executable: str) -> dict[str, str]:
    """The keys of the game at `executable`: its config.ini's, or its own without one."""
    config = config_for(executable)
    try:
        return of_config(GameSettings(config).load()) if config else dict(DEFAULTS)
    except OSError:
        return dict(DEFAULTS)
