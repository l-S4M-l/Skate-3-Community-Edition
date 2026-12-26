"""The "Set up Skate 3 Community Edition" window: pick the game files the game needs (backend/game_files.py) and set the few
settings most players want (online name, Discord status, online speed). Opens on the first start, whenever Skate 3's disc image
or Title Update 3 is missing, and from Settings > Game > "Game files and setup…".
"""
from __future__ import annotations

from pathlib import Path

from PyQt5.QtCore import Qt
from PyQt5.QtGui import QResizeEvent
from PyQt5.QtWidgets import (QApplication, QDialog, QFileDialog, QHBoxLayout, QLabel, QLineEdit, QPushButton, QSizePolicy,
                             QVBoxLayout, QWidget)

from backend.game_files import FileItem, GameFileError, GameFiles, find_setting, set_option, valid_online_name
from backend.game_settings import GameSettings
from backend.services import Services
from .widgets import GutterScrollArea, SettingsCard, StatusLine, ToggleSwitch, section_title, setting_row

# action -> (dialog title, kind, file filter): how each pick opens the file chooser
CHOOSERS: dict[str, tuple[str, str, str]] = {
    "skate3_iso": ("Choose your Skate 3 disc image", "file", "Disc image (*.iso);;All files (*)"),
    "skate3_tu": ("Choose Title Update 3 (TU_12K2276_000000C000000.00000000000O3 or default.xexp)", "file", "All files (*)"),
    "skate3_dlc": ("Choose Skate 3 DLC packages", "files", "All files (*)"),
    "skate2_iso": ("Choose your Skate 2 disc image", "file", "Disc image (*.iso);;All files (*)"),
    "skate2_folder": ("Choose the folder holding Skate 2's data folder", "folder", ""),
    "skate2_dlc": ("Choose Skate 2 DLC packages", "files", "All files (*)"),
    "skate1_iso": ("Choose your Skate 1 disc image", "file", "Disc image (*.iso);;All files (*)"),
    "skate1_folder": ("Choose the folder holding Skate 1's data folder", "folder", ""),
    "skate_it_iso": ("Choose your decrypted Skate It disc image", "file", "Disc image (*.iso);;All files (*)"),
    "skate_it_folder": ("Choose the folder Dolphin's Extract Entire Disc wrote for Skate It", "folder", ""),
}
STATUS_TEXT = {"ok": "Found", "missing": "Missing", "optional": "Optional", "soon": "Coming soon"}
PICKS_WIDTH, PICK_GAP = 216, 8  # every row's buttons fill the same block: two halves, or one whole


class _Elided(QLabel):
    """A path on one line, shortened in the middle to the width it has."""

    def __init__(self, text: str):
        super().__init__(text)
        self._full = text
        self.setMinimumWidth(1)
        self.setSizePolicy(QSizePolicy.Ignored, QSizePolicy.Preferred)

    def resizeEvent(self, event: QResizeEvent) -> None:  # noqa: N802 (Qt)
        super().resizeEvent(event)
        self.setText(self.fontMetrics().elidedText(self._full, Qt.ElideMiddle, self.width()))


