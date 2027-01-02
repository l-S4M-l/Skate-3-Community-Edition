"""Settings > Game: the game's config.ini as switches, numbers, choices and text (backend/game_settings.py).

Every change is written to the file at once (only that value's line changes). The game reads the file when it starts; the
Mods switches also from its own pause menu while it runs. The file is watched, so a change the game makes (F5, the
brightness keys, its Mods menu) shows here too.

Two of these read the same file (user, 2026-11-28, "clean up the settings"): Settings > Game has the player's settings, and
Settings > Developer the [dev] testing ones (`developer=True`). The [mods] switches are the Mods page's built-in cards, so
they are not repeated here.

The player's settings come in categories (CATEGORIES), one at a time beside a list of them; the page's search looks through all.
"""
from __future__ import annotations

import math
import re
from pathlib import Path

from PyQt5.QtCore import QElapsedTimer, QEvent, QFileSystemWatcher, QRegularExpression, Qt, QTimer, pyqtSignal
from PyQt5.QtGui import QRegularExpressionValidator
from PyQt5.QtWidgets import (QComboBox, QDoubleSpinBox, QFileDialog, QHBoxLayout, QLabel, QLineEdit, QListWidget, QPushButton, QScrollArea,
                             QSizePolicy, QSpinBox, QVBoxLayout, QWidget)

from backend import hotkeys
from backend.controllers.devices import DeviceManager
from backend.controllers.editor import GAME_SLOTS, BindingCapture, Editor
from backend.game_settings import GameSettings, Setting, _kind
from .widgets import (GutterScrollArea, SettingsCard, ShortText, ToggleSwitch, filter_setting_rows,
                      section_title, setting_row)


# Settings that hold a path: buttons beside the text pick it (user, 2026-11-24: "have a button let you pick by file ... for
# the skate 2 iso along side just the path input"). key -> (button text, "file" or "folder", file filter).
PATH_PICKERS: dict[str, list[tuple[str, str, str]]] = {
    "skate2_data": [("ISO…", "file", "Skate 2 disc image (*.iso);;All files (*)"), ("Folder…", "folder", "")],
    "skate1_data": [("ISO…", "file", "Skate 1 disc image (*.iso);;All files (*)"), ("Folder…", "folder", "")],
    "skate_it_data": [("ISO…", "file", "Decrypted Skate It disc image (*.iso);;All files (*)"), ("Folder…", "folder", "")],
    "blender": [("Browse…", "file", "Blender (blender.exe);;Programs (*.exe)")],
    # user, 2026-11-26: "in the launcher we need a way to link skater xl map folder"
    "skaterxl_maps": [("Folder…", "folder", "")],
    "ps3_files": [("Folder…", "folder", "")],
}


# ==== gpu limit toggle ==== [dev] keys an older config.ini lacks: (key, value, comment lines, the [dev] keys to put it after,
# first found). Added the first time the file is shown, so Settings > Developer has the switch.
DEV_KEYS_ADDED = [("gpu_limit_on", "on", ("GPU limit (on / off): on = the game uses at most gpu_limit percent of the graphics card (the rest stays free for",
                                          "the PC); off = no limit, whatever gpu_limit says."),
                   ("startup_sequence", "pad_poll_hz", "input_delay_ms", "debug_camera", "online_speed_percent"))]
