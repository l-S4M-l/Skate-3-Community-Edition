"""The Export Assets page: an Edit Skater item's model, by its alias or its item code, written
out by the game as a .glb or an .obj, or just its texture as a .png (backend/asset_export.py)."""
from __future__ import annotations

from pathlib import Path
from typing import Callable

from PyQt5.QtCore import QProcess, QTimer, QUrl
from PyQt5.QtGui import QDesktopServices
from PyQt5.QtWidgets import QComboBox, QFileDialog, QHBoxLayout, QStyledItemDelegate, QWidget

from backend import asset_export as ae
from backend.cosmetics import MODEL_ALIASES
from backend.errors import LauncherError
from .reel_page import Note, button, chosen, column, game_note, page_layout
from .widgets import SettingsCard, section_title, setting_row, start_hidden_game


class ExportAssetsPage(QWidget):
    def __init__(self, executable: Callable[[], str], work: Path):
        super().__init__()
        self.executable = executable; self.work = work; self.process: QProcess | None = None; self.run: ae.ExportRun | None = None
        self.timed_out = False
        self.last_folder = Path.home() / "Desktop" if (Path.home() / "Desktop").is_dir() else Path.home()
        layout = page_layout(self, "EXPORT ASSETS", "Writes an Edit Skater item's model out of your game data, for Blender and the like: the part as it is worn, "
                       "its texture with it.")

        self.item_box = QComboBox(); self.item_box.setEditable(True); self.item_box.setInsertPolicy(QComboBox.NoInsert)
        self.item_box.setItemDelegate(QStyledItemDelegate(self.item_box))  # (an editable box's own delegate ignores the style sheet's row height)
        for alias in ae.aliases():
            self.item_box.addItem(alias); self.item_box.setItemData(self.item_box.count() - 1, MODEL_ALIASES[alias], 3)  # 3: Qt.ToolTipRole
        self.item_box.setCurrentIndex(-1); self.item_box.setEditText("")
        self.item_box.lineEdit().setPlaceholderText("skateboard, cigarette, backpack…  or  0x534db85e61ad51b2:0x000023f003e38817")
        self.format_box = QComboBox()
        for key, text in ae.FORMATS.items(): self.format_box.addItem(text, key)
        self.export_button = button("Export…", "export", self.export, "primary")
        self.open_button = button("Open folder", "folder", self.open_folder); self.open_button.setVisible(False)
        self.item_box.lineEdit().returnPressed.connect(self.export)

        body = column(layout, 676)  # the rows' text stops at 640 (+ their margins): a wider card would centre it
        self.game_note = game_note(body)
        body.addWidget(section_title("Item"))
        card = SettingsCard()
        card.add_row(setting_row("Alias or item code", "Pick an alias, or paste the code Edit Skater copies with Ctrl+C "
                                 "(0x<model>:0x<variant>; the variant picks the texture). A Skate 1 / Skate 2 item needs that "
                                 "game set up.", self.item_box, below=True))
        card.add_row(setting_row("Format", "GLB and OBJ write the texture as a .png beside the model; PNG writes just the texture.", self.format_box))
        body.addWidget(card)
        buttons = QHBoxLayout(); buttons.setSpacing(8)
        buttons.addWidget(self.export_button); buttons.addWidget(self.open_button); buttons.addStretch(1)
        body.addLayout(buttons)
        self.status = Note(); body.addWidget(self.status.box); layout.addStretch(1)
        self.timer = QTimer(self); self.timer.setSingleShot(True); self.timer.timeout.connect(self._timed_out)

    def _ready(self) -> bool:
        """No game chosen: the note says so and the main button is off."""
        ready = chosen(self.executable())
        self.game_note.box.setVisible(not ready); self.export_button.setEnabled(ready and self.process is None)
        return ready

    def showEvent(self, event) -> None:  # noqa: N802 (Qt)
        super().showEvent(event); self._ready()

    def export(self) -> None:
        if self.process is not None or not self._ready(): return
        fmt = self.format_box.currentData()
        try:
            item = ae.normalise_item(self.item_box.currentText())
        except LauncherError as exc:
            self.status.setText(str(exc), "bad"); return
        name = ae.file_name(item, fmt)
        filters = {"glb": "GLB models (*.glb)", "obj": "OBJ models (*.obj)", "png": "PNG images (*.png)"}[fmt]
        path, _ = QFileDialog.getSaveFileName(self, "Export the item", str(self.last_folder / name), filters)
        if not path: return
        self.last_folder = Path(path).parent
        try:
            run = ae.export_run(Path(self.executable()), item, fmt, Path(path), self.work)
        except LauncherError as exc:
            self.status.setText(str(exc), "bad"); return
        self.run = run; self.timed_out = False; self.open_button.setVisible(False); self.export_button.setEnabled(False)
        self.status.setText(f"Exporting {item}…", "working")
        self.process = QProcess(self); self.timer.start(ae.TIMEOUT_MS)
        start_hidden_game(self.process, run, self._finished, self.status)

    def _finished(self, code: int) -> None:
        self.timer.stop()
        run = self.run; self.process = None; self.export_button.setEnabled(True)
        if run is None: return
        ok, text = ae.read_report(run, code)
        if self.timed_out: ok, text = False, "the game took too long and was stopped."
        self.status.setText(("Exported " if ok else "Not exported: ") + text, "done" if ok else "bad")
        self.open_button.setVisible(ok)

    def _timed_out(self) -> None:
        if self.process is not None:
            self.timed_out = True
            self.process.kill()

    def open_folder(self) -> None:
        if self.run is not None: QDesktopServices.openUrl(QUrl.fromLocalFile(str(self.run.out.parent)))
