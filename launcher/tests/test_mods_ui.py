from __future__ import annotations

import base64
import html
import threading
from dataclasses import replace

import pytest
from PyQt5.QtCore import QMimeData, QPoint, QPointF, Qt, QUrl
from PyQt5.QtGui import QDragEnterEvent, QDropEvent, QImage
from PyQt5.QtWidgets import QApplication, QFileDialog, QLabel, QMessageBox, QToolTip

from conftest import PNG, make_sce
from gui.main_window import MainWindow
from gui.widgets import WheelGuard, read_picture


def _answer(monkeypatch, *answers: bool) -> list[tuple[str, str]]:
    """The window's questions (title, text), answered in turn; one it was not told of fails."""
    asked, left = [], list(answers)
    monkeypatch.setattr(MainWindow, "_ask", lambda self, title, text, *buttons: asked.append((title, text)) or left.pop(0))
    return asked


def _on(services) -> set[str]:
    return set(services.profiles.get("default").enabled_mods)


def test_import_takes_several_packages_at_once(qtbot, services, tmp_path, monkeypatch) -> None:
    window = MainWindow(services); qtbot.addWidget(window)
    asked = _answer(monkeypatch, True)
    files = [make_sce(tmp_path / f"pick{i}.sce", mod_id=f"pick_{i}") for i in range(2)]
    monkeypatch.setattr(QFileDialog, "getOpenFileNames", lambda *a, **k: ([str(f) for f in files], ""))
    window.import_mod()
    qtbot.waitUntil(window.ui.importModButton.isEnabled, timeout=5000)
    assert {"pick_0", "pick_1"} <= set(services.mods.list())
    assert len(asked) == 1 and "Pick 0" in asked[0][1] and "Pick 1" in asked[0][1] and _on(services) == {"pick_0", "pick_1"}
    monkeypatch.setattr(QFileDialog, "getOpenFileNames", lambda *a, **k: ([], ""))
    window.import_mod()  # cancelled: nothing queued
    assert window.ui.importModButton.isEnabled()


def test_dropping_packages_shows_the_overlay_and_installs_each(qtbot, services, tmp_path, monkeypatch) -> None:
    window = MainWindow(services); qtbot.addWidget(window)
    asked = _answer(monkeypatch, False)
    files = [make_sce(tmp_path / f"drop{i}.sce", mod_id=f"drop_{i}") for i in range(3)]
    mime = QMimeData(); mime.setUrls([QUrl.fromLocalFile(str(f)) for f in files] + [QUrl.fromLocalFile(str(tmp_path / "notes.txt"))])
    window.dragEnterEvent(QDragEnterEvent(QPoint(5, 5), Qt.CopyAction, mime, Qt.LeftButton, Qt.NoModifier))
    assert window.drop_overlay.isVisibleTo(window) and window.drop_overlay.text() == "Drop mods, maps or demos here to add them"
    window.dropEvent(QDropEvent(QPointF(5, 5), Qt.CopyAction, mime, Qt.LeftButton, Qt.NoModifier))
    assert not window.drop_overlay.isVisibleTo(window)
    qtbot.waitUntil(window.ui.importModButton.isEnabled, timeout=5000)
    assert {"drop_0", "drop_1", "drop_2"} <= set(services.mods.list())
    assert len(asked) == 1 and not _on(services)  # "Leave off"


@pytest.mark.parametrize("version, title, yes", [("2.0.0", "Update mod", True), ("2.0.0", "Update mod", False), ("1.5.0", "Same version", False),
                                                 ("1.5.0", "Same version", True), ("1.0.0", "Older version", False), ("1.0.0", "Older version", True)])
def test_an_installed_mod_is_asked_about_by_its_versions(qtbot, services, tmp_path, monkeypatch, version, title, yes) -> None:
    services.mods.install(make_sce(tmp_path / "had.sce", version="1.5.0")); services.mods.set_enabled("test_mod", "default", True)
    window = MainWindow(services); qtbot.addWidget(window)
    asked = _answer(monkeypatch, yes)
    window._install_mods([make_sce(tmp_path / "file.sce", version=version)])
    qtbot.waitUntil(window.ui.importModButton.isEnabled, timeout=5000)
    assert [a[0] for a in asked] == [title] and "Test Mod" in asked[0][1] and "1.5.0" in asked[0][1] and version in asked[0][1]
    assert services.mods.get("test_mod").version == (version if yes else "1.5.0") and _on(services) == {"test_mod"}
    if yes: assert window.ui.pages.currentIndex() == window.MODS_PAGE and f"v{version}" in window.ui.detailMeta.text()