# ==== verbose log ==== (user 2026-12-20: "add verbose logging option in the settings", "move verbose out the dev tab") the game's
# own keys an older config.ini lacks, outside [dev]: (key, value, comment lines, the keys to put it after, first found). The switch
# is on Settings > Game before the game has run once (the game writes the key itself at its first start).
GAME_KEYS_ADDED = [("verbose_log", "off", ("Verbose logging (on / off): on = more in gamedata\\last_run.log for a bug report: every shader as it compiles, the",
                                           "frame times and the memory. Turn it on, play until the problem shows, then send the log."),
                    ("fullscreen", "vsync", "fps_counter", "max_fps")),
                   # ==== vulkan 1.2 ==== (user 2026-12-22: "have it as a render option default vk 1.3 but have it so yk older pcs can play it")
                   ("vulkan", "auto", ("Vulkan version: auto = 1.3 on a graphics card that has it and 1.2 on an older one, vulkan_1_3 = ask for 1.3 (a card without",
                                       "it still gets 1.2), vulkan_1_2 = the way older cards are drawn, on any card. Leave it on auto unless the game does not start",
                                       "or picks the wrong card."),
                    ("verbose_log", "fullscreen", "vsync", "max_fps")),
                   # the words beside the FPS counter, each after the one before it
                   ("show_low_fps", "off", ("1% low (on / off): the frame rate of the slowest frames of the last ten seconds (stutters), beside the FPS counter.",
                                           "Also in Game Settings > Video Settings."), ("fps_counter", "vulkan")),
                   ("show_gpu", "off", ("GPU usage (on / off): how busy the game keeps the graphics card, beside the FPS counter.",
                                       "Also in Game Settings > Video Settings."), ("show_low_fps",)),
                   ("show_cpu", "off", ("CPU usage (on / off): how busy the PC's processor is, beside the FPS counter.",
                                       "Also in Game Settings > Video Settings."), ("show_gpu",)),
                   ("show_ping", "off", ("Ping (on / off): how long the server takes to answer while you are online, beside the FPS counter.",
                                       "Also in Game Settings > Video Settings."), ("show_cpu",)),
                   ("show_packet_loss", "off", ("Packet loss (on / off): how much of the server's data gets lost on the way while you are online, beside the FPS counter.",
                                       "Also in Game Settings > Video Settings."), ("show_ping",)),
                   ("hotkeys", "", ("Hotkeys: the keyboard keys and controller buttons you changed, as action:key with a space between two (chat:Y",
                                    "pad_restart:RB+X). Empty = the game's own. The launcher sets them in Settings > Game > Hotkeys."),
                    ("spectate_notice", "verbose_log", "fullscreen", "vsync", "max_fps")),
                   # ==== item limits ==== (user 2026-12-30: "up the limit to 30mb and like 200k tris and make it so the user can modify that in the launcher")
                   ("online_custom_item_mb", "30", ("Largest custom item (1 to 30): in MB, the most your game loads of another player's custom item or full character online.",
                                                    "You see the game's own item (or the default skater) in place of a bigger one. Your own items are not limited by this."),
                    ("online_replay_editor", "spectate_notice", "online_speed", "max_fps")),
                   ("online_custom_mesh_triangles", "200000", ("Most triangles in a custom item (1000 to 200000): the same for the mesh of another player's custom item or full",
                                                               "character. Lower it if other players' skaters slow your game down."),
                    ("online_custom_item_mb",))]
NUMBER_WIDTH, CHOICE_WIDTH, TEXT_WIDTH, PICK_WIDTH = 120, 180, 296, 78  # one width a kind: the controls make one column
# ==== categories ==== what the player looks for, not where the file has it: name -> config.ini keys, in the order shown. A key that is
# in none of them (a newer game's) is in OTHER, or in the category its section belongs to.
OTHER = "Other"
CATEGORIES = (
    ("Display", ("fullscreen", "resolution", "resolution_scale", "exposure_ev", "colour_grade", "classic_effects", "motion_blur", "msaa", "fov_percent", "hdr", "hdr_white", "hdr_peak", "hdr_hud")),
    ("Performance", ("max_fps", "vsync", "background_fps", "gpu_limit", "performance_mode", "fps_counter",
                     "show_low_fps", "show_gpu", "show_cpu", "show_ping", "show_packet_loss", "shader_notice", "vulkan")),
    ("Skating", ("online_speed", "online_physics", "clean_landings", "score_multiplier", "v10_bounce_pop", "no_board_magnetism", "instant_marker_teleport", "no_far_cam", "world_dmos",
                 "no_invisible_walls", "skate_out_of_bounds", "skate_barrier_break")),
    ("Online", ("online_name", "online_server", "online_challenge", "online_free_roam", "online_replay_editor", "online_custom_item_mb", "online_custom_mesh_triangles",
                "spectate_notice", "discord_status")),
    ("Controllers", ("button_prompts", "controller_profile", "ps3_files", "pad_trace")),
    ("Hotkeys", ("hotkeys",)),
    ("Maps and games", ("skate2_data", "skate1_data", "skate_it_data", "cosmetics_sources", "blender", "skaterxl_maps")),
    (OTHER, ("safe_mode", "replay_editor", "verbose_log")),
)
SECTION_CATEGORY = {"controls": "Controllers", "maps": "Maps and games"}
CHOICE_NAMES = {"vulkan_1_3": "Vulkan 1.3", "vulkan_1_2": "Vulkan 1.2", "auto": "Auto", "on": "On", "off": "Off", "2": "2x", "4": "4x", "8": "8x",
                "xbox": "Xbox", "playstation": "PlayStation", "normal": "Normal", "advanced": "Advanced", "retail": "Retail", "strict": "Strict"}
