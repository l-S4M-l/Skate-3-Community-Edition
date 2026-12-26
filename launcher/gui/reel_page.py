"""The Reel page: the game's demos and saved replays (as skate.Reel > My Replays lists them), demos marked with the red recording dot;
one exported as a .s3demo, renamed, removed (to the Recycle Bin, after asking) or rendered to a video by the game, hidden.
backend/reel.py. Also the parts this page shares with Saved Skaters, Export Assets and CFSS Importer (assets/styles/pages/library.qss)."""
from __future__ import annotations

import datetime
from pathlib import Path
from typing import Callable

from PyQt5.QtCore import QFile, QProcess, QSize, Qt
from PyQt5.QtGui import QColor, QIcon, QImage, QPainter, QPixmap
from PyQt5.QtWidgets import (QAbstractItemView, QFileDialog, QFrame, QHBoxLayout, QHeaderView, QInputDialog, QLabel, QLineEdit, QMessageBox,
                             QProgressBar, QPushButton, QTreeWidget, QTreeWidgetItem, QVBoxLayout, QWidget)

from backend import reel
from backend.errors import LauncherError
from .icons import DIM, INK, ORANGE, TEXT, icon, pixmap
from .widgets import start_hidden_game


THUMB = QSize(96, 54)  # the game's 320 x 180 picture, shrunk
NO_GAME = "Choose skate 3.exe in Settings > Launch first."
BAD = "#f8837d"
_NOTE_MARKS = {"working": ("refresh", ORANGE), "done": ("check", "#7ccf8b"), "warn": ("warn", "#f2b24c"), "bad": ("warn", BAD),
               "info": ("stop", DIM)}


def repolish(widget: QWidget) -> None:
    widget.style().unpolish(widget); widget.style().polish(widget)


def chosen(executable: str) -> bool:
    return bool(executable) and Path(executable).is_file()


def page_layout(page: QWidget, title: str, about: str = "") -> QVBoxLayout:
    layout = QVBoxLayout(page); layout.setContentsMargins(30, 26, 30, 26); layout.setSpacing(14)
    heading = QLabel(title); heading.setObjectName("pageTitle"); layout.addWidget(heading)
    if about: layout.addWidget(help_text(about))
    return layout


def column(layout: QVBoxLayout, widest: int) -> QVBoxLayout:
    """A column at the page's left that stops at `widest`, for a page that is a form rather than a list."""
    box = QWidget(); box.setMaximumWidth(widest)
    body = QVBoxLayout(box); body.setContentsMargins(0, 0, 0, 0); body.setSpacing(14)
    across = QHBoxLayout(); across.addWidget(box, 1); across.addStretch(0); layout.addLayout(across)
    return body


def help_text(text: str) -> QLabel:
    label = QLabel(text); label.setObjectName("libraryAbout"); label.setWordWrap(True)
    label.setFixedWidth(660)  # (what the smallest window has room for)
    return label


def button(text: str, mark: str, slot: Callable, kind: str = "") -> QPushButton:
    """A button with its icon; `kind`: "primary", "danger" or a quiet one."""
    made = QPushButton(text)
    if kind: made.setProperty(kind, True)
    made.setIcon(icon(mark, {"primary": INK, "danger": BAD}.get(kind, TEXT), size=16)); made.setIconSize(QSize(16, 16))
    made.clicked.connect(slot)
    return made


class Note(QLabel):
    """A page's status line, shown as a note that is working, done or failed. `box` goes in the layout (before the first text:
    a box without a parent would open as a window)."""

    def __init__(self):
        super().__init__("")
        self.box = QFrame(); self.box.setObjectName("libraryNote")
        outer = QVBoxLayout(self.box); outer.setContentsMargins(14, 11, 14, 11); outer.setSpacing(9)
        line = QHBoxLayout(); line.setSpacing(10)
        self.mark = QLabel(); self.mark.setFixedSize(18, 18)
        line.addWidget(self.mark, 0, Qt.AlignTop); line.addWidget(self, 1); outer.addLayout(line)
        self.setWordWrap(True); self.setMinimumWidth(1); self.setTextInteractionFlags(Qt.TextSelectableByMouse)
        self.box.hide()

    def setText(self, text: str, state: str = "bad") -> None:  # noqa: N802 (Qt)
        # "bad" unless said: the one caller that names no state is widgets.start_hidden_game, when the game cannot start
        super().setText(text); self.setToolTip(text)  # (a path without spaces cannot wrap: here it is whole)
        mark, colour = _NOTE_MARKS[state]
        self.mark.setPixmap(pixmap(mark, colour)); self.box.setProperty("state", state); repolish(self.box)
        self.box.setVisible(bool(text))