def test_play_waits_for_an_import(qtbot, services, tmp_path, monkeypatch) -> None:
    window = MainWindow(services); qtbot.addWidget(window)
    told, started = [], []
    monkeypatch.setattr(QMessageBox, "information", lambda *a: told.append(a[1])); monkeypatch.setattr(services.launcher, "launch", lambda *a, **k: started.append(a))
    window._install_queue.append(tmp_path / "big.sce")
    window.launch_game()
    assert told == ["Still importing"] and not started and window.ui.playButton.isEnabled()


def test_a_long_import_shows_its_progress(qtbot, services, tmp_path, monkeypatch) -> None:
    window = MainWindow(services); qtbot.addWidget(window)
    go_on = threading.Event()
    def slow(path, replace=False, progress=None):
        progress("Checking", 7_000_000_000, 7_000_000_000)  # more bytes than a 32-bit signal holds
        progress("Installing", 3_500_000_000, 7_000_000_000)
        assert go_on.wait(10)
    monkeypatch.setattr(services.mods, "install_path", slow)
    window._install_mods([tmp_path / "big.sce"])
    qtbot.waitUntil(window.install_bar.isVisible, timeout=5000)
    assert window.install_bar.value() == 50 and window.install_bar.labelText() == "Installing big.sce: 3500 / 7000 MB"
    go_on.set()
    qtbot.waitUntil(window.ui.importModButton.isEnabled, timeout=5000)
    assert not window.install_bar.isVisible()


def _installed_window(qtbot, services, tmp_path) -> MainWindow:
    services.mods.install(make_sce(tmp_path / "quick-toggle.sce", mod_id="quick_toggle"))
    window = MainWindow(services)
    qtbot.addWidget(window)
    return window


def test_a_mods_website_is_a_link_only_to_a_web_page(qtbot, services, tmp_path, monkeypatch) -> None:
    window = _installed_window(qtbot, services, tmp_path)
    mod, card = services.mods.get("quick_toggle"), next(i for i in map(window.ui.modList.item, range(window.ui.modList.count())) if i.data(Qt.UserRole) == "quick_toggle")
    for website, link in (("https://example.com/a?b=1&c", True), ("file:///C:/Windows/notepad.exe", False), ("mod/run.exe", False), ("\\\\server\\x.exe", False)):
        monkeypatch.setattr(services.mods, "get", lambda mod_id, website=website: replace(mod, website=website))
        window.show_mod(card)
        text = window.ui.detailInfo.text()
        assert html.escape(website) in text and ("href" in text) == link


def test_a_shared_picture_is_read_as_its_own_kind_only(tmp_path) -> None:
    """Qt goes by the content whatever a file is called: a WebP picture named thumb.png reached its old WebP reader."""
    webp = base64.b64decode("UklGRhoAAABXRUJQVlA4TA0AAAAvAAAAEAcQERGIiP4HAA==")
    named_png = tmp_path / "thumb.png"; named_png.write_bytes(webp)
    good = tmp_path / "good.png"; good.write_bytes(PNG)
    assert not QImage(str(named_png)).isNull()  # (Qt alone takes it)
    assert read_picture(str(named_png), b"png", b"jpg").isNull() and read_picture(webp, b"jpg").isNull() and read_picture(b"", b"jpg").isNull()
    assert not read_picture(str(good), b"jpg", b"png").isNull() and not read_picture(PNG, b"png").isNull()