# Keys whose comment names its words in a way backend/game_settings.py does not read as a choice (msaa = off is taken for a switch, which
# would write "on"): all the game takes for them (tools/deck_viewer/playtest_config.hpp).
FIXED_CHOICES = {"msaa": ["off", "2", "4", "8"], "clean_landings": ["retail", "strict"], "replay_editor": ["normal", "advanced"]}
SUFFIXES = {"max_fps": " fps", "background_fps": " fps", "gpu_limit": " %", "resolution_scale": " %", "fov_percent": " %", "hdr_hud": " %",
            "hdr_white": " nits", "hdr_peak": " nits", "online_custom_item_mb": " MB"}
# A key whose own comment starts after the one of a setting the game no longer has (config.ini kept the words, not the key): where it starts.
OWN_WORDS = {"fov_percent": "Field of view"}


# Keys of older builds' config.ini that have no switch any more: every game goes online when the player picks something online.
# road_camera is a config.ini-only setting (user, 2026-12-12: "expose it as a option only in the config ini"): no switch here.
HIDDEN_KEYS = {"online", "road_camera"}

# Names for keys whose comment does not start with one ("Frame-rate cap (frames per second). 0 = ..."): else the key as words.
TITLES = {"max_fps": "Frame-rate cap", "fps_counter": "FPS counter", "exposure_ev": "Brightness", "ps3_files": "PS3 game files",
          "skate_barrier_break": "S.K.A.T.E. barrier break", "skate_out_of_bounds": "Skate out of bounds",
          "no_invisible_walls": "No invisible walls", "no_board_magnetism": "No board magnetism", "no_far_cam": "No far cam",
          "online_free_roam": "Online free roam", "resolution": "Resolution", "background_fps": "Background frame-rate cap",
          "performance_mode": "Performance mode", "gpu_limit_on": "Use GPU limit"}
TEXTS = {"fps_counter": "Shows the frames per second on screen while you play."}  # where config.ini has no comment


def _without_title(text: str, title: str) -> str:
    """'Frame-rate cap (frames per second). 0 = uncapped.' under the name 'Frame-rate cap' -> '0 = uncapped.'"""
    if not text.casefold().startswith(title.casefold()):
        return text
    rest = re.sub(r"^\s*\([^)]{0,40}\)", "", text[len(title):]).lstrip(" .:,;")
    return rest or text


def _title_and_text(setting: Setting) -> tuple[str, str]:
    """'Online speed (on / off): the game runs ...' -> ('Online speed', 'The game runs ...')."""
    d = setting.description
    m = re.match(r"^((?:[^:(.]|\.(?=\S)){2,48}?)\s*(?:\([^)]{0,40}\))?\s*:\s+(.*)$", d)
    title, text = (m.group(1).strip(), m.group(2).strip()) if m else (TITLES.get(setting.key, setting.label), d)
    text = _without_title(text, title)
    return TITLES.get(setting.key, title), text[:1].upper() + text[1:]


def _own_words(setting: Setting) -> Setting:
    """`setting` read from its own words only (OWN_WORDS)."""
    start = OWN_WORDS.get(setting.key, "")
    if start and setting.description.find(start) > 0:
        setting.description = setting.description[setting.description.find(start):]
        setting.kind, setting.choices, setting.minimum, setting.maximum, setting.decimals = _kind(setting.value, setting.description)
    return setting


def _set_value(bar, value: int) -> None:
    try:
        bar.setValue(value)
    except RuntimeError:  # the panel was closed in the meantime
        pass