class FirstLaunchDialog(QDialog):
    """Modal setup window for one game folder (the folder holding `skate 3.exe`)."""

    def __init__(self, services: Services, game_dir: Path, parent: QWidget | None = None):
        super().__init__(parent)
        self.services = services
        self.files = GameFiles(game_dir)
        self.setObjectName("firstLaunchDialog")
        self.setWindowTitle("Set up Skate 3 Community Edition")
        self.setModal(True)
        screen = QApplication.primaryScreen().availableGeometry()
        self.resize(min(860, screen.width()), min(800, screen.height() - 48))  # (1366x768: the games list scrolls)
        stylesheet = services.paths.resources / "assets" / "styles" / "wizard.qss"
        if stylesheet.exists():
            self.setStyleSheet(stylesheet.read_text(encoding="utf-8"))
        outer = QVBoxLayout(self)
        outer.setContentsMargins(26, 20, 26, 20)
        outer.setSpacing(10)
        title = QLabel("Set up Skate 3 Community Edition")
        title.setObjectName("firstLaunchTitle")
        outer.addWidget(title)
        hint = QLabel("Pick the game files once; the game reads your disc images where they are and links the other files into "
                      "its gamedata folder. Everything here can be changed later in Settings > Game.")
        hint.setObjectName("firstLaunchHint")
        hint.setWordWrap(True)
        hint.setMinimumHeight(38)  # its two lines: the least height Qt works out for wrapped text counts one, and squashes the name box
        outer.addWidget(hint)
        outer.addSpacing(4)
        outer.addWidget(section_title("Your games"))
        self.games_scroll = GutterScrollArea()
        self.games_scroll.setObjectName("gamesList")
        self.games_scroll.setWidgetResizable(True)
        self.games_scroll.setHorizontalScrollBarPolicy(Qt.ScrollBarAlwaysOff)
        self.games_scroll.setMinimumHeight(96)  # (1366x768 at 125 % leaves some 545 px)
        outer.addWidget(self.games_scroll, 1)
        self.message = StatusLine()
        self.message.setObjectName("firstLaunchHint")
        outer.addWidget(self.message)
        outer.addSpacing(4)
        outer.addWidget(section_title("Settings"))
        outer.addWidget(self._settings_box())
        self.error = StatusLine()
        self.error.setObjectName("firstLaunchError")
        outer.addWidget(self.error)
        outer.addSpacing(4)
        buttons = QHBoxLayout()
        buttons.setSpacing(10)
        buttons.addStretch(1)
        self.later_button = QPushButton("Later")
        self.later_button.setMinimumWidth(120)
        self.later_button.clicked.connect(self.reject)
        self.done_button = QPushButton("Done")
        self.done_button.setObjectName("primaryButton")
        self.done_button.setMinimumWidth(120)
        self.done_button.setDefault(True)
        self.done_button.clicked.connect(self.finish)
        buttons.addWidget(self.later_button)
        buttons.addWidget(self.done_button)
        outer.addLayout(buttons)
        self.refresh_rows()
        self._load_settings()

    # -- the games --
    def refresh_rows(self) -> None:
        scrolled = self.games_scroll.verticalScrollBar().value()
        card = SettingsCard()
        for item in self.files.items():
            card.add_row(self._game_row(item))
        card.rows.addStretch(1)  # (spare height goes under the last game, not between them)
        self.games_scroll.setWidget(card)
        self.games_scroll.verticalScrollBar().setValue(scrolled)

    def _game_row(self, item: FileItem) -> QWidget:
        """Its name over what was found, the status, the pick buttons."""
        row = QWidget()
        row.setObjectName("gameRow")
        line = QHBoxLayout(row)
        line.setContentsMargins(16, 6, 16, 6)
        line.setSpacing(14)
        words = QVBoxLayout()
        words.setSpacing(1)
        words.addStretch(1)
        name = QLabel(f"{item.game}: {item.label}")
        name.setObjectName("firstLaunchRowName")
        words.addWidget(name)
        if Path(item.detail).is_absolute():  # a path stays on one line; the whole of it on hover
            detail = _Elided(item.detail)
        else:
            detail = QLabel(item.detail)
            detail.setWordWrap(True)
            detail.setMinimumWidth(1)
        detail.setObjectName("firstLaunchHint")
        detail.setToolTip(item.detail)
        detail.setTextInteractionFlags(Qt.TextSelectableByMouse)
        words.addWidget(detail)
        words.addStretch(1)
        line.addLayout(words, 1)
        status = QLabel(STATUS_TEXT[item.status])
        status.setObjectName("statusBadge")
        status.setProperty("status", item.status)
        status.setAlignment(Qt.AlignCenter)
        status.setFixedSize(104, 26)
        line.addWidget(status)
        holder = QWidget()
        holder.setFixedWidth(PICKS_WIDTH)
        picks = QHBoxLayout(holder)
        picks.setContentsMargins(0, 0, 0, 0)
        picks.setSpacing(PICK_GAP)
        for text, action in item.picks:  # none for a game that is coming ("Coming soon" is its status)
            button = QPushButton(text.replace("...", "…"))
            button.setProperty("action", action)
            button.setFixedWidth((PICKS_WIDTH - PICK_GAP * (len(item.picks) - 1)) // len(item.picks))
            button.clicked.connect(lambda _=False, action=action: self.choose(action))
            picks.addWidget(button)
        line.addWidget(holder)
        return row

    def choose(self, action: str) -> None:
        title, kind, file_filter = CHOOSERS[action]
        start = str(self.files.data)
        if kind == "folder":
            chosen = [QFileDialog.getExistingDirectory(self, title, start)]
        elif kind == "files":
            chosen = QFileDialog.getOpenFileNames(self, title, start, file_filter)[0]
        else:
            chosen = [QFileDialog.getOpenFileName(self, title, start, file_filter)[0]]
        chosen = [Path(p) for p in chosen if p]
        if chosen:
            self.apply_pick(action, chosen)

    def apply_pick(self, action: str, paths: list[Path]) -> None:
        """Do a pick and show what happened (a rejected file says why)."""
        try:
            result = self.files.pick(action, paths)
        except (GameFileError, OSError) as exc:
            self.message.setText("")
            self.error.setText(str(exc))
            return
        self.error.setText("")
        text = result.message
        if result.skipped:
            text += " Skipped: " + "; ".join(f"{p.name} ({why})" for p, why in result.skipped)
        self.message.setText(text)
        self.refresh_rows()
        if action in ("skate2_iso", "skate2_folder", "skate1_iso", "skate1_folder", "skate_it_iso", "skate_it_folder"):
            # skate2_data / skate1_data / skate_it_data was written to config.ini: read it again (Done writes this copy back), keeping what was typed here
            typed = (self.name_edit.text(), self.discord_check.isChecked(), self.speed_check.isChecked())
            self._load_settings()
            self.name_edit.setText(typed[0]); self.discord_check.setChecked(typed[1]); self.speed_check.setChecked(typed[2])

    # -- the settings --
    def _settings_box(self) -> QWidget:
        box = SettingsCard()
        self.name_edit = QLineEdit()
        self.name_edit.setObjectName("onlineNameEdit")
        self.name_edit.setMaxLength(32)
        self.name_edit.setPlaceholderText("Skater")
        self.name_edit.setFixedWidth(260)
        self.discord_check = ToggleSwitch()
        self.discord_check.setObjectName("discordCheck")
        self.speed_check = ToggleSwitch()
        self.speed_check.setObjectName("onlineSpeedCheck")
        self.settings_note = StatusLine()
        self.settings_note.setObjectName("firstLaunchHint")
        self.settings_note.setWordWrap(False)  # one short line; a wrapping label here lets the window squash the name box
        self.settings_note.setContentsMargins(16, 0, 16, 8)
        box.add_row(setting_row("Online name", "Up to 16 letters, digits, spaces, - _ or '. Empty means Skater.", self.name_edit))
        box.add_row(setting_row("Discord status", "Shows what you are playing on Discord.", self.discord_check))
        box.add_row(setting_row("Online speed", "The game runs a little faster, as online play does.", self.speed_check))
        box.rows.addWidget(self.settings_note)
        box.setSizePolicy(QSizePolicy.Preferred, QSizePolicy.Fixed)  # the games list gives and takes the spare height
        return box

    def _load_settings(self) -> None:
        self.settings: GameSettings | None = None
        path = self.files.config
        if path.is_file():
            try:
                self.settings = GameSettings(path).load()
            except OSError:
                self.settings = None
        have = self.settings is not None
        for widget in (self.name_edit, self.discord_check, self.speed_check):
            widget.setEnabled(have)
        self.settings_note.setText("" if have else "Start the game once to make its settings file.")
        if self.settings is None:
            return
        name = find_setting(self.settings, "online_name")
        self.name_edit.setText(name.value if name else "")
        self.name_edit.setEnabled(name is not None)
        for check, key in ((self.discord_check, "discord_status"), (self.speed_check, "online_speed")):
            setting = find_setting(self.settings, key)
            check.setEnabled(setting is not None)
            check.setChecked(bool(setting) and setting.value.lower() == "on")

    def save_settings(self) -> bool:
        """Write the three settings to config.ini; False (nothing saved) when the online name is not allowed."""
        if self.settings is None:
            return True
        name = self.name_edit.text().strip()
        if not valid_online_name(name):
            self.error.setText("The online name can have up to 16 letters, digits, spaces, - _ and '.")
            return False
        if self.name_edit.isEnabled():
            set_option(self.settings, "online_name", name)
        for check, key in ((self.discord_check, "discord_status"), (self.speed_check, "online_speed")):
            if check.isEnabled():
                set_option(self.settings, key, "on" if check.isChecked() else "off")
        try:
            self.settings.save()
        except OSError as exc:
            self.error.setText(f"Could not save {self.settings.path}: {exc}")
            return False
        return True

    def finish(self) -> None:
        """Done: save the settings, remember the setup was seen, close."""
        if not self.save_settings():
            return
        self.services.settings.set("first_launch_done", True)
        self.accept()


def needs_first_launch(services: Services) -> Path | None:
    """The game folder to set up when the window should open now (a game with a gamedata folder, setup not done or Skate 3's
    disc image / Title Update 3 missing), else None."""
    executable = services.settings.load()["game"]["executable"]
    if not executable:
        return None
    game_dir = Path(executable).parent
    try:
        files = GameFiles(game_dir)
    except GameFileError:
        return None
    return game_dir if not services.settings.load().get("first_launch_done") or not files.skate3_ready() else None
