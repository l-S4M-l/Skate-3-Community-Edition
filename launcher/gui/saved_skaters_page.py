"""The Saved Skaters page: the game's Swap Skater setups with their card photos; one exported as a .sceskater (with the cosmetics packs
it wears items of), one imported (its packs installed and enabled here), or one removed (to the Recycle Bin, after asking).
backend/saved_skaters.py."""
from __future__ import annotations

import shutil
from pathlib import Path
from typing import Callable

from PyQt5.QtCore import QFile, QProcess, QRect, QRectF, QSize, Qt, QTimer
from PyQt5.QtGui import QColor, QIcon, QImage, QPainter, QPainterPath, QPen, QPixmap
from PyQt5.QtWidgets import (QFileDialog, QFrame, QHBoxLayout, QLabel, QListView, QListWidget, QListWidgetItem, QMessageBox, QPushButton, QStyle,
                             QStyledItemDelegate, QVBoxLayout, QWidget)

from backend import saved_skaters
from backend.errors import LauncherError
from .icons import DIM, INK, ORANGE, TEXT, icon, pixmap
from .widgets import start_hidden_game


CELL = QSize(132, 248)  # a 120 x 236 card and the 12 between cards: five across the smallest window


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


class SkaterCard(QStyledItemDelegate):
    """One skater: the card photo with the name under it, cut with an ellipsis."""

    def sizeHint(self, option, index) -> QSize:  # noqa: N802 (Qt)
        return CELL

    def paint(self, painter: QPainter, option, index) -> None:
        painter.save()
        painter.setRenderHints(QPainter.Antialiasing | QPainter.SmoothPixmapTransform)
        x, y = option.rect.x(), option.rect.y()
        selected, hot = bool(option.state & QStyle.State_Selected), bool(option.state & QStyle.State_MouseOver)
        painter.setPen(QPen(QColor("#ff7400"), 2) if selected else Qt.NoPen)
        painter.setBrush(QColor("#452c17" if selected else "#2a3237" if hot else "#1f262a"))
        painter.drawRoundedRect(QRectF(x + 1, y + 1, 118, 234), 10, 10)
        photo = index.data(Qt.DecorationRole).pixmap(QSize(128, 256))
        size = photo.size().scaled(96, 192, Qt.KeepAspectRatio)
        target = QRect(x + 12 + (96 - size.width()) // 2, y + 12 + (192 - size.height()) // 2, size.width(), size.height())
        clip = QPainterPath(); clip.addRoundedRect(QRectF(target), 6, 6)
        painter.save(); painter.setClipPath(clip); painter.drawPixmap(target, photo); painter.restore()
        name = QRect(x + 8, y + 208, 104, 22)
        painter.setFont(option.font); painter.setPen(QColor("#ff8f33" if selected else "#f4f5f6"))
        painter.drawText(name, Qt.AlignCenter, painter.fontMetrics().elidedText(index.data(Qt.DisplayRole), Qt.ElideRight, name.width()))
        painter.restore()


def blank_card() -> QPixmap:
    """For a setup without a card photo (saved before one was taken, a CFSS import)."""
    blank = QPixmap(128, 256); blank.fill(QColor("#121618"))
    painter = QPainter(blank); painter.drawPixmap(32, 96, pixmap("skaters", "#747f86", 64, 1.0)); painter.end()
    return blank


class SavedSkatersPage(QWidget):
    def __init__(self, executable: Callable[[], str], mods: Path, install: Callable[[Path], str], enable: Callable[[str], None], work: Path):
        super().__init__()
        self.executable = executable; self.mods = mods; self.install = install; self.enable = enable; self.work = work
        self.process: QProcess | None = None; self.run: saved_skaters.PacksRun | None = None; self.timed_out = False
        self.exporting: tuple[saved_skaters.SavedSkater, Path] | None = None
        self.last_folder = Path.home()
        layout = page_layout(self, "SAVED SKATERS", "Your Swap Skater setups (Career > Edit Skaters > Swap Skater). Export one to share it: the file carries the "
                       "custom cosmetics packs the skater uses. Import one to add it to your Swap Skaters, with its packs installed "
                       "and enabled. Remove takes one off the list (to the Recycle Bin).")
        self.list = QListWidget(); self.list.setObjectName("skaterList"); self.list.setViewMode(QListView.IconMode); self.list.setResizeMode(QListView.Adjust)
        self.list.setMovement(QListView.Static); self.list.setIconSize(QSize(96, 192)); self.list.setUniformItemSizes(True)
        self.list.setItemDelegate(SkaterCard(self.list)); self.list.setMouseTracking(True)
        self.list.setVerticalScrollMode(QListView.ScrollPerPixel)
        self.list.itemSelectionChanged.connect(self._selection)
        self.empty = EmptyState()
        layout.addWidget(self.list, 1); layout.addWidget(self.empty, 1); self.empty.hide()
        self.export_button = button("Export…", "export", self.choose_export); self.export_button.setEnabled(False)
        self.import_button = button("Import…", "import", self.choose_import, "primary")
        self.remove_button = button("Remove…", "trash", self.choose_remove, "danger"); self.remove_button.setEnabled(False)
        self.refresh_button = button("Refresh", "refresh", self.refresh)
        buttons = QHBoxLayout(); buttons.setSpacing(8)
        for made in (self.export_button, self.import_button, self.remove_button): buttons.addWidget(made)
        buttons.addStretch(1)
        buttons.addWidget(self.refresh_button)
        layout.addLayout(buttons)
        self.status = Note(); layout.addWidget(self.status.box)
        self.timer = QTimer(self); self.timer.setSingleShot(True); self.timer.timeout.connect(self._timed_out)

    def folder(self) -> Path:
        return saved_skaters.setups_folder(Path(self.executable()))

    def showEvent(self, event) -> None:  # noqa: N802 (Qt)
        super().showEvent(event); self.refresh()

    def refresh(self) -> None:
        selected = self._selected().id if self._selected() else ""
        self.list.clear()
        skaters = saved_skaters.list_setups(self.folder()) if self.executable() else []
        for skater in skaters:
            item = QListWidgetItem(skater.name or skater.id); item.setData(Qt.UserRole, skater)
            item.setToolTip(f"{skater.name}\n{skater.id}" if skater.name else skater.id)  # (the card may cut the name)
            if skater.photo:
                width, height, rgba = skater.photo
                item.setIcon(QIcon(QPixmap.fromImage(QImage(rgba, width, height, width * 4, QImage.Format_RGBA8888).copy())))
            else:
                item.setIcon(QIcon(blank_card()))
            self.list.addItem(item)
            if skater.id == selected: item.setSelected(True)
        self.list.setVisible(bool(skaters)); self.empty.setVisible(not skaters)
        if not skaters and not chosen(self.executable()):
            self.empty.say("folder", "No game chosen", NO_GAME)
        elif not skaters:
            self.empty.say("skaters", "No saved skaters yet", "Save one in the game (Swap Skater > Save Current Skater), or import one.")
        self._selection()

    def _selected(self) -> saved_skaters.SavedSkater | None:
        items = self.list.selectedItems()
        return items[0].data(Qt.UserRole) if items else None

    def _selection(self) -> None:
        self.export_button.setEnabled(self._selected() is not None and self.process is None)
        self.remove_button.setEnabled(self._selected() is not None and self.process is None)
        self.import_button.setEnabled(chosen(self.executable()) and self.process is None)

    # ---- export: the game names the packs, then the file is written
    def choose_export(self) -> None:
        skater = self._selected()
        if skater is None or self.process is not None: return
        default = self.last_folder / f"{skater.name or skater.id}{saved_skaters.EXTENSION}"
        path, _ = QFileDialog.getSaveFileName(self, "Export a saved skater", str(default), f"Saved skaters (*{saved_skaters.EXTENSION})")
        if path: self.export_to(skater, Path(path))

    def export_to(self, skater: saved_skaters.SavedSkater, out: Path) -> None:
        if out.suffix.lower() != saved_skaters.EXTENSION: out = out.with_name(out.name + saved_skaters.EXTENSION)
        self.last_folder = out.parent
        try:
            run = saved_skaters.packs_run(Path(self.executable()), skater.path, self.mods, self.work)
        except (LauncherError, OSError) as exc:
            self.status.setText(f"Not exported: {exc}", "bad"); return
        self.run = run; self.exporting = (skater, out); self.timed_out = False
        self.export_button.setEnabled(False); self.import_button.setEnabled(False); self.remove_button.setEnabled(False)
        self.status.setText(f"Exporting {skater.name}… (the game checks which cosmetics packs it uses)", "working")
        self.process = QProcess(self); self.timer.start(saved_skaters.TIMEOUT_MS)
        start_hidden_game(self.process, run, self._finished, self.status)

    def _finished(self, code: int) -> None:
        self.timer.stop()
        run, exporting = self.run, self.exporting
        self.process = None; self.run = None; self.exporting = None; self.import_button.setEnabled(True)
        if run is None or exporting is None: return
        skater, out = exporting
        try:
            if self.timed_out: raise LauncherError("the game took too long and was stopped.")
            packs, unknown = saved_skaters.read_packs_report(run, code)
            held = saved_skaters.export(skater, packs, self.mods, out)
            text = f"Exported {skater.name} to {out}"; state = "warn" if unknown else "done"
            text += f" with {len(held)} cosmetics pack(s): {', '.join(held)}." if held else " (no custom cosmetics)."
            if unknown: text += f"\n{unknown} custom item(s) it holds are from packs not installed here: they are not in the file."
        except (LauncherError, OSError, ValueError) as exc:
            text = f"Not exported: {exc}"; state = "bad"
        finally:
            shutil.rmtree(run.work, ignore_errors=True)
        self.status.setText(text, state); self._selection()

    def _timed_out(self) -> None:
        if self.process is not None:
            self.timed_out = True
            self.process.kill()

    # ---- import
    def choose_import(self) -> None:
        path, _ = QFileDialog.getOpenFileName(self, "Import a saved skater", str(self.last_folder),
                                              f"Saved skaters (*{saved_skaters.EXTENSION});;All files (*)")
        if path: self.import_file(Path(path))

    def import_file(self, path: Path) -> None:
        if self.process is not None: return
        self.last_folder = path.parent
        if not chosen(self.executable()):
            self.status.setText(NO_GAME, "warn"); return
        try:
            result = saved_skaters.import_skater(path, self.folder(), self.install, self.enable)
        except (LauncherError, OSError, ValueError) as exc:
            self.status.setText(f"Not imported: {exc}", "bad"); return
        text = f"Imported {result.name} as {result.setup.stem}: it is in Swap Skater."
        if result.installed: text += f"\nInstalled and enabled: {', '.join(result.installed)} (in Edit Skater from the next launch)."
        if result.kept: text += f"\nAlready installed (kept, enabled): {', '.join(result.kept)}."
        self.status.setText(text, "done"); self.refresh()

    # ---- remove (user 2026-12-15: "Allow the user to remove a skater in the launcher too"): the file to the Recycle Bin; where there
    # is none (QFile.moveToTrash fails), deleted only on a second yes. Its cosmetics packs stay installed (Mods removes those).
    trash = staticmethod(lambda path: QFile.moveToTrash(path)[0])

    def choose_remove(self) -> None:
        skater = self._selected()
        if skater is None or self.process is not None: return
        if QMessageBox.question(self, "Remove a saved skater", f"Remove {skater.name or skater.id} from your saved skaters?\n\nIt goes to the "
                                "Recycle Bin. The cosmetics packs it uses stay installed.", QMessageBox.Yes | QMessageBox.No,
                                QMessageBox.No) != QMessageBox.Yes: return
        self.remove(skater)

    def remove(self, skater: saved_skaters.SavedSkater) -> None:
        name = skater.name or skater.id
        state = "done"
        try:
            if self.trash(str(skater.path)):
                text = f"Removed {name}: it is in the Recycle Bin."
            elif QMessageBox.question(self, "Remove a saved skater", f"{name} cannot go to the Recycle Bin here. Delete it for good?\n\n"
                                      "This cannot be undone.", QMessageBox.Yes | QMessageBox.No, QMessageBox.No) == QMessageBox.Yes:
                skater.path.unlink(); text = f"Removed {name} (deleted)."
            else:
                text = f"{name} was not removed."; state = "info"
        except OSError as exc:
            text = f"Not removed: {exc}"; state = "bad"
        self.status.setText(text, state); self.refresh()