def _shown(setting: Setting) -> bool:
    """Not the keys that have no switch any more, nor the [mods] switches (the Mods page's built-in cards)."""
    return setting.key not in HIDDEN_KEYS and not (setting.section.lower() == "mods" and setting.kind == "switch")


def _number(value: float, decimals: int) -> str:
    """0.50 -> '0.5', 1.00 -> '1' (as the game writes its numbers)."""
    text = f"{value:.{decimals}f}"
    return text.rstrip("0").rstrip(".") if "." in text else text


class HotkeyButton(QPushButton):
    """One hotkey: it shows the key; a click waits for the new one. Esc, or going somewhere else, keeps the old."""
    picked = pyqtSignal(object)  # the Windows virtual key pressed
    waiting = False

    def __init__(self):
        super().__init__()
        self.setFixedWidth(NUMBER_WIDTH)
        self.clicked.connect(self._wait)

    def show_key(self, key: str) -> None:
        self.key, self.waiting = key, False
        self.setText(key)

    def _wait(self) -> None:
        self.waiting = True
        self.setText("Press a key…")
        self.setFocus()

    def event(self, event: QEvent) -> bool:  # (not keyPressEvent: Tab never gets that far)
        if self.waiting and event.type() == QEvent.KeyPress:
            self._key_pressed(event)
            return True
        if self.waiting and event.type() == QEvent.FocusOut:
            self.show_key(self.key)
        return super().event(event)

    def _key_pressed(self, event: QEvent) -> None:
        self.show_key(self.key)
        if event.key() != Qt.Key_Escape:
            self.picked.emit(event.nativeVirtualKey())


class PadHotkeyButton(HotkeyButton):
    """A controller hotkey: a click reads the pads until the buttons held together are let go. `picked` has their names ([]: none in 5 s)."""

    def __init__(self, input_configs: Path):
        super().__init__()
        self.setFixedWidth(CHOICE_WIDTH)
        self._input_configs = input_configs
        self._devices = DeviceManager()
        self.destroyed.connect(self._devices.stop)  # (config.ini read again while it waits)
        self._clock = QElapsedTimer()
        self._timer = QTimer(self)
        self._timer.setInterval(16)
        self._timer.timeout.connect(self._read)

    def show_key(self, key: str) -> None:
        super().show_key(key)
        self._timer.stop()
        self._devices.stop()

    def _wait(self) -> None:
        super()._wait()
        self._devices.start()
        self._players = [Editor(self._devices, self._input_configs) for _ in range(GAME_SLOTS)]  # the game's pads, with the Controllers page's layout
        for slot, player in enumerate(self._players):
            player.set_player(slot)
        self._capture = BindingCapture("", False)
        self._clock.start()
        self._timer.start()
        self._read()

    def _read(self) -> None:
        seconds = self._clock.restart() / 1000
        for player in self._players:
            player.update(seconds)
        step = self._capture.update([b for player in self._players for b in hotkeys.held(player.live.game)], seconds)
        self.setText(f"Hold the buttons… {max(1, math.ceil(self._capture.remaining))}")
        if step != BindingCapture.WAITING:
            self.show_key(self.key)
            self.picked.emit(self._capture.held)

    def _key_pressed(self, event: QEvent) -> None:  # (another key can be a button: a keyboard set up as a controller)
        if event.key() == Qt.Key_Escape:
            self.show_key(self.key)