def game_note(layout: QVBoxLayout) -> Note:
    """The warning a page without a list shows while no game is chosen."""
    note = Note(); layout.addWidget(note.box); note.setText(NO_GAME, "warn")
    return note


class EmptyState(QFrame):
    """In a list's place while there is nothing to list."""

    def __init__(self):
        super().__init__()
        self.setObjectName("libraryEmpty")
        layout = QVBoxLayout(self); layout.setContentsMargins(24, 24, 24, 24); layout.setSpacing(8)
        self.mark = QLabel(); self.title = QLabel(); self.title.setObjectName("libraryEmptyTitle")
        self.text = QLabel(); self.text.setObjectName("libraryEmptyText"); self.text.setWordWrap(True); self.text.setFixedWidth(460)
        self.text.setAlignment(Qt.AlignHCenter | Qt.AlignTop)
        layout.addStretch(1)
        for label in (self.mark, self.title, self.text): layout.addWidget(label, 0, Qt.AlignHCenter)
        layout.addStretch(1)

    def say(self, mark: str, title: str, text: str) -> None:
        self.mark.setPixmap(pixmap(mark, DIM, 44)); self.title.setText(title); self.text.setText(text); self.text.setMinimumHeight(self.text.heightForWidth(460))


def demo_icon(size: int = 16, demo: bool = True, thumb: bytes = b"") -> QIcon:
    """The item's picture (the frame the game grabbed when it saved it; a dark tile without one) with the game's My Replays mark for a
    demo in its top left corner (reel_card_texture): a red dot in a white ring. `size`: the dot's."""
    pixmap = QPixmap(THUMB); pixmap.fill(QColor("#121618"))
    picture = QImage.fromData(thumb, "JPG") if thumb else QImage()
    painter = QPainter(pixmap); painter.setRenderHint(QPainter.Antialiasing); painter.setRenderHint(QPainter.SmoothPixmapTransform)
    if not picture.isNull():
        painter.drawImage(pixmap.rect(), picture)
    if demo:
        painter.setPen(Qt.NoPen)
        painter.setBrush(QColor(255, 255, 255)); painter.drawEllipse(4, 4, size - 2, size - 2)
        inset = round(size * 0.2)
        painter.setBrush(QColor(224, 48, 42)); painter.drawEllipse(3 + inset, 3 + inset, size - 2 * inset, size - 2 * inset)
    painter.end()
    icon = QIcon(pixmap); icon.addPixmap(pixmap, QIcon.Selected)  # (not tinted into the selection's colour)
    return icon


