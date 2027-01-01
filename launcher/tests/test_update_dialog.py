"""The update prompt, its progress window and the Settings rows (gui/update_dialog.py, MainWindow ==== updates ====)."""
from __future__ import annotations

from dataclasses import replace
from pathlib import Path

from PyQt5.QtCore import QSize, Qt, QUrl
from PyQt5.QtGui import QImage, QTextDocument
from PyQt5.QtWidgets import QLabel, QTextBrowser, QWidget

from backend.release_signing import GAME_NAME, LAUNCHER_NAME
from backend.updater import CheckResult, UpdateCancelled, UpdateError, parse_releases
from gui.main_window import MainWindow
from gui.update_dialog import UpdateProgressDialog, UpdatePromptDialog
from tests.test_updater import api_release


def result(status: str = "update") -> CheckResult:
    old, _ = api_release("v.0.1.9", "111111", "2026-12-01T00:00:00Z", b"L1", b"G1")
    new, _ = api_release("v.0.2.0", "222222", "2026-12-08T00:00:00Z", b"L2", b"G2", signed="notes")
    releases = parse_releases([old, new])
    return CheckResult(status, releases[0], (LAUNCHER_NAME, GAME_NAME), releases[1] if status == "update" else None)


def test_prompt_buttons_and_notes(qtbot):
    for button, choice in (("update_button", "update"), ("later_button", "later"), ("skip_button", "skip")):
        dialog = UpdatePromptDialog(result()); qtbot.addWidget(dialog)
        qtbot.mouseClick(getattr(dialog, button), Qt.LeftButton)
        assert dialog.choice == choice
    dialog = UpdatePromptDialog(result()); qtbot.addWidget(dialog)
    notes = dialog.findChild(QTextBrowser).toPlainText()
    assert "playtest build 222222" in notes and "sce-release-signature" not in notes
    head = dialog.findChild(QLabel).text()
    assert "build 222222 (v.0.2.0) is out" in head and "You have build 111111" in head
    unknown = UpdatePromptDialog(result("unknown")); qtbot.addWidget(unknown)
    assert "not a GitHub release" in unknown.findChild(QLabel).text()


def test_a_release_shows_no_pictures_and_only_words_in_its_name(qtbot, tmp_path):
    """The notes and the name come before the signature is checked: neither may make the launcher open a picture."""
    picture = QImage(64, 64, QImage.Format_RGB32); picture.fill(Qt.red); picture.save(str(tmp_path / "a.png"))
    address = QUrl.fromLocalFile(str(tmp_path / "a.png"))
    found = result()
    release = replace(found.latest, build_id="", name=f'<img src="{address.toString()}">', notes=f"![x]({address.toString()}) [page](https://example.com) notes")
    dialog = UpdatePromptDialog(replace(found, latest=release)); qtbot.addWidget(dialog)
    notes = dialog.findChild(QTextBrowser)
    assert notes.loadResource(QTextDocument.ImageResource, address).size() == QSize(1, 1) and "notes" in notes.toPlainText()
    assert notes.document().idealWidth() < 200 and "&lt;img" in dialog.findChild(QLabel).text()


def test_progress_cancel(qtbot):
    dialog = UpdateProgressDialog(result()); qtbot.addWidget(dialog)
    dialog.set_progress("skate 3.exe", 41_000_000, 82_000_000)
    assert dialog.bar.value() == 500 and "41 / 82 MB" in dialog.label.text()
    dialog.reject()  # Esc
    assert dialog.is_cancelled() and not dialog.cancel_button.isEnabled()
    dialog.set_progress("", 0, 0)
    assert dialog.label.text() == "Installing ..."


def test_settings_rows(qtbot, services):
    window = MainWindow(services); qtbot.addWidget(window)
    assert window.auto_update_box.isChecked() and window.rollback_row.isHidden()
    for query in ("roll back", "update", ""):  # the search brings no hidden row back
        window.settings_search.setText(query)
        assert window.rollback_row.isHidden()
    window.auto_update_box.setChecked(False)
    assert services.settings.get("updates.check_on_launch") is False
    assert not window.updater.check_on_launch()  # also: python main.py is never a built launcher


def test_an_update_asked_in_the_game_always_ends_in_the_game(qtbot, services, monkeypatch):
    """The game closed itself for Check for Updates > Yes: a release with no signature yet, a failed download and a cancelled one each
    say so and start it again, and an update this launcher had found meanwhile is not asked about a second time."""
    from PyQt5.QtWidgets import QMessageBox
    window = MainWindow(services); qtbot.addWidget(window)
    played, said = [], []
    monkeypatch.setattr(window, "launch_game", lambda: played.append(1))
    monkeypatch.setattr(QMessageBox, "information", lambda *args: said.append(args[2]))
    monkeypatch.setattr(window, "_update_failed", lambda text, page: said.append(text))

    def work_now(work, done, failed):
        try: value = work()
        except Exception as error: failed(error)
        else: done(value)

    monkeypatch.setattr(window, "_work", work_now)
    from gui.update_dialog import UpdatePromptDialog
    window._pending_update = result(); prompt = UpdatePromptDialog(result(), window); prompt.show()
    monkeypatch.setattr(window.updater, "check", lambda force=False: result("unsigned"))
    window.update_and_play()
    assert len(played) == 1 and "cannot be installed yet" in said[0] and "not signed yet" in window.update_status.text()
    assert window._pending_update is None and not prompt.isVisible() and prompt.choice == "later"
    window._offer_pending_update()  # the game's exit was half a second ago: nothing left to ask
    monkeypatch.setattr(window.updater, "check", lambda force=False: result())
    monkeypatch.setattr(window.updater, "previous", lambda: {"build_id": "5"})  # a half-done update: the old game was kept
    for error in (UpdateError("offline", "no connection"), UpdateCancelled()):
        def download(*_args, error=error): raise error
        monkeypatch.setattr(window.updater, "download", download)
        window.update_and_play()
    assert len(played) == 3 and said[1:] == ["no connection"]
    assert not window.rollback_row.isHidden() and "build 5" in window.rollback_button.text()


def test_launch_rows_keep_their_height(qtbot, services):
    """The Updates row was squashed once the Roll back row showed (user, 2026-12-23): even in the smallest window every row of
    Settings > Launch keeps the height it needs (the tab scrolls)."""
    window = MainWindow(services); qtbot.addWidget(window)
    window.setStyleSheet((Path(__file__).parents[1] / "assets" / "styles" / "main.qss").read_text(encoding="utf-8"))
    window.setAttribute(Qt.WA_DontShowOnScreen); window.show()
    window.rollback_row.show()
    window.update_status.setText("This folder's build is not a GitHub release. Latest: playtest build 222222 (v.0.2.0)")
    window.navigate(window.SETTINGS_PAGE); window.ui.settingsTabs.setCurrentIndex(1)
    window.resize(1, 1); qtbot.wait(50)  # the smallest size the window allows
    rows = [row for row in window.ui.settingsTabs.currentWidget().findChildren(QWidget, "settingRow") if row.isVisible()]
    assert len(rows) == 8
    for row in rows:
        assert row.height() >= max(row.minimumSizeHint().height(), row.heightForWidth(row.width()))