def test_words_out_of_a_shared_file_stay_words(qtbot, tmp_path) -> None:
    """A label, a message box and a tooltip show a name with a tag in it as it is: Qt opened the picture it names."""
    picture = QImage(300, 300, QImage.Format_RGB32); picture.fill(Qt.red); picture.save(str(tmp_path / "a.png"))
    text = f'<img src="{QUrl.fromLocalFile(str(tmp_path / "a.png")).toString()}">'
    guard = WheelGuard(); QApplication.instance().installEventFilter(guard)
    try:
        label = QLabel(text); box = QMessageBox(QMessageBox.Warning, "x", text); marked = QLabel("<b>x</b>"); marked.setTextFormat(Qt.RichText)
        qtbot.addWidget(label); qtbot.addWidget(box); qtbot.addWidget(marked)
        for widget in (label, marked, box.findChild(QLabel, "qt_msgbox_label")): widget.ensurePolished()  # (as when shown: a box cannot be, offscreen)
        assert label.textFormat() == box.textFormat() == Qt.PlainText and label.sizeHint().height() < 100 and marked.textFormat() == Qt.RichText
        QToolTip.showText(label.mapToGlobal(QPoint(1, 1)), text, label)
        assert [w.textFormat() for w in QApplication.topLevelWidgets() if w.inherits("QTipLabel")] == [Qt.PlainText]
    finally:
        QToolTip.hideText(); QApplication.instance().removeEventFilter(guard)


def test_mod_card_checkbox_toggles_the_mod(qtbot, services, tmp_path) -> None:
    window = _installed_window(qtbot, services, tmp_path)
    item = window.ui.modList.item(0)

    assert item.flags() & Qt.ItemIsUserCheckable
    assert item.checkState() == Qt.Unchecked

    item.setCheckState(Qt.Checked)
    profile = services.profiles.get(services.settings.get("active_profile"))
    assert "quick_toggle" in profile.enabled_mods
    assert window.ui.modList.item(0).checkState() == Qt.Checked

    window.ui.modList.item(0).setCheckState(Qt.Unchecked)
    profile = services.profiles.get(services.settings.get("active_profile"))
    assert "quick_toggle" not in profile.enabled_mods
    assert window.ui.modList.item(0).checkState() == Qt.Unchecked


def test_uninstall_clears_and_collapses_mod_details(qtbot, services, tmp_path) -> None:
    window = _installed_window(qtbot, services, tmp_path)
    item = window.ui.modList.item(0)
    window.ui.modList.setCurrentItem(item)
    window.ui.modDetails.setMaximumWidth(360)

    assert window.selected_mod == "quick_toggle"
    assert window.ui.removeModButton.isEnabled()

    window.remove_mod()

    assert window.ui.modList.count() == 0
    assert window.selected_mod == ""
    assert window.ui.modDetails.maximumWidth() == 0
    assert window.ui.detailTitle.text() == "Select a mod to inspect it"
    assert not window.ui.toggleModButton.isEnabled()
    assert not window.ui.removeModButton.isEnabled()


# ---------------------------------------------------------------------------------------------------- the cards (2026-11-28)
CONFIG = """max_fps = 300
[mods]
# Graphics Overhaul: dynamic lighting and shadows.
graphics_overhaul = on
# Media Controls: the game's music controls play your own music.
media_controls = off
# Clean Replays: unlisted in the game, so no card (UNLISTED_BUILTIN_MODS).
clean_replays = on
# Skater Trail: taken out of the game; an older config.ini still has it until the game's next start.
skater_trail = off
"""


def _game_window(qtbot, services, tmp_path, monkeypatch) -> MainWindow:
    """A window on a game folder whose config.ini has two built-in mods, plus one installed mod; shown off screen, no pads."""
    from backend.controllers import devices
    monkeypatch.setattr(devices, "WINDOWS", False)
    game = tmp_path / "game"
    (game / "gamedata").mkdir(parents=True)
    (game / "skate 3.exe").write_bytes(b"MZ")
    (game / "gamedata" / "config.ini").write_text(CONFIG, encoding="utf-8")
    settings = services.settings.load(); settings["game"]["executable"] = str(game / "skate 3.exe"); services.settings.save(settings)
    window = _installed_window(qtbot, services, tmp_path)
    window.setAttribute(Qt.WA_DontShowOnScreen, True)
    window.resize(1300, 800); window.show(); window.navigate(1)
    qtbot.wait(50)
    return window


