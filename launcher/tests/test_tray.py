"""Settings > Launch > Keep running in the tray (user, 2026-12-31: "make it so you can turn off the launcher from going to tray please")."""
from __future__ import annotations

from PyQt5.QtCore import Qt
from PyQt5.QtWidgets import QApplication, QSystemTrayIcon

from backend.launcher import GameLauncher
from gui.main_window import MainWindow


def test_the_launcher_goes_to_the_tray_only_while_that_is_on(qtbot, services, monkeypatch) -> None:
    from backend.controllers import devices
    monkeypatch.setattr(devices, "WINDOWS", False)  # never the user's pads
    monkeypatch.setattr(QSystemTrayIcon, "isSystemTrayAvailable", staticmethod(lambda: True))
    monkeypatch.setattr(QSystemTrayIcon, "showMessage", lambda *a: None)
    monkeypatch.setattr(GameLauncher, "running", True)

    def opened() -> MainWindow:
        window = MainWindow(services); qtbot.addWidget(window); window.setAttribute(Qt.WA_DontShowOnScreen, True); window.show()
        return window
    window = opened()
    assert window.tray_box.isChecked() and window.tray.icon.isVisible() and not QApplication.quitOnLastWindowClosed()
    window.tray.hide_for_game(window); assert window.isHidden()
    window.show(); assert not window.close() and window.isHidden()  # (the game runs: hidden, not closed)

    window.show(); window.tray_box.setChecked(False)
    for window in (window, opened()):  # at once, and the next time it starts
        assert not window.tray_box.isChecked() and not window.tray.icon.isVisible() and QApplication.quitOnLastWindowClosed()
        window.tray.hide_for_game(window); assert window.isVisible()
    window.tray_box.setChecked(True); assert window.tray.icon.isVisible() and not QApplication.quitOnLastWindowClosed()
    window.tray_box.setChecked(False); assert window.close()
