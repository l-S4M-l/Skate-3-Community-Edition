"""The Reel page: the game's demos and saved replays (as skate.Reel > My Replays lists them), demos marked with the red recording dot, and
the videos exported from them, marked with a play sign. A demo or replay is exported as a video (rendered by the game, hidden) or as a
.s3demo; a video is played here (gui/video_player.py) or copied; each is renamed or removed (to the Recycle Bin, after asking). Demos and
saved replays dropped on the launcher's window are copied into the game's folders. As a list or a grid of cards, all of them, only the PBs or
only the videos, searched, and filtered by map and (PBs) by challenge. backend/reel.py."""
from __future__ import annotations

import datetime
from pathlib import Path
from typing import Callable

from PyQt5.QtCore import QFile, QPoint, QPointF, QProcess, QRect, QSize, Qt
from PyQt5.QtGui import QColor, QIcon, QImage, QPainter, QPixmap
from PyQt5.QtWidgets import (QAbstractItemView, QButtonGroup, QComboBox, QFileDialog, QFrame, QHBoxLayout, QHeaderView, QInputDialog, QLabel,
                             QLineEdit, QListView, QListWidget, QListWidgetItem, QMessageBox, QPushButton, QStackedLayout, QTreeWidget, QTreeWidgetItem, QVBoxLayout,
                             QWidget)

from backend import hotkeys, reel
from backend.errors import LauncherError
from .icons import icon
from .saved_skaters_page import NO_GAME, chosen
from .video_frame import video_frame
from .video_player import VideoPlayer
from .widgets import read_picture, start_hidden_game


THUMB = QSize(96, 54)  # the game's 320 x 180 picture, shrunk
CARD_THUMB, CARD, CELL = QSize(208, 117), QSize(224, 192), QSize(234, 202)  # the grid's


def item_icon(entry: reel.ReelItem, picture: QImage, size: int = 16, box: QSize = THUMB) -> QIcon:
    """The item's picture (the frame the game grabbed when it saved it, or one of the video's; a dark tile without one) with the game's My
    Replays mark for a demo in its top left corner (reel_card_texture), a red dot in a white ring, or a play sign for a video. `size`: the
    mark's."""
    pixmap = QPixmap(box * 2); pixmap.setDevicePixelRatio(2); pixmap.fill(QColor(29, 32, 38))  # (sharp at any Windows scaling)
    painter = QPainter(pixmap); painter.setRenderHint(QPainter.Antialiasing); painter.setRenderHint(QPainter.SmoothPixmapTransform)
    if not picture.isNull():
        place = QRect(QPoint(0, 0), picture.size().scaled(box, Qt.KeepAspectRatio)); place.moveCenter(QRect(QPoint(0, 0), box).center())
        painter.drawImage(place, picture)
    if entry.video:
        painter.setPen(Qt.NoPen); painter.setBrush(QColor(20, 24, 27, 200)); painter.drawEllipse(4, 4, size, size)
        painter.setBrush(QColor(255, 255, 255))
        painter.drawPolygon(*(QPointF(4 + x * size, 4 + y * size) for x, y in ((0.36, 0.24), (0.36, 0.76), (0.8, 0.5))))
    if entry.demo:
        painter.setPen(Qt.NoPen)
        painter.setBrush(QColor(255, 255, 255)); painter.drawEllipse(4, 4, size - 2, size - 2)
        inset = round(size * 0.2)
        painter.setBrush(QColor(224, 48, 42)); painter.drawEllipse(3 + inset, 3 + inset, size - 2 * inset, size - 2 * inset)
    painter.end()
    icon = QIcon(pixmap); icon.addPixmap(pixmap, QIcon.Selected)  # (not tinted into the selection's colour)
    return icon


