from __future__ import annotations

import threading

from PyQt5.QtCore import QMimeData, QPoint, QPointF, Qt, QUrl
from PyQt5.QtGui import QDragEnterEvent, QDropEvent
from PyQt5.QtWidgets import QFileDialog

from conftest import make_sce
from gui.main_window import MainWindow


def test_import_takes_several_packages_at_once(qtbot, services, tmp_path, monkeypatch) -> None:
    window = MainWindow(services); qtbot.addWidget(window)
    files = [make_sce(tmp_path / f"pick{i}.sce", mod_id=f"pick_{i}") for i in range(2)]
    monkeypatch.setattr(QFileDialog, "getOpenFileNames", lambda *a, **k: ([str(f) for f in files], ""))
    window.import_mod()
    qtbot.waitUntil(window.ui.importModButton.isEnabled, timeout=5000)
    assert {"pick_0", "pick_1"} <= set(services.mods.list())
    monkeypatch.setattr(QFileDialog, "getOpenFileNames", lambda *a, **k: ([], ""))
    window.import_mod()  # cancelled: nothing queued
    assert window.ui.importModButton.isEnabled()


def test_dropping_packages_shows_the_overlay_and_installs_each(qtbot, services, tmp_path) -> None:
    window = MainWindow(services); qtbot.addWidget(window)
    files = [make_sce(tmp_path / f"drop{i}.sce", mod_id=f"drop_{i}") for i in range(3)]
    mime = QMimeData(); mime.setUrls([QUrl.fromLocalFile(str(f)) for f in files] + [QUrl.fromLocalFile(str(tmp_path / "notes.txt"))])
    window.dragEnterEvent(QDragEnterEvent(QPoint(5, 5), Qt.CopyAction, mime, Qt.LeftButton, Qt.NoModifier))
    assert window.drop_overlay.isVisibleTo(window) and window.drop_overlay.text() == "Drop files here to install"
    window.dropEvent(QDropEvent(QPointF(5, 5), Qt.CopyAction, mime, Qt.LeftButton, Qt.NoModifier))
    assert not window.drop_overlay.isVisibleTo(window)
    qtbot.waitUntil(window.ui.importModButton.isEnabled, timeout=5000)
    assert {"drop_0", "drop_1", "drop_2"} <= set(services.mods.list())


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


def test_uninstall_asks_then_clears_and_collapses_mod_details(qtbot, services, tmp_path, monkeypatch) -> None:
    from PyQt5.QtWidgets import QMessageBox
    asked, answers = [], iter([QMessageBox.No, QMessageBox.Yes])
    monkeypatch.setattr(QMessageBox, "question", lambda *a, **k: asked.append(a) or next(answers))
    window = _installed_window(qtbot, services, tmp_path)
    item = window.ui.modList.item(0)
    window.ui.modList.setCurrentItem(item)
    window.ui.modDetails.setMaximumWidth(360)

    assert window.selected_mod == "quick_toggle"
    assert window.ui.removeModButton.isEnabled()

    window.remove_mod()  # off in every profile: asked all the same, and Enter alone means No
    assert window.ui.modList.count() == 1 and asked[0][-1] == QMessageBox.No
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
    assert window.ui.modsPageCount.text() == window.ui.modsCountLabel.text() == "1 of 3 enabled"
    window.ui.modFilterBuiltin.click(); assert _ids(window) == ["builtin:graphics_overhaul", "builtin:media_controls"]
    window.ui.modFilterInstalled.click(); assert _ids(window) == ["quick_toggle"]
    window.ui.modFilterEnabled.click(); assert _ids(window) == ["builtin:graphics_overhaul"]
    window.ui.modFilterAll.click(); window.ui.modSearch.setText("music"); assert _ids(window) == ["builtin:media_controls"]


def test_the_card_switch_turns_a_mod_on_without_opening_it(qtbot, services, tmp_path, monkeypatch) -> None:
    window = _game_window(qtbot, services, tmp_path, monkeypatch)
    view = window.ui.modList

    def click_switch(row: int) -> None:
        rect = view.visualRect(view.model().index(row, 0))
        switch = window.mod_delegate.switch_rect(window.mod_delegate.card(rect))
        qtbot.mouseClick(view.viewport(), Qt.LeftButton, pos=switch.center().toPoint())

    click_switch(2)  # the installed mod: on in the profile
    assert "quick_toggle" in services.profiles.get(services.settings.get("active_profile")).enabled_mods
    assert window.selected_mod == "" and window.ui.modDetails.maximumWidth() == 0  # the details stay shut
    click_switch(1)  # a built-in mod: on in config.ini [mods]
    assert "media_controls = on" in (tmp_path / "game" / "gamedata" / "config.ini").read_text(encoding="utf-8")
    assert window.ui.modsPageCount.text() == "3 of 3 enabled"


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
    assert window.ui.detailTitle.text() == "Graphics Overhaul" and window.ui.detailMeta.text() == "Part of the game"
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
    # the game lists HUD Colours, HUD Style and Movable HUD as one card, HUD Options (user, 2026-12-09: "Group them")
    from gui.main_window import HUD_OPTIONS_ID
    from gui.mod_cards import ROLE_SUBTITLE
    from gui.widgets import ToggleSwitch
    monkeypatch.setitem(globals(), "CONFIG", CONFIG + "# HUD Colours: recolour the HUD.\nhud_colours = on\n"
                        "# HUD Style: Skate 3's, 2's or 1's HUD.\nhud_style = on\n# Movable HUD: move the HUD.\nmovable_hud = off\n")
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
    assert sorted(switches) == ["hudOptionsSwitch_hud_colours", "hudOptionsSwitch_hud_style", "hudOptionsSwitch_movable_hud"]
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