def _ids(window) -> list[str]:
    return [window.ui.modList.item(i).data(Qt.UserRole) for i in range(window.ui.modList.count())]


def test_cards_name_the_game_s_own_mods_and_the_filters_pick_them(qtbot, services, tmp_path, monkeypatch) -> None:
    from gui.mod_cards import ROLE_BADGE, ROLE_SUMMARY
    window = _game_window(qtbot, services, tmp_path, monkeypatch)
    assert _ids(window) == ["builtin:graphics_overhaul", "builtin:media_controls", "quick_toggle"]
    first = window.ui.modList.item(0)
    assert first.text() == "Graphics Overhaul" and first.data(ROLE_BADGE) == "BUILT IN"
    assert first.data(ROLE_SUMMARY) == "Dynamic lighting and shadows."
    assert window.ui.modsPageCount.text() == "1 of 3 on"
    window.ui.modFilterBuiltin.click(); assert _ids(window) == ["builtin:graphics_overhaul", "builtin:media_controls"]
    window.ui.modFilterInstalled.click(); assert _ids(window) == ["quick_toggle"]
    window.ui.modFilterEnabled.click(); assert _ids(window) == ["builtin:graphics_overhaul"]
    window.ui.modFilterAll.click(); window.ui.modSearch.setText("music"); assert _ids(window) == ["builtin:media_controls"]


def test_the_card_switch_turns_a_mod_on_without_opening_it(qtbot, services, tmp_path, monkeypatch) -> None:
    window = _game_window(qtbot, services, tmp_path, monkeypatch)
    view = window.ui.modList

    def click_switch(row: int) -> None:
        rect = view.visualRect(view.model().index(row, 0))
        switch = window.mod_delegate.switch_rect(window.mod_delegate._card(type("O", (), {"rect": rect})()))
        qtbot.mouseClick(view.viewport(), Qt.LeftButton, pos=switch.center().toPoint())

    click_switch(2)  # the installed mod: on in the profile
    assert "quick_toggle" in services.profiles.get(services.settings.get("active_profile")).enabled_mods
    assert window.selected_mod == "" and window.ui.modDetails.maximumWidth() == 0  # the details stay shut
    click_switch(1)  # a built-in mod: on in config.ini [mods]
    assert "media_controls = on" in (tmp_path / "game" / "gamedata" / "config.ini").read_text(encoding="utf-8")
    assert window.ui.modsPageCount.text() == "3 of 3 on"


def test_weather_is_greyed_out_without_the_graphics_overhaul(qtbot, services, tmp_path, monkeypatch) -> None:
    from gui.mod_cards import ROLE_SUBTITLE
    monkeypatch.setitem(globals(), "CONFIG", "[mods]\n# Graphics Overhaul: lighting.\ngraphics_overhaul = off\n# Weather: snow and rain.\nweather = on\n")
    window = _game_window(qtbot, services, tmp_path, monkeypatch)
    (tmp_path / "game" / "gamedata" / "weather" / "mine").mkdir(parents=True)  # the player's own Weather pack (no launcher marker)
    window.refresh_mods()
    view = window.ui.modList
    assert _ids(window)[:2] == ["builtin:graphics_overhaul", "builtin:weather"]
    assert view.item(1).data(ROLE_SUBTITLE) == "Needs Graphics Overhaul"
    qtbot.mouseClick(view.viewport(), Qt.LeftButton, pos=view.visualRect(view.model().index(1, 0)).center())
    assert window.selected_mod == "builtin:weather" and not window.ui.toggleModButton.isEnabled()
    assert window.ui.detailMeta.text().startswith("Needs Graphics Overhaul (greyed out")
    window._set_mod_enabled("builtin:weather", False)
    assert "weather = on" in (tmp_path / "game" / "gamedata" / "config.ini").read_text(encoding="utf-8")
    window._set_mod_enabled("builtin:graphics_overhaul", True)
    assert view.item(1).data(ROLE_SUBTITLE) == "Part of the game"