def segments(name: str, *texts: str) -> tuple[QFrame, list[QPushButton]]:
    """Buttons in one box, one of them on: the Mods page's look (mods.qss, by its `name` there)."""
    box = QFrame(); box.setObjectName(name); row = QHBoxLayout(box); row.setContentsMargins(3, 3, 3, 3); row.setSpacing(2)
    group = QButtonGroup(box); made = []
    for text in texts:
        button = QPushButton(text); button.setCheckable(True); button.setProperty("segment", True)
        group.addButton(button); row.addWidget(button); made.append(button)
    made[0].setChecked(True)
    return box, made


def item_icons(entry: reel.ReelItem, picture: QImage) -> tuple[QIcon, QIcon]:
    """(the list's, the grid's)"""
    return item_icon(entry, picture), item_icon(entry, picture, 20, CARD_THUMB)


ABOUT = ("Your demos (F9 / F10 in the game), saved replays (the Replay Editor's Save Replay) and videos, newest first. Demos have the red "
         "dot, videos the play sign. Export Video makes a video of a demo or replay: the game draws it out of sight into "
         "gamedata\\videos, and it shows up here. Export Demo saves the demo file, to share it. To add a demo somebody sent you, "
         "drop its file anywhere on this window.")
NO_VIDEOS = "No videos yet. Under All, pick a demo or saved replay and press Export Video."


