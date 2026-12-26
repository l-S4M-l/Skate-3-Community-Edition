"""The CFSS Importer page: an old RPCS3 skater package (.cfss) as a cosmetics pack (installed and enabled here) and a Swap Skater setup
named after the file (backend/cfss.py)."""
from __future__ import annotations

from pathlib import Path
from typing import Callable

from PyQt5.QtCore import QProcess, QTimer
from PyQt5.QtWidgets import QFileDialog, QHBoxLayout, QWidget

from backend import cfss
from backend.errors import LauncherError
from .reel_page import Note, button, chosen, column, game_note, page_layout
from .widgets import start_hidden_game


class CfssImporterPage(QWidget):
    def __init__(self, executable: Callable[[], str], install: Callable[[Path], str], work: Path):
        super().__init__()
        self.executable = executable; self.install = install; self.work = work
        self.process: QProcess | None = None; self.run: cfss.CfssRun | None = None; self.timed_out = False
        self.last_folder = Path.home()
        layout = page_layout(self, "CFSS IMPORTER", "Brings in a .cfss skater package from RPCS3: its textures become custom cosmetics (a pack "
                       "installed and enabled in Mods), and its player 1 skater becomes a Swap Skater with the file's name, wearing them "
                       "(Career > Edit Skaters > Swap Skater). Importing the same file again replaces both.")
        body = column(layout, 676)
        self.game_note = game_note(body)
        self.import_button = button("Import .cfss…", "import", self.choose, "primary")
        buttons = QHBoxLayout(); buttons.addWidget(self.import_button); buttons.addStretch(1)
        body.addLayout(buttons)
        self.status = Note(); body.addWidget(self.status.box); layout.addStretch(1)
        self.timer = QTimer(self); self.timer.setSingleShot(True); self.timer.timeout.connect(self._timed_out)

    def _ready(self) -> bool:
        """No game chosen: the note says so and the main button is off."""
        ready = chosen(self.executable())
        self.game_note.box.setVisible(not ready); self.import_button.setEnabled(ready and self.process is None)
        return ready

    def showEvent(self, event) -> None:  # noqa: N802 (Qt)
        super().showEvent(event); self._ready()

    def choose(self) -> None:
        path, _ = QFileDialog.getOpenFileName(self, "Import a skater package", str(self.last_folder), "Skater packages (*.cfss);;All files (*)")
        if path: self.import_file(Path(path))

    def import_file(self, path: Path) -> None:
        if self.process is not None or not self._ready(): return
        self.last_folder = path.parent
        try:
            self.work.mkdir(parents=True, exist_ok=True)
            run = cfss.import_run(Path(self.executable()), path, self.work)
        except (LauncherError, OSError) as exc:
            self.status.setText(str(exc), "bad"); return
        self.run = run; self.timed_out = False; self.import_button.setEnabled(False)
        self.status.setText(f"Importing {path.name}…", "working")
        self.process = QProcess(self); self.timer.start(cfss.TIMEOUT_MS)
        start_hidden_game(self.process, run, self._finished, self.status)

    def _finished(self, code: int) -> None:
        self.timer.stop()
        run = self.run; self.process = None; self.import_button.setEnabled(True)
        if run is None: return
        try:
            ok, text = cfss.read_report(run, code)
            if self.timed_out: ok, text = False, "the game took too long and was stopped."
            if ok: text = f"Imported {text}.\n{self.install(run.pack)}"; state = "done"
            else: text = "Not imported: " + text; state = "bad"
        except (LauncherError, OSError, ValueError) as exc:
            text = f"Not imported: {exc}"; state = "bad"
        finally:
            cfss.finish(run)
        self.status.setText(text, state)

    def _timed_out(self) -> None:
        if self.process is not None:
            self.timed_out = True
            self.process.kill()
