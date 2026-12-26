"""The Custom Maps page: the maps in the game's maps folder; map packs (.s3map) installed there, or removed (to the Recycle Bin, after
asking). backend/custom_maps.py."""
from __future__ import annotations

import datetime
from pathlib import Path
from typing import Callable

from PyQt5.QtCore import QFile, Qt
from PyQt5.QtWidgets import QFileDialog, QHBoxLayout, QListView, QListWidget, QListWidgetItem, QMessageBox, QWidget

from backend import custom_maps
from backend.errors import LauncherError
from .mod_cards import PROFILE_DETAIL, PROFILE_NAME, ProfileDelegate
from .saved_skaters_page import NO_GAME, EmptyState, Note, button, chosen, page_layout


class CustomMapsPage(QWidget):
    def __init__(self, executable: Callable[[], str], work: Callable):
        """`work`: MainWindow._work (function, success), which runs the function off the window's thread."""
        super().__init__()
        self.executable = executable; self.work = work
        layout = page_layout(self, "CUSTOM MAPS", "Maps made by players. Install a map pack (.s3map), or drop it anywhere on this window. In the game they are in "
                             "Challenge Map > Locations. Online you meet the players who have the same map.")
        self.list = QListWidget(); self.list.setObjectName("mapList")
        self.list.setItemDelegate(ProfileDelegate(self.list, "map")); self.list.setMouseTracking(True); self.list.viewport().setAttribute(Qt.WA_Hover, True)
        self.list.setUniformItemSizes(True); self.list.setVerticalScrollMode(QListView.ScrollPerPixel)
        self.list.setHorizontalScrollBarPolicy(Qt.ScrollBarAlwaysOff)
        self.list.itemSelectionChanged.connect(self._selection)
        self.empty = EmptyState()
        layout.addWidget(self.list, 1); layout.addWidget(self.empty, 1); self.empty.hide()
        self.install_button = button("Install Map…", "import", self.choose_install, "primary")
        self.remove_button = button("Remove…", "trash", self.choose_remove, "danger")
        self.refresh_button = button("Refresh", "refresh", self.refresh)
        buttons = QHBoxLayout(); buttons.setSpacing(8)
        buttons.addWidget(self.install_button); buttons.addWidget(self.remove_button); buttons.addStretch(1); buttons.addWidget(self.refresh_button)
        layout.addLayout(buttons)
        self.status = Note(); layout.addWidget(self.status.box)

    def folder(self) -> Path:
        return custom_maps.maps_folder(Path(self.executable()))

    def showEvent(self, event) -> None:  # noqa: N802 (Qt)
        super().showEvent(event); self.refresh()

    def refresh(self) -> None:
        selected = self._selected()
        self.list.clear()
        maps = custom_maps.list_maps(self.folder()) if self.executable() else []
        for entry in maps:
            kind = "Map pack" if entry.path.suffix.lower() == custom_maps.PACK else "Blender file"
            detail = f"{kind}   ·   {entry.size / 1e6:.1f} MB   ·   {datetime.date.fromtimestamp(entry.written)}"
            item = QListWidgetItem(entry.name); item.setData(Qt.UserRole, entry.path); item.setToolTip(str(entry.path))
            item.setData(PROFILE_NAME, entry.name); item.setData(PROFILE_DETAIL, detail); item.setData(Qt.AccessibleTextRole, f"{entry.name}, {detail}")
            self.list.addItem(item)
            if entry.path == selected: item.setSelected(True)
        self.list.setVisible(bool(maps)); self.empty.setVisible(not maps)
        if not chosen(self.executable()):
            self.empty.say("folder", "No game chosen", NO_GAME)
        else:
            self.empty.say("map", "No custom maps yet", "Install a map pack (.s3map), or drop one on this window.")
        self._selection()

    def _selected(self) -> Path | None:
        items = self.list.selectedItems()
        return items[0].data(Qt.UserRole) if items else None

    def _selection(self) -> None:
        path = self._selected(); blend = path is not None and path.suffix.lower() != custom_maps.PACK
        self.install_button.setEnabled(chosen(self.executable())); self.remove_button.setEnabled(path is not None and not blend)
        self.remove_button.setToolTip("A Blender file can be the only copy of its map: delete it in its own folder." if blend else "")

    # ---- install: asked once about the maps that are there already, then copied
    def choose_install(self) -> None:
        paths, _ = QFileDialog.getOpenFileNames(self, "Install map packs", "", f"Skate 3 map packs (*{custom_maps.PACK})")
        if paths: self.install([Path(p) for p in paths])

    def install(self, packs: list[Path]) -> None:
        if not chosen(self.executable()):
            self.status.setText(NO_GAME, "warn"); return
        copies: dict[Path, Path] = {}; installed: list[str] = []; problems: list[str] = []
        for pack in packs:
            try:
                copies[custom_maps.target_for(pack, self.folder())] = pack
            except (LauncherError, OSError) as exc:
                problems.append(str(exc))
        there = [target for target in copies if target.exists()]
        if there and QMessageBox.question(self, "Replace installed maps", f"Already installed: {', '.join(t.stem for t in there)}.\n\n"
                                          f"Replace {'it' if len(there) == 1 else 'them'}?") != QMessageBox.Yes:
            for target in there: del copies[target]
        if not copies and not problems: return

        def copy() -> None:
            for target, pack in copies.items():
                try:
                    custom_maps.install(pack, target); installed.append(target.stem)
                except OSError as exc:
                    problems.append(str(exc))

        def done(_: object) -> None:
            self.refresh()
            text = [f"Installed {', '.join(installed)}. In the game: Challenge Map > Locations (restart the game if it is open)."] if installed else []
            text += [f"Not installed: {problem}" for problem in problems]
            self.status.setText("\n".join(text), "done" if not problems else "warn" if installed else "bad")
        self.status.setText("Installing…", "working"); self.work(copy, done)

    # ---- remove: a pack, never a .blend (it can be the map maker's one copy, in a linked folder), and only to the Recycle Bin
    trash = staticmethod(lambda path: QFile.moveToTrash(path)[0])

    def choose_remove(self) -> None:
        path = self._selected()
        if path is None or QMessageBox.question(self, "Remove a map", f"Remove {path.stem} from the game?\n\nIt goes to the Recycle Bin.",
                                                QMessageBox.Yes | QMessageBox.No, QMessageBox.No) != QMessageBox.Yes: return
        if self.trash(str(path)):
            self.status.setText(f"Removed {path.stem}: it is in the Recycle Bin.", "done")
        else:
            self.status.setText(f"Not removed: Windows could not move {path} to the Recycle Bin. Close the game if it is open, or delete the file yourself.", "bad")
        self.refresh()
