"""==== crash report ==== "Skate 3 crashed": what happened, in words, and the whole report to read, copy or keep (backend/crash_report.py).
Set out as the set-up window is (gui/first_launch.py, wizard.qss), in the launcher's own frame. Nothing here sends anything: a report leaves
this PC only when the player copies or attaches it. Send Report is there, but not hooked to anything yet (`send`)."""
from __future__ import annotations

import ctypes
import logging
from pathlib import Path

from PyQt5.QtCore import QEvent, QTimer, QUrl, Qt
from PyQt5.QtGui import QDesktopServices, QMouseEvent, QShowEvent
from PyQt5.QtWidgets import QApplication, QDialog, QHBoxLayout, QLabel, QMessageBox, QPlainTextEdit, QPushButton, QVBoxLayout, QWidget

from backend.crash_report import Report, finish, folder_of, ours
from backend.services import Services
from .titlebar import TitleBar, resize_from_edge
from .widgets import SettingsCard, StatusLine, section_title, setting_row

PRIVATE = "Nothing was sent. Player names, chat and folders are taken out of the report."


class CrashReportDialog(QDialog):
    def __init__(self, report: Report, style: str = "", parent: QWidget | None = None):
        super().__init__(parent)
        self.report = report
        self.setObjectName("crashReportDialog")
        self.setWindowTitle("Skate 3 crashed")
        self.setWindowFlags(Qt.FramelessWindowHint | Qt.Window)  # the launcher's own frame and title bar (main_window.py)
        self.setAttribute(Qt.WA_TranslucentBackground, True)
        screen = QApplication.primaryScreen().availableGeometry()
        self.resize(min(860, screen.width()), min(760, screen.height() - 48))
        if style: self.setStyleSheet(style)
        whole = QVBoxLayout(self)
        whole.setContentsMargins(0, 0, 0, 0)
        self.form = QWidget()
        self.form.setObjectName("crashReportForm")
        whole.addWidget(self.form)
        frame = QVBoxLayout(self.form)
        frame.setContentsMargins(1, 1, 1, 1)
        frame.setSpacing(0)
        self.titlebar = TitleBar(self, Path())
        if parent: self.titlebar.minimise.hide()  # (over the launcher, which waits for it: it would leave the launcher locked)
        frame.addWidget(self.titlebar)
        outer = QVBoxLayout()
        outer.setContentsMargins(26, 0, 26, 20)
        outer.setSpacing(10)
        frame.addLayout(outer, 1)
        title = QLabel("Skate 3 crashed")
        title.setObjectName("firstLaunchTitle")
        outer.addWidget(title)
        hint = QLabel(PRIVATE)
        hint.setObjectName("firstLaunchHint")
        hint.setWordWrap(True)
        outer.addWidget(hint)
        outer.addSpacing(4)
        outer.addWidget(section_title("What happened"))
        facts = report.facts
        mods = facts.get("Mods", "not known")
        card = SettingsCard()
        for name, value in (("What", report.what), ("Where", report.where),
                            ("When", facts.get("Time", "Not known").partition(" (")[0] + (f", after {facts['Running for']} of play" if "Running for" in facts else "")),
                            ("Mods", mods[:1].upper() + mods[1:]), ("Graphics card", report.graphics), ("Game build", facts.get("Build", "Not known"))):
            card.add_row(setting_row(name, value))
        outer.addWidget(card)
        outer.addSpacing(4)
        outer.addWidget(section_title("Full report"))
        self.text = QPlainTextEdit(report.text)
        self.text.setReadOnly(True)
        self.text.setLineWrapMode(QPlainTextEdit.NoWrap)
        outer.addWidget(self.text, 1)
        self.status = StatusLine()
        self.status.setObjectName("firstLaunchHint")
        outer.addWidget(self.status)
        self.folder_button = QPushButton("Open Folder")
        self.folder_button.clicked.connect(self.open_folder)
        self.close_button = QPushButton("Close")
        self.close_button.clicked.connect(self.reject)
        self.send_button = QPushButton("Send Report")
        self.send_button.clicked.connect(self.send)
        self.copy_button = QPushButton("Copy Report")
        self.copy_button.setObjectName("primaryButton")
        self.copy_button.setDefault(True)
        self.copy_button.clicked.connect(self.copy)
        self.copied = QTimer(self, singleShot=True, interval=1500)  # (the window's own: it goes with it)
        self.copied.timeout.connect(lambda: self.copy_button.setText("Copy Report"))
        buttons = QHBoxLayout()
        buttons.setSpacing(10)
        for button in (self.folder_button, self.close_button, self.send_button, self.copy_button): button.setMinimumWidth(120)
        buttons.addWidget(self.folder_button); buttons.addStretch(1)
        buttons.addWidget(self.close_button); buttons.addWidget(self.send_button); buttons.addWidget(self.copy_button)
        outer.addLayout(buttons)

    def showEvent(self, event: QShowEvent) -> None:  # noqa: N802 (Qt)
        """In front of the other windows: Windows opens one behind them when a program in the background (the game's watcher) asked for it."""
        super().showEvent(event)
        if QApplication.platformName() != "windows": return
        for place in (-1, -2):  # over all others, then an ordinary window again, which stays where it is; not sized, moved or given the keyboard
            ctypes.windll.user32.SetWindowPos(ctypes.c_void_p(int(self.winId())), ctypes.c_void_p(place), 0, 0, 0, 0, 0x13)

    def changeEvent(self, event: QEvent) -> None:  # noqa: N802 (Qt)
        super().changeEvent(event)
        if event.type() == QEvent.WindowStateChange:  # square and edge to edge when maximised, as the launcher
            self.form.setProperty("square", self.isMaximized())
            self.form.style().unpolish(self.form); self.form.style().polish(self.form)

    def begin_edge_resize(self, global_pos) -> bool: return resize_from_edge(self, global_pos)  # (the title bar asks too)

    def mousePressEvent(self, event: QMouseEvent) -> None:  # noqa: N802 (Qt)
        if event.button() != Qt.LeftButton or not self.begin_edge_resize(event.globalPos()): super().mousePressEvent(event)

    def send(self) -> None:
        """Where reports go is not decided: until then this says so, and nothing leaves the PC."""
        self.status.setText("Sending is not set up yet.")

    def copy(self) -> None:
        QApplication.clipboard().setText(self.report.text)
        self.copy_button.setText("Copied"); self.copied.start()

    def open_folder(self) -> None:
        QDesktopServices.openUrl(QUrl.fromLocalFile(str(self.report.path.parent)))


def show_crash_report(services: Services, path: Path | str, parent: QWidget | None = None) -> bool:
    """The window for one report of this launcher's game (False: none came up); any other file is left alone."""
    path, log = Path(path), logging.getLogger("launcher.crash")
    games = {Path(services.settings.get("game.executable") or "."), services.paths.root / "skate 3.exe"}
    if not any(ours(path, folder_of(game)) for game in games):
        log.warning("Not one of this game's crash reports: %s", path); return False
    try: report = finish(path)
    except OSError as exc:
        log.warning("The crash report could not be read: %s", exc)
        if parent is None: QMessageBox.critical(None, "Skate 3 crashed", "Skate 3 crashed. Its report could not be read.")  # (the launcher has words of its own)
        return False
    sheet = services.paths.resources / "assets" / "styles" / "wizard.qss"  # the set-up window's own rules, on top of the application's
    CrashReportDialog(report, sheet.read_text(encoding="utf-8") if sheet.is_file() else "", parent).exec_()
    return True