class GameSettingsPanel(QWidget):
    browsed = pyqtSignal()  # a category was clicked: the page's search gives way

    def __init__(self, parent: QWidget | None = None, developer: bool = False):
        super().__init__(parent)
        self.settings: GameSettings | None = None
        self.path: Path | None = None
        self.developer = developer  # True: only the [dev] testing settings (Settings > Developer); False: all the others
        self.search = ""  # ==== settings search ==== the Settings page's query, applied again to each rebuild
        outer = QVBoxLayout(self)
        outer.setContentsMargins(0, 0, 0, 0)
        outer.setSpacing(10)
        self.note = QLabel()
        self.note.setObjectName("gameSettingsNote")
        self.note.setWordWrap(True)
        self.note.setSizePolicy(QSizePolicy.Ignored, QSizePolicy.Preferred)
        outer.addWidget(self.note)
        columns = QHBoxLayout()
        columns.setSpacing(16)
        side = QVBoxLayout()
        side.setSpacing(12)
        self.categories = QListWidget()
        self.categories.setObjectName("settingsCategories")
        self.categories.setFixedWidth(172)
        self.categories.setFocusPolicy(Qt.TabFocus)  # (its ring is for the keyboard: settings.qss)
        self.categories.setHorizontalScrollBarPolicy(Qt.ScrollBarAlwaysOff)
        self.categories.currentTextChanged.connect(self._pick_category)
        self.categories.itemClicked.connect(lambda _item: self.browsed.emit())
        self.category = CATEGORIES[0][0]
        self._groups: list[tuple[str, list[QWidget]]] = []
        side.addWidget(self.categories, 1)
        self.setup_button = QPushButton("Game files and setup…")
        self.setup_button.setObjectName("gameFilesButton")
        self.setup_button.setToolTip("Pick the disc images of Skate 3, Skate 2, Skate 1 and Skate It, Title Update 3 and DLC, and set your online name.")
        self.setup_button.clicked.connect(self.open_setup)
        self.setup_button.setVisible(not developer)
        side.addWidget(self.setup_button)
        side.addStretch(0)  # (no categories yet: the button stays at the top)
        columns.addLayout(side)
        self.scroll = GutterScrollArea()
        self.scroll.setObjectName("settingsScroll")
        self.scroll.setWidgetResizable(True)
        self.scroll.setFrameShape(QScrollArea.NoFrame)
        columns.addWidget(self.scroll, 1)
        outer.addLayout(columns, 1)
        self.watcher = QFileSystemWatcher(self)
        self._reload_timer = QTimer(self)  # the panel's own: it goes with the panel (no reload of a closed one)
        self._reload_timer.setSingleShot(True)
        self._reload_timer.setInterval(150)
        self._reload_timer.timeout.connect(self._reload_if_changed)
        self.watcher.fileChanged.connect(self._reload_timer.start)  # no lambda: told late, after the panel is gone, it crashed the launcher
        self._own_write = False

    def open_setup(self) -> None:
        """The Game files and setup window for this config.ini's game folder; the panel reloads when it closes."""
        if self.path is None:
            return
        from backend.game_files import GameFileError
        from gui.first_launch import FirstLaunchDialog
        window = self.window()
        services = getattr(window, "services", None)
        if services is None:
            return
        try:
            FirstLaunchDialog(services, self.path.parent.parent if self.path.parent.name.lower() == "gamedata" else self.path.parent,
                              self).exec_()
        except GameFileError as exc:
            self.note.setText(str(exc))
            return
        self._reload()

    def set_file(self, path: Path | None) -> None:
        path = Path(path) if path else None
        if path == self.path and self.settings is not None:
            return
        if self.watcher.files():
            self.watcher.removePaths(self.watcher.files())
        self.path = path
        self._reload()

    def _reload(self) -> None:
        self.settings = None
        if self.path is not None and self.path.is_file():
            try:
                self.settings = GameSettings(self.path).load()
                self._add_missing_dev_keys()
                self.watcher.addPath(str(self.path))
            except OSError as exc:
                self.note.setText(f"Cannot read {self.path}: {exc}")
        self._build()

    def _add_missing_dev_keys(self) -> None:
        """An older config.ini: the [dev] keys this build added (DEV_KEYS_ADDED), under their [dev] neighbour, and the game's own
        (GAME_KEYS_ADDED), under a neighbour above the first section; saved at once."""
        if self.settings is None:
            return
        added = False
        for key, value, comment, anchors in DEV_KEYS_ADDED:
            if self.settings.find("dev", key) is not None:
                continue
            for anchor in anchors:
                if self.settings.find("dev", anchor) is not None and self.settings.add_after(anchor, key, value, comment):
                    added = True
                    break
        top = self.settings.sections[0].name  # (the file's keys above its first [section])
        for key, value, comment, anchors in GAME_KEYS_ADDED:
            if any(s.key == key for section in self.settings.sections for s in section.settings):
                continue  # (anywhere in the file: never a second line of it)
            for anchor in anchors:
                if self.settings.find(top, anchor) is not None and self.settings.add_after(anchor, key, value, comment):
                    added = True
                    break
        if added:
            try:
                self._own_write = bool(self.watcher.files())  # (not watched yet, as at first: this save is never told, the game's next one is)
                self.settings.save()
            except OSError as exc:
                self._own_write = False
                self.note.setText(f"Cannot write {self.path}: {exc}")

    def _reload_if_changed(self) -> None:
        if self._own_write:
            self._own_write = False
            if self.path and str(self.path) not in self.watcher.files() and self.path.is_file():
                self.watcher.addPath(str(self.path))  # replaced on save: watch the new file
            return
        self._reload()

    def _sections(self) -> list[tuple[str, str, list[Setting]]]:
        """What this panel shows: (title, a line about it, its settings) for each category; Developer: for each [dev] section."""
        if self.settings is None:
            return []
        sections = [(section, [s for s in section.settings if _shown(s)]) for section in self.settings.sections if section.developer == self.developer]
        if self.developer:
            return [(section.title, "", settings) for section, settings in sections if settings]
        place = {key: (name, at) for name, keys in CATEGORIES for at, key in enumerate(keys)}
        found: dict[str, list] = {name: [] for name, _ in CATEGORIES}
        about = {}
        for section, settings in sections:
            home = SECTION_CATEGORY.get(section.name.lower(), OTHER)
            for s in map(_own_words, settings):
                name, at = place.get(s.key, (home, 1000))
                found.setdefault(name, []).append((at, s))
            if settings and section.name and home != OTHER:
                text = _without_title(section.description, section.title)
                if settings[0].description: about[home] = text
                else: self._borrowed[settings[0].key] = text  # the section's words are about its first key (blender)
        return [(name, about.get(name, ""), [s for _, s in sorted(rows, key=lambda row: row[0])]) for name, rows in found.items() if rows]

    def _pick_category(self, name: str) -> None:
        if name:
            self.category = name
            self.scroll.verticalScrollBar().setValue(0)
            self.show_category()

    def show_category(self) -> None:
        """Only the category picked in the list; while the page is searched, whatever matches in any (its title over it)."""
        names = [name for name, _ in self._groups]
        if self.category not in names and names:
            self.category = names[0]
        browsing = not self.search.strip()
        self.categories.blockSignals(True)
        self.categories.setCurrentRow(names.index(self.category) if browsing and names else -1)
        self.categories.blockSignals(False)
        if not browsing or self.developer:
            return
        for name, widgets in self._groups:
            for w in widgets:
                w.setVisible(name == self.category and w.objectName() != "settingsSectionTitle")

    def _build(self) -> None:
        scrolled = self.scroll.verticalScrollBar().value()
        body = QWidget()
        body.setObjectName("settingsBody")
        layout = QVBoxLayout(body)
        layout.setContentsMargins(0, 0, 6, 8)
        layout.setSpacing(8)
        self._groups, self._borrowed = [], {}
        self._hotkey_buttons: dict[str, HotkeyButton] = {}
        self._texts: list[tuple[ShortText, str]] = []  # what the rows say, as config.ini has it (it names the game's own keys)
        if self.settings is None:
            self.note.setText("Choose skate 3.exe in Settings > Launch first." if self.path is None else
                              f"No config.ini at {self.path} yet: start the game once to make it.")
        else:
            self.note.setText("Testing settings: they can change or go away between builds." if self.developer else
                              "Changes are saved as you make them. The game reads them when it starts.")
            self.note.setToolTip(str(self.path))
            for title, about, settings in self._sections():
                widgets = [section_title(title), *([ShortText(about)] if about else []), SettingsCard()]
                for w in widgets:
                    layout.addWidget(w)
                for setting in settings:
                    if setting.key == "hotkeys":
                        self._add_hotkeys(widgets[-1], setting)
                        continue
                    name, text = _title_and_text(setting)
                    text = text or TEXTS.get(setting.key) or self._borrowed.get(setting.key, "")
                    row = widgets[-1].add_row(setting_row(name, text, self._editor(setting), tooltip=setting.key))
                    if text:
                        self._texts.append((row.findChild(ShortText), text))
                self._groups.append((title, widgets))
            self._show_hotkeys()
        self.categories.blockSignals(True)
        self.categories.clear()
        self.categories.addItems([name for name, _ in self._groups])
        self.categories.blockSignals(False)
        self.categories.setVisible(not self.developer and bool(self._groups))
        self.setup_button.setVisible(not self.developer and self.path is not None)
        layout.addStretch(1)
        self.scroll.setWidget(body)
        if self.search:
            filter_setting_rows(body, self.search)
        self.show_category()
        bar = self.scroll.verticalScrollBar()
        QTimer.singleShot(0, lambda: _set_value(bar, scrolled))  # a reload keeps the place (once the new body is laid out)

    # ==== hotkeys ==== (user, 2026-12-28: "add a way to customize hotkeys in settings in the launcher") config.ini's one line, a row a key;
    # ==== controller hotkeys ==== (user, 2026-12-29: "add the controller binds too like debug cam and fast restart for party play")
    def _add_hotkeys(self, card: SettingsCard, setting: Setting) -> None:
        gamedata = self.path.parent if self.path.parent.name.lower() == "gamedata" else self.path.parent / "gamedata"
        for h in hotkeys.HOTKEYS + hotkeys.PAD_HOTKEYS:
            button = self._hotkey_buttons[h.id] = PadHotkeyButton(gamedata / "input_configs") if h.id in hotkeys.PADS else HotkeyButton()
            button.picked.connect(lambda pressed, h=h: self._pick_hotkey(setting, h, pressed))
            card.add_row(setting_row(h.title, h.text, button, tooltip=setting.key))
        reset = QPushButton("Reset")
        reset.setObjectName("resetHotkeys")
        reset.setFixedWidth(NUMBER_WIDTH)
        reset.clicked.connect(lambda: self._save_hotkeys(setting, hotkeys.DEFAULTS, "All hotkeys are back to the game's own."))
        card.add_row(setting_row("Default hotkeys", "Puts everything above back.", reset, tooltip=setting.key))

    def _pick_hotkey(self, setting: Setting, hotkey: hotkeys.Hotkey, pressed: int | list[str]) -> None:
        keys = hotkeys.read(setting.value)
        try:
            keys[hotkey.id] = (hotkeys.pick_buttons if hotkey.id in hotkeys.PADS else hotkeys.pick)(keys, hotkey.id, pressed)
        except ValueError as exc:
            self.note.setText(f"Not changed. {exc}")
            return
        self._save_hotkeys(setting, keys, f"{hotkey.title} saved: {hotkeys.label(hotkey.id, keys[hotkey.id])}.")

    def _save_hotkeys(self, setting: Setting, keys: dict[str, str], said: str) -> None:
        self.note.setText(said)  # (the key it had already: nothing to write)
        self._write(setting, hotkeys.write(keys), said)
        self._show_hotkeys()

    def _show_hotkeys(self) -> None:
        """The player's keys on the buttons, and in the rows whose text names one."""
        keys = hotkeys.of_config(self.settings)
        for action, button in self._hotkey_buttons.items():
            button.show_key(hotkeys.label(action, keys[action]))
        for label, text in self._texts:
            label.setText(hotkeys.in_text(text, keys))

    def _editor(self, s: Setting) -> QWidget:
        if s.kind == "switch" and s.key not in FIXED_CHOICES:
            w = ToggleSwitch(s.value.lower() == "on")
            w.setObjectName(f"switch_{s.key}")
            w.toggled.connect(lambda on, s=s: self._write(s, "on" if on else "off"))
            return w
        if s.kind == "choice" or s.key in FIXED_CHOICES:
            w = QComboBox()
            choices = FIXED_CHOICES.get(s.key, s.choices)
            for choice in choices if s.value in choices else [*choices, s.value]:  # (another word in the file stays until one is picked)
                w.addItem(CHOICE_NAMES.get(choice, choice), choice)
            w.setCurrentIndex(max(0, w.findData(s.value)))
            w.setFixedWidth(CHOICE_WIDTH)
            w.currentIndexChanged.connect(lambda _i, w=w, s=s: self._write(s, w.currentData()))
            return w
        if s.kind == "number":
            negative = s.value.startswith("-")
            lo = s.minimum if s.minimum is not None else (-1000000.0 if negative else 0.0)
            hi = s.maximum if s.maximum is not None else 1000000.0
            if s.decimals:
                w = QDoubleSpinBox()
                w.setDecimals(s.decimals)
                w.setSingleStep(0.25 if s.decimals >= 2 else 0.1)
            else:
                w = QSpinBox()
                lo, hi = int(lo), int(hi)
                if s.maximum is None and s.key.endswith("_fps"): hi = max(1000, int(float(s.value)))
                w.setSingleStep({"hdr_peak": 50, "hdr_white": 10, "online_custom_mesh_triangles": 10000}.get(s.key, 1))
            w.setSuffix(SUFFIXES.get(s.key, ""))
            w.setRange(lo, hi)
            w.setValue(float(s.value) if s.decimals else int(float(s.value)))
            w.setFixedWidth(NUMBER_WIDTH)
            w.setKeyboardTracking(False)
            if s.decimals:
                w.valueChanged.connect(lambda v, s=s: self._write(s, _number(v, s.decimals)))
            else:
                w.valueChanged.connect(lambda v, s=s: self._write(s, str(v)))
            return w
        w = QLineEdit(s.value)
        w.setPlaceholderText("Empty")
        w.setToolTip(s.value); w.textChanged.connect(w.setToolTip)  # a path is longer than its box
        if s.key == "online_name":
            w.setValidator(QRegularExpressionValidator(QRegularExpression("[A-Za-z0-9 _'-]{0,16}"), w))
        w.editingFinished.connect(lambda w=w, s=s: self._typed(w, s))
        row = QWidget()
        line = QHBoxLayout(row)
        line.setContentsMargins(0, 0, 0, 0)
        line.setSpacing(8)
        line.addWidget(w, 1)
        for text, kind, file_filter in PATH_PICKERS.get(s.key, []):
            button = QPushButton(text)
            button.setObjectName(f"pick_{s.key}_{kind}")
            button.setFixedWidth(PICK_WIDTH)
            button.clicked.connect(lambda _=False, w=w, s=s, kind=kind, file_filter=file_filter: self._pick(w, s, kind, file_filter))
            line.addWidget(button)
        row.setFixedWidth(TEXT_WIDTH)
        return row

    def _typed(self, edit: QLineEdit, setting: Setting) -> None:
        value = edit.text().strip()
        if setting.key == "resolution" and not re.fullmatch(r"native|\d+x\d+", value):
            edit.setText(setting.value)
            self.note.setText("The resolution is native, or a width and a height such as 1920x1080.")
            return
        self._write(setting, value)

    def _pick(self, edit: QLineEdit, setting: Setting, kind: str, file_filter: str) -> None:
        start, title = edit.text().strip() or str(self.path.parent if self.path else Path.home()), _title_and_text(setting)[0]
        if kind == "folder":
            chosen = QFileDialog.getExistingDirectory(self, title, start)
        else:
            chosen, _ = QFileDialog.getOpenFileName(self, title, start, file_filter)
        if chosen:
            chosen = str(Path(chosen))
            edit.setText(chosen)
            self._write(setting, chosen)

    def _write(self, setting: Setting, value: str, said: str = "") -> None:
        if self.settings is None or setting.value == value:
            return
        try:
            # the file as it is now: the other panel (Game / Developer), the Mods page or the game may have changed it since
            fresh = GameSettings(self.settings.path).load()
            fresh.set(setting.section, setting.key, value)
            setting.value = value
            self.settings = fresh
            self._own_write = True
            fresh.save()
            shown = CHOICE_NAMES.get(value, value) if setting.kind in ("choice", "switch") or setting.key in FIXED_CHOICES else value + SUFFIXES.get(setting.key, "")
            self.note.setText((said or f"{_title_and_text(setting)[0]} saved: {shown or 'empty'}.") + " The game reads it when it starts.")
        except OSError as exc:
            self._own_write = False
            self.note.setText(f"Could not save {self.path}: {exc}")