def test_weather_and_christmas_are_greyed_out_without_their_packs(qtbot, services, tmp_path, monkeypatch) -> None:
    from gui.mod_cards import ROLE_SUBTITLE
    monkeypatch.setitem(globals(), "CONFIG", "[mods]\n# Christmas: trees.\nchristmas = off\n# Graphics Overhaul: lighting.\ngraphics_overhaul = on\n"
                                             "# Weather: snow and rain.\nweather = off\n")
    window = _game_window(qtbot, services, tmp_path, monkeypatch)
    view = window.ui.modList
    assert _ids(window)[:3] == ["builtin:christmas", "builtin:graphics_overhaul", "builtin:weather"]
    assert view.item(0).data(ROLE_SUBTITLE) == "Needs Christmas Pack" and view.item(2).data(ROLE_SUBTITLE) == "Needs Weather Pack"
    window._set_mod_enabled("builtin:weather", True)
    assert "weather = off" in (tmp_path / "game" / "gamedata" / "config.ini").read_text(encoding="utf-8")
    (tmp_path / "game" / "gamedata" / "christmas" / "mine").mkdir(parents=True)  # the player's own pack counts
    (tmp_path / "game" / "gamedata" / "weather" / "old").mkdir(parents=True)
    (tmp_path / "game" / "gamedata" / "weather" / "old" / ".sce-launcher.json").write_text("{}")  # the launcher's, no longer enabled: not
    window.refresh_mods()
    assert view.item(0).data(ROLE_SUBTITLE) == "Part of the game" and view.item(2).data(ROLE_SUBTITLE) == "Needs Weather Pack"


def test_details_show_the_mod_and_close(qtbot, services, tmp_path, monkeypatch) -> None:
    window = _game_window(qtbot, services, tmp_path, monkeypatch)
    view = window.ui.modList
    qtbot.mouseClick(view.viewport(), Qt.LeftButton, pos=view.visualRect(view.model().index(0, 0)).center())
    assert window.selected_mod == "builtin:graphics_overhaul"
    assert window.ui.detailTitle.text() == "Graphics Overhaul" and window.ui.detailMeta.text() == "Built into the game"
    assert window.ui.toggleModButton.text() == "Disable" and window.ui.removeModButton.isHidden()
    qtbot.mouseClick(view.viewport(), Qt.LeftButton, pos=view.visualRect(view.model().index(2, 0)).center())
    assert window.selected_mod == "quick_toggle" and not window.ui.removeModButton.isHidden()
    assert window.ui.toggleModButton.text() == "Enable" and window.ui.toggleModButton.property("primary")
    window.ui.closeDetailsButton.click()
    assert window.selected_mod == "" and window.ui.modDetails.maximumWidth() == 0 and view.currentRow() == -1


def test_grid_cards_share_out_the_row_and_list_rows_fill_it(qtbot, services, tmp_path, monkeypatch) -> None:
    from gui.mod_cards import CARD_MIN_WIDTH
    window = _game_window(qtbot, services, tmp_path, monkeypatch)
    view = window.ui.modList
    rects = [view.visualRect(view.model().index(i, 0)) for i in range(3)]
    assert rects[0].top() == rects[1].top() == rects[2].top()  # one row: all three fit side by side
    assert rects[0].width() >= CARD_MIN_WIDTH and rects[0].right() < rects[1].left() + 1
    window.set_mod_view("list", save=False); qtbot.wait(20)
    rects = [view.visualRect(view.model().index(i, 0)) for i in range(3)]
    assert rects[0].left() == rects[1].left() and rects[0].bottom() < rects[1].top() + 1
    assert rects[0].width() > view.viewport().width() * 0.9