def test_a_press_on_the_switch_never_opens_the_details(qtbot, services, tmp_path) -> None:
    """User, 2026-12-25: "sometimes when you click on the toggle ... it just thinks you're clicking on the mod": the mouse had moved a
    little before it let go, or the window had just come back in front."""
    from PyQt5.QtCore import QEvent
    from PyQt5.QtGui import QFocusEvent, QMouseEvent
    from PyQt5.QtWidgets import QApplication, QStyleOptionViewItem
    window = _installed_window(qtbot, services, tmp_path); window.resize(1200, 750); window.show(); window.navigate(1)
    view = window.ui.modList; row = next(i for i in range(view.count()) if view.item(i).data(Qt.UserRole) == "quick_toggle")
    QApplication.sendEvent(view, QFocusEvent(QEvent.FocusIn, Qt.ActiveWindowFocusReason))
    assert window.selected_mod == "" and window.ui.modDetails.isHidden()
    for moved in (0, 3):
        view.scrollToItem(view.item(row)); option = QStyleOptionViewItem(); option.rect = view.visualItemRect(view.item(row))
        at = window.mod_delegate.switch_rect(window.mod_delegate.card(option.rect)).center().toPoint(); was = view.item(row).checkState()
        for kind, pos, button, held in ((QEvent.MouseButtonPress, at, Qt.LeftButton, Qt.LeftButton), (QEvent.MouseMove, at + QPoint(moved, 0), Qt.NoButton, Qt.LeftButton),
                                        (QEvent.MouseButtonRelease, at + QPoint(moved, 0), Qt.LeftButton, Qt.NoButton)):
            QApplication.sendEvent(view.viewport(), QMouseEvent(kind, QPointF(pos), button, held, Qt.NoModifier))
        assert view.item(row).checkState() != was and window.selected_mod == "" and window.ui.modDetails.isHidden()


def test_the_details_slide_in_and_out_and_end_in_their_place(qtbot, services, tmp_path) -> None:
    window = _installed_window(qtbot, services, tmp_path); window.resize(1200, 750); window.show(); window.navigate(1)
    view = window.ui.modList; wide = view.width()
    view.setCurrentRow(0)
    assert window.details_animation is not None and view.width() < wide  # the cards are laid out once, at the start
    qtbot.waitUntil(lambda: window.details_animation is None, timeout=2000)
    panel = window.ui.modDetails
    assert panel.isVisible() and panel.geometry().right() <= panel.parentWidget().rect().right() and window.mod_delegate.before == {}
    window.close_mod_details(); window.close_mod_details()  # twice, in the middle of it
    qtbot.waitUntil(lambda: window.details_animation is None, timeout=2000)
    assert panel.isHidden() and view.width() == wide


def test_the_activity_dates_are_in_a_column_of_their_own(qtbot, services) -> None:
    services.activity.add("test", "A short one"); services.activity.add("test", "Something with a good deal more to say")
    window = MainWindow(services); qtbot.addWidget(window); rows = window.ui.activityList
    assert rows.item(1).text() == "A short one" and len(rows.item(0).data(Qt.UserRole)) == len(rows.item(1).data(Qt.UserRole)) == 16


def test_every_question_that_loses_something_says_no_by_default(qtbot, services, tmp_path, monkeypatch) -> None:
    """Delete profile, by its name; never the default one; and the command line's words ("--yes") in no question."""
    from PyQt5.QtWidgets import QMessageBox
    window = _installed_window(qtbot, services, tmp_path); asked = []
    monkeypatch.setattr(QMessageBox, "question", lambda *a, **k: asked.append(a) or QMessageBox.No)
    services.profiles.create("Night Session"); window.refresh()
    rows = {window.ui.profilesList.item(i).data(Qt.UserRole): i for i in range(window.ui.profilesList.count())}
    window.ui.profilesList.setCurrentRow(rows["default"]); assert not window.ui.deleteProfileButton.isEnabled()
    window.ui.profilesList.setCurrentRow(rows["night-session"]); assert window.ui.deleteProfileButton.isEnabled()
    window.delete_profile()
    assert "Night Session" in asked[0][2] and asked[0][-1] == QMessageBox.No and services.profiles.get("night-session")
    window._install_mods([make_sce(tmp_path / "again.sce", mod_id="quick_toggle")])
    qtbot.waitUntil(lambda: len(asked) == 2, timeout=5000)
    assert "--yes" not in asked[1][2] and asked[1][2].endswith("version?") and asked[1][-1] == QMessageBox.No