class ReelPage(QWidget):
    def __init__(self, executable: Callable[[], str], work: Path, in_background: Callable, view: str = "list",
                 save_view: Callable[[str], None] = lambda view: None):
        """`in_background`: MainWindow._work (function, success, failure), which runs the function off the window's thread."""
        super().__init__()
        self.executable = executable; self.work = work; self.in_background = in_background; self.save_view = save_view
        self.items: list[reel.ReelItem] = []  # row for row what both views hold (what the filters leave out is hidden there)
        self.process: QProcess | None = None; self.run: reel.RenderRun | None = None
        self.rendering: reel.ReelItem | None = None; self.output = ""; self.cancelled = False
        self.last_folder = Path.home()
        self.frames: dict[tuple[Path, float], tuple[QIcon, QIcon]] = {}  # the videos' pictures so far, by file and when it was written
        self.framing = False  # one is being made
        lists = QWidget(); self.player = VideoPlayer(in_background); self.player.closed.connect(lambda: self.stack.setCurrentIndex(0))
        self.stack = QStackedLayout(self); self.stack.addWidget(lists); self.stack.addWidget(self.player)
        layout = QVBoxLayout(lists); layout.setContentsMargins(30, 26, 30, 26); layout.setSpacing(8)
        title = QLabel("Reel"); title.setStyleSheet("font-size: 22px; font-weight: 700;")
        self.about = about = QLabel(ABOUT)
        about.setWordWrap(True); about.setObjectName("settingDescription")
        layout.addWidget(title); layout.addWidget(about); layout.addSpacing(8)
        # ==== filters ==== (user, 2026-12-26: "add a grid view and a way to only show pbs, add a search and also if you in all reels then
        # allow to filter by map and if you in pbs also allow filter by challenge")
        show, (self.all_button, self.pbs_button, self.videos_button) = segments("modFilters", "All", "PBs", "Videos")
        views, (self.grid_button, self.list_button) = segments("modViews", "Grid", "List")
        self.search = QLineEdit(); self.search.setPlaceholderText("Search"); self.search.setClearButtonEnabled(True)
        self.search.addAction(icon("search", "#a6b0b6"), QLineEdit.LeadingPosition); self.search.textChanged.connect(self._filter)
        self.map_box, self.challenge_box = QComboBox(), QComboBox()
        for box, name, least in ((self.map_box, "Map", 130), (self.challenge_box, "Challenge", 153)):
            box.setAccessibleName(name); box.setSizeAdjustPolicy(QComboBox.AdjustToMinimumContentsLengthWithIcon); box.setMinimumContentsLength(13)
            box.setMinimumWidth(least)  # (all of the row fits the smallest window)
            box.currentIndexChanged.connect(self._filter)
        for button in (self.all_button, self.pbs_button, self.videos_button): button.clicked.connect(self._filter)
        self.grid_button.clicked.connect(lambda: self.set_view("grid")); self.list_button.clicked.connect(lambda: self.set_view("list"))
        filters = QHBoxLayout(); filters.setSpacing(8)
        for widget in (show, self.search, self.map_box, self.challenge_box, views): filters.addWidget(widget, int(widget is self.search))
        layout.addLayout(filters); layout.addSpacing(4)
        self.list = QTreeWidget(); self.list.setObjectName("reelList"); self.list.setColumnCount(4); self.list.setHeaderLabels(["Name", "Map", "Length", "Saved"])
        self.list.setRootIsDecorated(False); self.list.setUniformRowHeights(True); self.list.setIconSize(THUMB)
        self.list.setSelectionMode(QAbstractItemView.SingleSelection); self.list.setAlternatingRowColors(False)
        header = self.list.header(); header.setStretchLastSection(False); header.setSectionResizeMode(0, QHeaderView.Stretch)
        for column in (1, 2, 3): header.setSectionResizeMode(column, QHeaderView.ResizeToContents)
        self.list.itemSelectionChanged.connect(self._selection)
        self.grid = QListWidget(); self.grid.setObjectName("reelGrid"); self.grid.setViewMode(QListView.IconMode); self.grid.setResizeMode(QListView.Adjust)
        self.grid.setMovement(QListView.Static); self.grid.setIconSize(CARD_THUMB); self.grid.setGridSize(CELL); self.grid.setUniformItemSizes(True)
        self.grid.setVerticalScrollMode(QListView.ScrollPerPixel); self.grid.itemSelectionChanged.connect(self._selection)
        self.none = QLabel(); self.none.setWordWrap(True); self.none.setAlignment(Qt.AlignCenter); self.none.setObjectName("settingDescription"); self.none.hide()
        for rows in (self.list, self.grid): rows.itemDoubleClicked.connect(self.play)
        layout.addWidget(self.list, 1); layout.addWidget(self.grid, 1); layout.addWidget(self.none, 1)
        self.play_button = QPushButton("Play"); self.play_button.clicked.connect(self.play)
        self.render_button = QPushButton("Export Video"); self.render_button.clicked.connect(self.render_or_cancel)
        self.render_button.setToolTip(f"The game draws it out of sight into gamedata\\videos ({reel.RENDER_SIZE}, {reel.RENDER_FPS} fps).")
        self.export_button = QPushButton("Export Demo…"); self.export_button.clicked.connect(self.choose_export)
        self.rename_button = QPushButton("Rename…"); self.rename_button.clicked.connect(self.choose_rename)
        self.delete_button = QPushButton("Delete…"); self.delete_button.clicked.connect(self.choose_delete)
        self.refresh_button = QPushButton("Refresh"); self.refresh_button.clicked.connect(self.refresh)
        buttons = QHBoxLayout()
        for button in (self.play_button, self.render_button, self.export_button, self.rename_button, self.delete_button): buttons.addWidget(button)
        buttons.addStretch(1); buttons.addWidget(self.refresh_button)
        layout.addLayout(buttons)
        self.status = QLabel(""); self.status.setWordWrap(True); self.status.setObjectName("settingDescription")
        self.status.setTextInteractionFlags(Qt.TextSelectableByMouse)
        layout.addWidget(self.status)
        self.view: QTreeWidget | QListWidget = self.list
        self.set_view(view, save=False)

    def showEvent(self, event) -> None:  # noqa: N802 (Qt)
        super().showEvent(event); self.refresh()

    def refresh(self) -> None:
        selected = self._selected().path if self._selected() else None
        bar = self.view.verticalScrollBar(); place = bar.value()
        keys = hotkeys.of_game(self.executable()); self.about.setText(hotkeys.in_text(ABOUT, keys))
        self.list.clear(); self.grid.clear()
        self.items = items = reel.list_items(*reel.folders(Path(self.executable()))) if self.executable() else []
        for entry in items:
            saved = datetime.datetime.fromtimestamp(entry.written).strftime("%Y-%m-%d %H:%M")
            row = QTreeWidgetItem([entry.name, entry.map or "-", reel.length_text(entry.seconds) or "-", saved])
            small, large = self.frames.get((entry.path, entry.written)) or item_icons(entry, read_picture(entry.thumb, b"jpg"))
            row.setIcon(0, small); row.setData(0, Qt.UserRole, entry)
            row.setToolTip(0, f"{entry.kind.capitalize()}: {entry.path}" + (f" (in {entry.folder})" if entry.folder else ""))
            self.list.addTopLevelItem(row)
            line = "  ·  ".join(part for part in (entry.map, reel.length_text(entry.seconds)) if part)
            card = QListWidgetItem(large, f"{entry.name}\n{line or '-'}\n{saved}")
            card.setData(Qt.UserRole, entry); card.setToolTip(row.toolTip(0)); card.setSizeHint(CARD); self.grid.addItem(card)
        self._pick(selected)
        if not items and not self.status.text():
            self.status.setText(hotkeys.in_text("No demos or saved replays yet: press F9 / F10 while skating, or Save Replay in the Replay Editor.", keys))
        self._filter()
        self.view.doItemsLayout(); bar.setValue(place)
        self._next_frame()

    def _next_frame(self) -> None:
        """The picture of the newest video still without one, made off the window's thread, then the next one's."""
        entry = next((e for e in self.items if e.video and (e.path, e.written) not in self.frames), None)
        if entry is None or self.framing: return
        self.framing = True
        def done(picture: QImage) -> None:
            self.framing = False
            small, large = self.frames[entry.path, entry.written] = item_icons(entry, picture)
            if entry in self.items:  # (the list may be another one by now)
                i = self.items.index(entry); self.list.topLevelItem(i).setIcon(0, small); self.grid.item(i).setIcon(large)
            self._next_frame()
        self.in_background(lambda: video_frame(entry.path, CARD_THUMB * 2), done, lambda exc: done(QImage()))

    def set_view(self, view: str, save: bool = True) -> None:
        picked = self._selected()
        grid = view == "grid"; self.view = self.grid if grid else self.list
        self.grid_button.setChecked(grid); self.list_button.setChecked(not grid)
        self._pick(picked.path if picked else None); self._filter()
        if save: self.save_view("grid" if grid else "list")

    def _filter(self, *_: object) -> None:
        """Hides what the buttons, the boxes and the search leave out."""
        pbs = self.pbs_button.isChecked(); self.challenge_box.setVisible(pbs)
        videos = self.videos_button.isChecked(); self.map_box.setVisible(not videos); self.list.setColumnHidden(1, videos)  # (a video names no map)
        shown = [e for e in self.items if (not pbs or e.folder == reel.PBS) and (not videos or e.video)]
        self.none.setText("Nothing here matches." if shown or not videos else NO_VIDEOS)
        place = self._choices(self.map_box, "All maps", {e.map for e in shown})
        shown = [e for e in shown if not place or e.map == place]
        challenge = self._choices(self.challenge_box, "All challenges", {e.challenge for e in shown}) if pbs else ""
        words = self.search.text().casefold().split()
        keep = {e.path for e in shown if (not challenge or e.challenge == challenge)
                and all(word in f"{e.name} {e.map} {e.challenge}".casefold() for word in words)}
        for i, entry in enumerate(self.items):
            self.list.topLevelItem(i).setHidden(entry.path not in keep); self.grid.item(i).setHidden(entry.path not in keep)
        for view in (self.list, self.grid): view.setVisible(view is self.view and (bool(keep) or not self.items))
        self.none.setVisible(bool(self.items) and not keep)
        picked = self._selected()
        if picked is not None and picked.path not in keep: self.view.clearSelection()
        self._selection()

    @staticmethod
    def _choices(box: QComboBox, every: str, names: set[str]) -> str:
        """`box` offers `names`, its pick kept while it is one of them. Returns the pick, "" for all."""
        picked = box.currentData()
        box.blockSignals(True); box.clear(); box.addItem(every, "")
        for name in sorted(names - {""}, key=str.casefold): box.addItem(name, name)
        box.setCurrentIndex(max(0, box.findData(picked))); box.blockSignals(False)
        return box.currentData()

    def _pick(self, path: Path | None) -> None:
        for i, entry in enumerate(self.items):
            if entry.path == path: (self.grid.item(i) if self.view is self.grid else self.list.topLevelItem(i)).setSelected(True)

    def _selected(self) -> reel.ReelItem | None:
        rows = self.view.selectedItems()
        return (rows[0].data(Qt.UserRole) if self.view is self.grid else rows[0].data(0, Qt.UserRole)) if rows else None

    def _selection(self) -> None:
        entry = self._selected(); video = entry is not None and entry.video
        busy = self.process is not None
        for button in (self.export_button, self.rename_button, self.delete_button): button.setEnabled(entry is not None and not busy)
        self.play_button.setVisible(video); self.render_button.setVisible(busy or not video)
        self.render_button.setEnabled(busy or entry is not None)
        self.render_button.setText("Cancel Export" if busy else "Export Video")
        self.export_button.setText("Export Copy…" if video else "Export Demo…")

    def play(self, *_: object) -> None:
        """The picked video, in the lists' place."""
        entry = self._selected()
        if entry is None or not entry.video: return
        self.stack.setCurrentWidget(self.player); self.player.open(entry.path, entry.name)

    # ---- add: demos and saved replays dropped on the window (MainWindow.dropEvent), copied into the game's folders
    def add(self, files: list[Path]) -> None:
        self.player.close_video()  # (the lists and their status line, not the video played in their place)
        if not chosen(self.executable()):
            self.status.setText(NO_GAME); return
        executable = Path(self.executable()); added: list[Path] = []; known: list[Path] = []; problems: list[str] = []

        def copy() -> None:
            for file in files:
                try:
                    path, new = reel.add(file, executable); (added if new else known).append(path)
                except LauncherError as exc: problems.append(str(exc))
                except OSError as exc: problems.append(f"{file.name}: {exc.strerror}.")

        def some(what: list[str], between: str) -> str:  # (a folder's worth of demos: not every name)
            return between.join(what[:4]) + (f" and {len(what) - 4} more" if len(what) > 4 else "")

        def done(_: object) -> None:
            if added or known:  # the new one is seen, whatever was searched or filtered
                self.all_button.setChecked(True); self.map_box.setCurrentIndex(0); self.search.clear(); self.view.clearSelection()
            self.status.setText("\n".join(start + some(what, between) + end for start, what, between, end in (
                ("Added ", [p.stem for p in added], ", ", "."), ("Already here: ", [p.stem for p in known], ", ", "."),
                ("Not added: ", problems, " ", "")) if what))
            self.refresh()
            if added or known: self._pick((added or known)[-1])
            for row in self.view.selectedItems(): self.view.scrollToItem(row)
        self.status.setText("Adding…"); self.in_background(copy, done, lambda exc: self.status.setText(f"Not added: {exc}"))

    # ---- export: a copy of the video, the demo itself, or a saved replay's ride (its clip.s3demo)
    def choose_export(self) -> None:
        entry = self._selected()
        if entry is None: return
        title, suffix, kinds = ("Export a copy of the video", reel.VIDEO, "Videos") if entry.video else ("Export a demo", reel.DEMO, "Demos")
        path, _ = QFileDialog.getSaveFileName(self, title, str(self.last_folder / f"{entry.name}{suffix}"), f"{kinds} (*{suffix})")
        if path: self.export_to(entry, Path(path))

    def export_to(self, entry: reel.ReelItem, out: Path) -> None:
        self.last_folder = out.parent
        self.status.setText(f"Exporting {entry.name}…")  # (a long video to a slow disk takes a while)
        note = " (the saved replay's demo)." if entry.kind == "saved replay" else ""
        self.in_background(lambda: reel.export(entry, out), lambda written: self.status.setText(f"Exported {entry.name} to {written}{note}"),
                           lambda exc: self.status.setText(f"Not exported: {exc}"))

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
            self.status.setText(f"Not renamed: {exc}"); return
        self.status.setText(f"Renamed {entry.name} to {target.stem}.")
        self.refresh(); self._pick(target)

    # ---- delete: to the Recycle Bin; where there is none (QFile.moveToTrash fails), deleted only on a second yes
    trash = staticmethod(lambda path: QFile.moveToTrash(path)[0])

    def choose_delete(self) -> None:
        entry = self._selected()
        if entry is None: return
        if QMessageBox.question(self, "Delete", f"Delete the {entry.kind} {entry.name}?\n\nIt goes to the Recycle Bin.",
                                QMessageBox.Yes | QMessageBox.No, QMessageBox.No) != QMessageBox.Yes: return
        self.delete(entry)

    def delete(self, entry: reel.ReelItem) -> None:
        try:
            if self.trash(str(entry.path)):
                text = f"Deleted {entry.name}: it is in the Recycle Bin."
            elif QMessageBox.question(self, "Delete", f"{entry.name} cannot go to the Recycle Bin here. Delete it for good?\n\n"
                                      "This cannot be undone.", QMessageBox.Yes | QMessageBox.No, QMessageBox.No) == QMessageBox.Yes:
                entry.path.unlink(); text = f"Deleted {entry.name} (for good)."
            else:
                text = f"{entry.name} was not deleted."
        except OSError as exc:
            text = f"Not deleted: {exc}"
        self.status.setText(text); self.refresh()

    # ---- export a video: the game, hidden, draws it (Render Video's defaults); its progress lines drive the status, Cancel stops it
    def render_or_cancel(self) -> None:
        if self.process is not None:
            self.cancelled = True; self.process.write(b"cancel\n")
            self.status.setText(f"Cancelling the export of {self.rendering.name if self.rendering else 'the video'}…"); return
        entry = self._selected()
        if entry is not None: self.render(entry)

    def render(self, entry: reel.ReelItem) -> None:
        try:
            run = reel.render_run(Path(self.executable()), entry, self.work)
        except (LauncherError, OSError) as exc:
            self.status.setText(f"Not exported: {exc}"); return
        self.run = run; self.rendering = entry; self.output = ""; self.cancelled = False
        self.status.setText(f"Exporting a video of {entry.name} ({reel.RENDER_SIZE} at {reel.RENDER_FPS} fps)… the game is starting, out of sight.")
        self.process = QProcess(self); self.process.setProcessChannelMode(QProcess.MergedChannels)
        self.process.readyReadStandardOutput.connect(self._output)
        start_hidden_game(self.process, run, self._finished, self.status)
        self._selection()

    def _output(self) -> None:
        if self.process is None or self.rendering is None: return
        self.output += bytes(self.process.readAllStandardOutput()).decode("utf-8", "replace")
        lines = self.output.splitlines()
        done = next((p for p in map(reel.progress, reversed(lines)) if p is not None), None)
        if done is not None and not self.cancelled: self.status.setText(f"Exporting a video of {self.rendering.name}… {done} %")
        self.output = "\n".join(lines[-20:]) + "\n"  # (only the last lines matter)

    def _finished(self, code: int) -> None:
        self._output()
        run, entry = self.run, self.rendering
        self.process = None; self.run = None; self.rendering = None
        if run is None or entry is None: return
        reel.finish(run)
        if self.cancelled:
            text = f"Video of {entry.name} cancelled: nothing was kept."
        elif code == 0 and run.video.is_file():
            text = f"Video saved: {run.video}"
        else:
            text = f"Not exported (the game ended with code {code}). Its log is gamedata\\last_run.log beside skate 3.exe."
        self.status.setText(text); self.refresh()  # (the new video)