def test_hud_options_is_one_card_with_a_switch_for_each(qtbot, services, tmp_path, monkeypatch) -> None:
    # the game lists HUD Colours, Movable HUD and Classic Look as one card, HUD Options (user, 2026-12-09: "Group them"; 2026-12-31).
    # HUD Style is a row of Classic Look: its switch, still in an older config.ini, is not listed
    from gui.main_window import HUD_OPTIONS_ID
    from gui.mod_cards import ROLE_SUBTITLE
    from gui.widgets import ToggleSwitch
    monkeypatch.setitem(globals(), "CONFIG", CONFIG + "# HUD Colours: recolour the HUD.\nhud_colours = on\n"
                        "# HUD Style: Skate 3's, 2's or 1's HUD.\nhud_style = on\n# Movable HUD: move the HUD.\nmovable_hud = off\n"
                        "# Classic Look: the look of the map's game.\nclassic_look = on\n")
    window = _game_window(qtbot, services, tmp_path, monkeypatch)
    view = window.ui.modList
    assert _ids(window) == ["builtin:graphics_overhaul", "builtin:media_controls", HUD_OPTIONS_ID, "quick_toggle"]
    card = view.item(2)
    assert card.text() == "HUD Options" and card.data(ROLE_SUBTITLE).endswith("2 of 3 on")
    assert not card.flags() & Qt.ItemIsUserCheckable  # no switch of its own
    qtbot.mouseClick(view.viewport(), Qt.LeftButton, pos=view.visualRect(view.model().index(2, 0)).center())
    assert window.selected_mod == HUD_OPTIONS_ID and window.ui.detailTitle.text() == "HUD Options"
    assert not window.hud_options_box.isHidden() and window.ui.toggleModButton.isHidden() and window.ui.removeModButton.isHidden()
    switches = {s.objectName(): s for s in window.hud_options_box.findChildren(ToggleSwitch) if not s.isHidden()}
    assert sorted(switches) == ["hudOptionsSwitch_classic_look", "hudOptionsSwitch_hud_colours", "hudOptionsSwitch_movable_hud"]
    assert switches["hudOptionsSwitch_hud_colours"].isChecked() and not switches["hudOptionsSwitch_movable_hud"].isChecked()
    switches["hudOptionsSwitch_movable_hud"].click()
    config = tmp_path / "game" / "gamedata" / "config.ini"
    qtbot.waitUntil(lambda: "movable_hud = on" in config.read_text(encoding="utf-8"), timeout=2000)
    qtbot.waitUntil(lambda: view.item(2).data(ROLE_SUBTITLE).endswith("3 of 3 on"), timeout=2000)
    assert window.selected_mod == HUD_OPTIONS_ID  # still open, its switches built again
    window.ui.modSearch.setText("movable"); assert _ids(window) == [HUD_OPTIONS_ID]
    window.ui.modSearch.setText("")
    qtbot.mouseClick(view.viewport(), Qt.LeftButton, pos=view.visualRect(view.model().index(0, 0)).center())
    assert window.hud_options_box.isHidden() and not window.ui.toggleModButton.isHidden()


def test_pb_leaderboard_card_has_its_page_s_switches(qtbot, services, tmp_path, monkeypatch) -> None:
    # the PB Leaderboard's own switches on its card too (user, 2026-12-11: "where is the toggle to turn on and off auto demo pbs"),
    # read from and written to the game's storage of them (gamedata\cache\files\local\mod-data\pb-leaderboard\storage.txt)
    from gui.widgets import ToggleSwitch
    monkeypatch.setitem(globals(), "CONFIG", CONFIG + "# PB Leaderboard: every score of each session.\npb_leaderboard = on\n")
    window = _game_window(qtbot, services, tmp_path, monkeypatch)
    storage = tmp_path / "game" / "gamedata" / "cache" / "files" / "local" / "mod-data" / "pb-leaderboard" / "storage.txt"
    storage.parent.mkdir(parents=True)
    storage.write_bytes(b"auto_demo\tb:0\r\nother\ts:kept\r\n")
    view = window.ui.modList
    at = _ids(window).index("builtin:pb_leaderboard")
    assert view.item(at).text() == "PB Leaderboard"
    qtbot.mouseClick(view.viewport(), Qt.LeftButton, pos=view.visualRect(view.model().index(at, 0)).center())
    assert window.selected_mod == "builtin:pb_leaderboard" and not window.hud_options_box.isHidden()
    assert not window.ui.toggleModButton.isHidden()  # the mod's own Enable / Disable stays
    switches = {s.objectName(): s for s in window.hud_options_box.findChildren(ToggleSwitch) if not s.isHidden()}
    assert sorted(switches) == ["modPageSwitch_pb_leaderboard_auto_demo", "modPageSwitch_pb_leaderboard_ghost"]
    assert switches["modPageSwitch_pb_leaderboard_ghost"].isChecked()  # never set: on
    assert not switches["modPageSwitch_pb_leaderboard_auto_demo"].isChecked()
    switches["modPageSwitch_pb_leaderboard_auto_demo"].click()
    qtbot.waitUntil(lambda: b"auto_demo\tb:1" in storage.read_bytes(), timeout=2000)
    switches["modPageSwitch_pb_leaderboard_ghost"].click()
    qtbot.waitUntil(lambda: storage.read_bytes() == b"auto_demo\tb:1\r\nghost\tb:0\r\nother\ts:kept\r\n", timeout=2000)
    qtbot.mouseClick(view.viewport(), Qt.LeftButton, pos=view.visualRect(view.model().index(0, 0)).center())
    assert window.hud_options_box.isHidden()  # another card: none of them


