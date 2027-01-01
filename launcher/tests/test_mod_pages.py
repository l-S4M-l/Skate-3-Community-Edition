"""A plugin mod's own page in the launcher (gui/mod_pages.py): in the sidebar while its mod is installed, only with a good signature."""
from __future__ import annotations

import json
import zipfile

import pytest
from PyQt5.QtWidgets import QPushButton

from backend import ed25519, plugin_signing
from backend.plugin_signing import format_plugin_signature
from backend.plugins import ALLOW_UNSIGNED_ENV
from conftest import PNG
from gui.main_window import MainWindow
from test_plugins import SEED, fake_dll

CODE = b"from PyQt5.QtWidgets import QLabel\nTITLE, ICON = 'Field Notes', 'map'\ndef page(folder): return QLabel(folder.name)\n"


@pytest.fixture(autouse=True)
def trusted_test_key(monkeypatch: pytest.MonkeyPatch) -> None:
    monkeypatch.setattr(plugin_signing, "TRUSTED_KEY", ed25519.public_key(SEED).hex())
    monkeypatch.delenv(ALLOW_UNSIGNED_ENV, raising=False)


def pack(path, mod_id="field-notes", version="1.0.0", code=CODE, signed=CODE):
    with zipfile.ZipFile(path, "w") as archive:
        archive.writestr("info.json", json.dumps({"id": mod_id, "name": mod_id, "version": version, "type": "plugin"})); archive.writestr("thumb.png", PNG)
        archive.writestr("mod/plugin.dll", fake_dll()); archive.writestr("mod/plugin.dll.sig", format_plugin_signature(fake_dll(), SEED))
        if code: archive.writestr("mod/launcher_page.py", code)
        if signed: archive.writestr("mod/launcher_page.py.sig", format_plugin_signature(signed, SEED, "launcher_page.py"))
    return path


def buttons(window): return [b.text() for b in window.ui.sidebar.findChildren(QPushButton) if b in [n for n, _ in window.nav]]


def test_the_page_is_there_while_its_mod_is(qtbot, services, tmp_path) -> None:
    window = MainWindow(services); qtbot.addWidget(window); before = buttons(window); pages = window.ui.pages.count()
    services.mods.install(pack(tmp_path / "a.sce")); services.mods.install(pack(tmp_path / "b.sce", "other-notes", code=CODE.replace(b"Field", b"Other"), signed=CODE.replace(b"Field", b"Other")))
    window.refresh(); window.refresh()
    assert sorted(set(buttons(window)) - set(before)) == ["Field Notes", "Other Notes"] and window.ui.pages.count() == pages + 2
    button = next(b for b, _ in window.nav if b.text() == "Field Notes"); button.click()
    assert window.ui.pages.currentWidget().text() == "field-notes" and button.isChecked() and not window.ui.homeButton.isChecked()
    services.mods.remove("field-notes", confirmed=True); window.refresh()
    assert window.ui.pages.currentIndex() == 1 and window.ui.pages.count() == pages + 1 and "Field Notes" not in [b.text() for b, _ in window.nav]
    next(b for b, _ in window.nav if b.text() == "Other Notes").click()
    assert window.ui.pages.currentWidget().text() == "other-notes"


def test_a_page_opens_with_the_launcher_and_changes_with_its_mod(qtbot, services, tmp_path) -> None:
    services.mods.install(pack(tmp_path / "a.sce")); window = MainWindow(services); qtbot.addWidget(window)
    assert "Field Notes" in buttons(window)
    newer = CODE.replace(b"Field Notes", b"Notes"); services.mods.install(pack(tmp_path / "b.sce", version="1.1.0", code=newer, signed=newer), replace=True); window.refresh()
    assert [b.text() for b, _ in window.nav][-1] == "Notes" and len(window.nav) == 12


@pytest.mark.parametrize("code, signed", [(CODE, None), (CODE + b"#", CODE), (b"TITLE = 1 / 0", b"TITLE = 1 / 0"), (None, None)])
def test_no_page_that_is_not_signed_or_does_not_work(qtbot, services, tmp_path, code, signed) -> None:
    services.mods.install(pack(tmp_path / "a.sce", code=code, signed=signed)); window = MainWindow(services); qtbot.addWidget(window)
    assert len(window.nav) == 11