class ReelPage(QWidget):
    def __init__(self, executable: Callable[[], str], work: Path):
        super().__init__()
        self.executable = executable; self.work = work
        self.process: QProcess | None = None; self.run: reel.RenderRun | None = None
        self.rendering: reel.ReelItem | None = None; self.output = ""; self.cancelled = False
        self.last_folder = Path.home()
        layout = page_layout(self, "REEL", "Your demos (F9 / F10 in the game) and saved replays (the Replay Editor's Save Replay), newest first, as the game's "
                       "Create > skate.Reel > My Replays shows them. Demos have the red dot. Export a demo to share it, rename or delete one "
                       "(to the Recycle Bin), or render one to a video: the game draws it out of sight into gamedata\\videos.")
        self.list = QTreeWidget(); self.list.setObjectName("reelList"); self.list.setColumnCount(4); self.list.setHeaderLabels(["Name", "Map", "Length", "Saved"])
        self.list.setRootIsDecorated(False); self.list.setUniformRowHeights(True); self.list.setIconSize(THUMB)
        self.list.setSelectionMode(QAbstractItemView.SingleSelection); self.list.setAlternatingRowColors(False)
        self.list.setIndentation(0); self.list.setVerticalScrollMode(QAbstractItemView.ScrollPerPixel)
        header = self.list.header(); header.setStretchLastSection(False); header.setSectionResizeMode(0, QHeaderView.Stretch)
        for column in (1, 2, 3): header.setSectionResizeMode(column, QHeaderView.ResizeToContents)
        self.list.itemSelectionChanged.connect(self._selection)
        self.empty = EmptyState()
        layout.addWidget(self.list, 1); layout.addWidget(self.empty, 1); self.empty.hide()
        self.export_button = button("Export demo…", "export", self.choose_export)
        self.rename_button = button("Rename…", "builder", self.choose_rename)
        self.delete_button = button("Delete…", "trash", self.choose_delete, "danger")
        self.render_button = button("Render", "film", self.render_or_cancel, "primary"); self.render_button.setObjectName("renderButton")
        self.refresh_button = button("Refresh", "refresh", self.refresh)
        buttons = QHBoxLayout(); buttons.setSpacing(8)
        for made in (self.export_button, self.rename_button, self.delete_button, self.render_button): buttons.addWidget(made)
        buttons.addStretch(1); buttons.addWidget(self.refresh_button)
        layout.addLayout(buttons)
        self.status = Note(); layout.addWidget(self.status.box)
        self.bar = QProgressBar(); self.bar.setRange(0, 100); self.bar.setTextVisible(False); self.bar.hide()
        self.status.box.layout().addWidget(self.bar)
        self._selection()

    def showEvent(self, event) -> None:  # noqa: N802 (Qt)
        super().showEvent(event); self.refresh()

    def refresh(self) -> None:
        selected = self._selected().path if self._selected() else None
        self.list.clear()
        items = reel.list_items(*reel.folders(Path(self.executable()))[:2]) if self.executable() else []
        for entry in items:
            saved = datetime.datetime.fromtimestamp(entry.written).strftime("%Y-%m-%d %H:%M")
            row = QTreeWidgetItem([entry.name, entry.map or "-", reel.length_text(entry.seconds) or "-", saved])
            row.setIcon(0, demo_icon(16, entry.demo, entry.thumb)); row.setData(0, Qt.UserRole, entry)
            kind = "Demo" if entry.demo else "Saved replay"
            row.setToolTip(0, f"{kind}: {entry.path}" + (f" (in {entry.folder})" if entry.folder else ""))
            self.list.addTopLevelItem(row)
            if entry.path == selected: row.setSelected(True)
        self.list.setVisible(bool(items)); self.empty.setVisible(not items)
        if not items and not chosen(self.executable()):
            self.empty.say("folder", "No game chosen", NO_GAME)
        elif not items:
            self.empty.say("reel", "No demos or saved replays yet",
                           "Press F9 / F10 while skating, or Save Replay in the Replay Editor.")
        self._selection()

    def _selected(self) -> reel.ReelItem | None:
        rows = self.list.selectedItems()
        return rows[0].data(0, Qt.UserRole) if rows else None

    def _selection(self) -> None:
        picked = self._selected() is not None
        busy = self.process is not None
        for made in (self.export_button, self.rename_button, self.delete_button): made.setEnabled(picked and not busy)
        self.render_button.setEnabled(busy or picked)
        self.render_button.setText("Cancel render" if busy else "Render")
        self.render_button.setIcon(icon("stop" if busy else "film", TEXT if busy else INK, size=16))
        self.render_button.setProperty("primary", not busy); repolish(self.render_button)  # orange only for Render itself

    # ---- export: the demo itself, or a saved replay's ride (its clip.s3demo)
    def choose_export(self) -> None:
        entry = self._selected()
        if entry is None: return
        path, _ = QFileDialog.getSaveFileName(self, "Export a demo", str(self.last_folder / f"{entry.name}{reel.DEMO}"), f"Demos (*{reel.DEMO})")
        if path: self.export_to(entry, Path(path))

    def export_to(self, entry: reel.ReelItem, out: Path) -> None:
        self.last_folder = out.parent
        try:
            written = reel.export_demo(entry, out)
        except (LauncherError, OSError) as exc:
            self.status.setText(f"Not exported: {exc}", "bad"); return
        self.status.setText(f"Exported {entry.name} to {written}" + ("" if entry.demo else " (the saved replay's demo)."), "done")

    # ---- rename: the game's Rename Demo rule (backend/reel.py clean_name)
    def choose_rename(self) -> None:
        entry = self._selected()
        if entry is None: return
        typed, ok = QInputDialog.getText(self, "Rename", "New name:", QLineEdit.Normal, entry.name)
        if ok: self.rename_to(entry, typed)

    def rename_to(self, entry: reel.ReelItem, typed: str) -> None:
        try:
            target = reel.rename(entry, typed)
        except (LauncherError, OSError) as exc:
            self.status.setText(f"Not renamed: {exc}", "bad"); return
        self.status.setText(f"Renamed {entry.name} to {target.stem}.", "done")
        self.refresh()
        for i in range(self.list.topLevelItemCount()):
            if self.list.topLevelItem(i).data(0, Qt.UserRole).path == target: self.list.topLevelItem(i).setSelected(True)

    # ---- delete: to the Recycle Bin; where there is none (QFile.moveToTrash fails), deleted only on a second yes
    trash = staticmethod(lambda path: QFile.moveToTrash(path)[0])

    def choose_delete(self) -> None:
        entry = self._selected()
        if entry is None: return
        kind = "demo" if entry.demo else "saved replay"
        if QMessageBox.question(self, "Delete", f"Delete the {kind} {entry.name}?\n\nIt goes to the Recycle Bin.",
                                QMessageBox.Yes | QMessageBox.No, QMessageBox.No) != QMessageBox.Yes: return
        self.delete(entry)

    def delete(self, entry: reel.ReelItem) -> None:
        state = "done"
        try:
            if self.trash(str(entry.path)):
                text = f"Deleted {entry.name}: it is in the Recycle Bin."
            elif QMessageBox.question(self, "Delete", f"{entry.name} cannot go to the Recycle Bin here. Delete it for good?\n\n"
                                      "This cannot be undone.", QMessageBox.Yes | QMessageBox.No, QMessageBox.No) == QMessageBox.Yes:
                entry.path.unlink(); text = f"Deleted {entry.name} (for good)."
            else:
                text = f"{entry.name} was not deleted."; state = "info"
        except OSError as exc:
            text = f"Not deleted: {exc}"; state = "bad"
        self.status.setText(text, state); self.refresh()

    # ---- render: the game, hidden, draws the video (Render Video's defaults); its progress lines drive the status, Cancel stops it
    def render_or_cancel(self) -> None:
        if self.process is not None:
            self.cancelled = True; self.process.write(b"cancel\n")
            self.status.setText(f"Cancelling the render of {self.rendering.name if self.rendering else 'the video'}…", "working"); return
        entry = self._selected()
        if entry is not None: self.render(entry)

    def render(self, entry: reel.ReelItem) -> None:
        try:
            run = reel.render_run(Path(self.executable()), entry, self.work)
        except (LauncherError, OSError) as exc:
            self.status.setText(f"Not rendered: {exc}", "bad"); return
        self.run = run; self.rendering = entry; self.output = ""; self.cancelled = False
        self.status.setText(f"Rendering {entry.name} ({reel.RENDER_SIZE} at {reel.RENDER_FPS} fps)… the game is starting, out of sight.", "working")
        self.bar.setValue(0); self.bar.show()
        self.process = QProcess(self); self.process.setProcessChannelMode(QProcess.MergedChannels)
        self.process.readyReadStandardOutput.connect(self._output)
        start_hidden_game(self.process, run, self._finished, self.status)
        self._selection()

    def _output(self) -> None:
        if self.process is None or self.rendering is None: return
        self.output += bytes(self.process.readAllStandardOutput()).decode("utf-8", "replace")
        lines = self.output.splitlines()
        done = next((p for p in map(reel.progress, reversed(lines)) if p is not None), None)
        if done is not None and not self.cancelled:
            self.status.setText(f"Rendering {self.rendering.name}… {done} %", "working"); self.bar.setValue(done)
        self.output = "\n".join(lines[-20:]) + "\n"  # (only the last lines matter)

    def _finished(self, code: int) -> None:
        self._output()
        run, entry = self.run, self.rendering
        self.process = None; self.run = None; self.rendering = None; self.bar.hide()
        if run is None or entry is None: return
        reel.finish(run)
        if self.cancelled:
            text = f"Render of {entry.name} cancelled: nothing was kept."; state = "info"
        elif code == 0 and run.video.is_file():
            text = f"Video saved: {run.video}"; state = "done"
        else:
            text = f"Not rendered (the game ended with code {code}). Its log is gamedata\\last_run.log beside skate 3.exe."; state = "bad"
        self.status.setText(text, state); self._selection()