def test_delete_profile_asks_by_name_with_no_as_the_default(qtbot, services, monkeypatch) -> None:
    from PyQt5.QtWidgets import QMessageBox
    asked = []
    monkeypatch.setattr(QMessageBox, "question", lambda *a, **k: asked.append(a) or QMessageBox.No)
    services.profiles.create("Night Session")
    window = MainWindow(services); qtbot.addWidget(window); window.refresh()
    rows = {window.ui.profilesList.item(i).data(Qt.UserRole): i for i in range(window.ui.profilesList.count())}
    window.ui.profilesList.setCurrentRow(rows["default"]); assert not window.ui.deleteProfileButton.isEnabled()
    window.ui.profilesList.setCurrentRow(rows["night-session"]); assert window.ui.deleteProfileButton.isEnabled()
    window.delete_profile()
    assert "Night Session" in asked[0][2] and asked[0][-1] == QMessageBox.No and services.profiles.get("night-session")


def test_the_home_photo_can_be_changed_and_put_back(qtbot, services, tmp_path, monkeypatch) -> None:
    from PyQt5.QtGui import QColor, QImage
    from PyQt5.QtWidgets import QFileDialog, QMessageBox
    warned = []
    monkeypatch.setattr(QMessageBox, "warning", lambda *a, **k: warned.append(a[2]))
    window = MainWindow(services); qtbot.addWidget(window)
    kept = services.paths.data / "home_photo.png"
    big = QImage(4000, 3000, QImage.Format_RGB32); big.fill(QColor("#123456")); big.save(str(tmp_path / "mine.jpg"))
    monkeypatch.setattr(QFileDialog, "getOpenFileName", lambda *a, **k: (str(tmp_path / "mine.jpg"), ""))
    window.photo_pen.click()
    assert (QImage(str(kept)).width(), QImage(str(kept)).height()) == (2560, 1920)
    before = kept.read_bytes()
    (tmp_path / "bad.png").write_bytes(b"not a picture")
    window.set_home_photo(str(tmp_path / "bad.png"))
    assert len(warned) == 1 and kept.read_bytes() == before  # a file that is no picture changes nothing
    window.reset_home_photo()
    assert not kept.exists()


def test_a_folder_change_told_after_the_window_is_gone_does_no_harm(qtbot, services, monkeypatch) -> None:
    """A mod folder put in by hand shows by itself; told just after the window was thrown away, the change crashed the launcher."""
    import gc
    told, refresh = [], MainWindow.refresh
    monkeypatch.setattr(MainWindow, "refresh", lambda self: told.append(True) or refresh(self))
    window = MainWindow(services); qtbot.addWidget(window); told.clear()
    window._install_queue.append("a.sce"); (services.paths.mods / "one").mkdir(); qtbot.wait(300); assert not told  # a mod goes in
    window._install_queue.clear(); (services.paths.mods / "two").mkdir(); qtbot.waitUntil(lambda: bool(told))
    for n in range(3):
        gone = MainWindow(services); QApplication.processEvents(); (services.paths.mods / f"late{n}").mkdir()
        gone.deleteLater(); del gone; gc.collect(); QApplication.processEvents()
