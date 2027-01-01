"""Settings > Game: the game's config.ini read as switches / numbers / choices / text and written back in place."""
from __future__ import annotations

from pathlib import Path

from backend.game_settings import GameSettings

CONFIG = """# Skate 3 Native playtest settings. Save this file and restart the game to apply them.
# Frame-rate cap (frames per second). 0 = uncapped.
max_fps = 300
# Online speed (on / off): the game runs 3.3% faster.
online_speed = off
# HDR: auto = HDR while Windows' HDR is on for the screen the game is on, on = HDR whenever that screen takes it, off = the normal picture.
hdr = auto
# HDR white brightness (nits, 0 to 500): how bright normal white is with HDR on. 0 = Windows' own SDR content brightness.
hdr_white = 0
# Brightness (exposure) in stops, -3 to 3: 0 = the game's own picture.
exposure_ev = -1
[mods]
# Graphics Overhaul: dynamic lighting.
graphics_overhaul = off
[controls]
# Button pictures on screen: auto = the pad you used last, xbox = always Xbox, playstation = always PlayStation.
button_prompts = auto
# ----------------------------------------------------------------
# DEV - DO NOT TOUCH.
# ----------------------------------------------------------------
[dev]
# Speed wobble: 1 = the real game, 0.5 = half (0 to 5).
speed_wobble_strength = 1
# Input delay: up to 500.
input_delay_ms = 0
"""


def test_reads_kinds_and_writes_only_the_value(tmp_path: Path) -> None:
    path = tmp_path / "config.ini"
    path.write_bytes(CONFIG.replace("\n", "\r\n").encode())
    g = GameSettings(path).load()
    kinds = {s.key: (s.kind, s.choices, s.minimum, s.maximum, s.decimals) for sec in g.sections for s in sec.settings}
    assert kinds["max_fps"][0] == "number" and kinds["online_speed"][0] == "switch"
    assert kinds["exposure_ev"][:4] == ("number", [], -3.0, 3.0)
    assert kinds["hdr"][:2] == ("choice", ["auto", "on", "off"])  # its value is a switch's word, its choices are not
    assert kinds["hdr_white"][:4] == ("number", [], 0.0, 500.0)
    assert kinds["graphics_overhaul"][0] == "switch"
    assert kinds["button_prompts"][:2] == ("choice", ["auto", "xbox", "playstation"])
    assert kinds["speed_wobble_strength"][2:] == (0.0, 5.0, 2) and kinds["input_delay_ms"][2:4] == (0.0, 500.0)
    assert [s.title for s in g.sections] == ["Game", "Mods", "Controllers", "Testing (dev)"] and g.sections[-1].developer
    assert g.set("mods", "graphics_overhaul", "on") and g.set("", "exposure_ev", "-0.75") and not g.set("mods", "nope", "x")
    g.save()
    written = path.read_bytes().decode()
    assert written == CONFIG.replace("graphics_overhaul = off", "graphics_overhaul = on").replace("exposure_ev = -1", "exposure_ev = -0.75").replace("\n", "\r\n")
    assert GameSettings(path).load().find("mods", "graphics_overhaul").value == "on"


def test_path_settings_have_file_and_folder_pickers(qtbot, tmp_path: Path) -> None:
    from PyQt5.QtWidgets import QPushButton
    from gui.game_settings_panel import GameSettingsPanel
    config = tmp_path / "config.ini"
    config.write_text("[online]\n# Your Skate 2: its disc image or a folder.\nskate2_data =\n# Your Skate 1: its disc image or a folder.\n"
                      "skate1_data =\n# Your name.\nonline_name =\n", encoding="utf-8")
    panel = GameSettingsPanel()
    qtbot.addWidget(panel)
    panel.set_file(config)
    names = {button.objectName() for button in panel.findChildren(QPushButton)}
    assert {"pick_skate2_data_file", "pick_skate2_data_folder"} <= names  # the Skate 2 ISO or its folder
    assert {"pick_skate1_data_file", "pick_skate1_data_folder"} <= names  # the Skate 1 ISO or its folder
    assert not any(name.startswith("pick_online_name") for name in names)  # a plain text setting has none


def _keys(panel) -> set[str]:
    from PyQt5.QtWidgets import QLabel
    return {label.toolTip() for label in panel.findChildren(QLabel) if label.objectName() == "settingName"}


def test_game_tab_and_developer_tab_split_the_file(qtbot, tmp_path: Path) -> None:
    """Settings > Game: the player's settings, without the [mods] switches (the Mods page's cards) or [dev]; Settings >
    Developer: only [dev]. A change in one keeps a change the other made (both write the same file)."""
    from gui.game_settings_panel import GameSettingsPanel
    from gui.widgets import ToggleSwitch
    path = tmp_path / "config.ini"
    path.write_text(CONFIG, encoding="utf-8")
    game, dev = GameSettingsPanel(), GameSettingsPanel(developer=True)
    for panel in (game, dev):
        qtbot.addWidget(panel); panel.set_file(path)
    # verbose_log: an older file gets the Verbose logging switch among the game's own settings (GAME_KEYS_ADDED): Settings > Game
    assert _keys(game) == {"max_fps", "online_speed", "hdr", "hdr_white", "exposure_ev", "button_prompts", "verbose_log", "vulkan", "hotkeys",
                           "online_custom_item_mb", "online_custom_mesh_triangles"}
    # gpu_limit_on: an older [dev] section gets the GPU limit switch added (game_settings_panel.DEV_KEYS_ADDED)
    assert _keys(dev) == {"speed_wobble_strength", "input_delay_ms", "gpu_limit_on"}
    assert "max_fps = 300\n# Verbose logging" in path.read_text(encoding="utf-8") and path.read_text(encoding="utf-8").count("verbose_log") == 1
    assert not dev.setup_button.isVisibleTo(dev)
    switch = game.findChild(ToggleSwitch, "switch_online_speed")
    switch.setChecked(True)
    dev._write(dev.settings.find("dev", "input_delay_ms"), "40")  # the developer tab's model still says online_speed = off
    written = GameSettings(path).load()
    assert written.find("", "online_speed").value == "on" and written.find("dev", "input_delay_ms").value == "40"


def test_config_only_keys_have_no_switch(qtbot, tmp_path: Path) -> None:
    """road_camera is a config.ini-only setting (user, 2026-12-12): the file keeps it, Settings > Game shows no row for it."""
    from gui.game_settings_panel import GameSettingsPanel
    path = tmp_path / "config.ini"
    path.write_text(CONFIG.replace("exposure_ev = -1\n", "exposure_ev = -1\n# Road camera (on / off): the real game's road camera.\n"
                                   "road_camera = off\n"), encoding="utf-8")
    assert GameSettings(path).load().find("", "road_camera").value == "off"
    game = GameSettingsPanel()
    qtbot.addWidget(game); game.set_file(path)
    assert _keys(game) == {"max_fps", "online_speed", "hdr", "hdr_white", "exposure_ev", "button_prompts", "verbose_log", "vulkan", "hotkeys",
                           "online_custom_item_mb", "online_custom_mesh_triangles"}  # (from verbose_log on: added to an older file, GAME_KEYS_ADDED)


def test_vulkan_version_is_a_choice(qtbot, tmp_path: Path) -> None:
    """The Vulkan version row (added to an older file): Auto / Vulkan 1.3 / Vulkan 1.2, written as the game's own words."""
    from PyQt5.QtWidgets import QComboBox
    from gui.game_settings_panel import GameSettingsPanel
    path = tmp_path / "config.ini"
    path.write_text(CONFIG, encoding="utf-8")
    panel = GameSettingsPanel()
    qtbot.addWidget(panel); panel.set_file(path)
    box = next(w for w in panel.findChildren(QComboBox) if w.findText("Vulkan 1.2") >= 0)
    assert [box.itemText(i) for i in range(box.count())] == ["Auto", "Vulkan 1.3", "Vulkan 1.2"] and box.currentText() == "Auto"
    box.setCurrentIndex(2)
    assert GameSettings(path).load().find("", "vulkan").value == "vulkan_1_2"


def test_physics_the_game_wrote_is_a_choice(qtbot, tmp_path: Path) -> None:
    """physics_set as the game's own menu writes it (tools/deck_viewer/playtest_config.hpp physics_set_description): three named choices."""
    import re
    from PyQt5.QtWidgets import QComboBox
    from gui.game_settings_panel import GameSettingsPanel
    source = (Path(__file__).resolve().parents[2] / "tools/deck_viewer/playtest_config.hpp").read_text(encoding="utf-8")
    text = "".join(re.findall(r'"([^"]*)"', re.search(r"physics_set_description =(.*?);", source, re.S).group(1)))
    path = tmp_path / "config.ini"
    path.write_text(f"# {text}\nphysics_set = skate2\n\n" + CONFIG, encoding="utf-8")
    setting = GameSettings(path).load().find("", "physics_set")
    assert (setting.kind, setting.choices) == ("choice", ["skate3", "skate2", "skate1"])
    panel = GameSettingsPanel()
    qtbot.addWidget(panel); panel.set_file(path)
    assert any(w.currentText() == "Skate 2" for w in panel.findChildren(QComboBox))


def test_custom_item_limits_are_numbers(qtbot, tmp_path: Path) -> None:
    """The two limits on other players' custom items (added to an older file): 1 to 30 MB and 1,000 to 200,000 triangles, in Online."""
    from PyQt5.QtWidgets import QSpinBox
    from gui.game_settings_panel import GameSettingsPanel
    path = tmp_path / "config.ini"
    path.write_text(CONFIG, encoding="utf-8")
    panel = GameSettingsPanel()
    qtbot.addWidget(panel); panel.set_file(path)
    boxes = {(w.minimum(), w.maximum()): w for w in panel.findChildren(QSpinBox)}
    size, triangles = boxes[1, 30], boxes[1000, 200000]
    assert size.text() == "30 MB" and triangles.value() == 200000
    size.setValue(12); triangles.setValue(50000)
    written = GameSettings(path).load()
    assert written.find("", "online_custom_item_mb").value == "12" and written.find("", "online_custom_mesh_triangles").value == "50000"


def test_names_and_lines_do_not_repeat_themselves() -> None:
    from backend.game_settings import Setting
    from gui.game_settings_panel import _title_and_text
    fps = Setting("", "max_fps", "300", "Frame-rate cap (frames per second). 0 = uncapped.", "number")
    assert _title_and_text(fps) == ("Frame-rate cap", "0 = uncapped.")
    speed = Setting("", "online_speed", "on", "Online speed (on / off): the game runs 3.3% faster.", "switch")
    assert _title_and_text(speed) == ("Online speed", "The game runs 3.3% faster.")
    trail = Setting("", "skate_barrier_break", "off", "S.K.A.T.E. barrier break (on / off): Skate 2's rule.", "switch")
    assert _title_and_text(trail) == ("S.K.A.T.E. barrier break", "Skate 2's rule.")


def test_picture_settings_are_the_games_video_settings(tmp_path: Path) -> None:
    """Every picture key of the game's own default config.ini reads here as the setting its row in Video Settings is
    (tools/deck_viewer/video_settings.hpp), and takes the values that row writes."""
    import re
    from gui.game_settings_panel import _title_and_text
    source = (Path(__file__).resolve().parents[2] / "tools" / "deck_viewer" / "playtest_config.hpp").read_text(encoding="utf-8")
    text = source.split("inline const char* default_text =", 1)[1].split('";\n', 1)[0] + '"'
    path = tmp_path / "config.ini"
    path.write_text("".join(re.findall(r'^\s*"((?:[^"\\]|\\.)*)"', text, re.M)).replace("\\n", "\n").replace("\\\\", "\\"), encoding="utf-8")
    rows = {  # key: name, kind, range, values the game writes
        "fullscreen": ("Fullscreen", "switch", (None, None), ("on", "off")),
        "resolution": ("Resolution", "text", (None, None), ("1920x1080", "native")),
        "resolution_scale": ("Resolution scale", "number", (50, 200), ("50", "200")),
        "fov_percent": ("Field of view", "number", (70, 130), ("70", "130")),
        "exposure_ev": ("Brightness", "number", (-3, 3), ("-3", "0.25", "3")),
        "performance_mode": ("Performance mode", "switch", (None, None), ("on", "off")),
        "msaa": ("Anti-aliasing", "number", (1, 8), ("1", "2", "8")),
        "colour_grade": ("Colour grade", "switch", (None, None), ("off", "on")),
        "classic_effects": ("Classic effects", "switch", (None, None), ("on", "off")),
        "motion_blur": ("Motion blur", "switch", (None, None), ("on", "off")),
        "vulkan": ("Vulkan version", "choice", (None, None), ("vulkan_1_3", "vulkan_1_2", "auto")),
        "max_fps": ("Frame-rate cap", "number", (None, None), ("0", "500")),
        "vsync": ("VSync", "switch", (None, None), ("off", "on")),
        "fps_counter": ("FPS counter", "switch", (None, None), ("on", "off")),
        "background_fps": ("Background frame-rate cap", "number", (None, None), ("0", "120")),
        "gpu_limit": ("GPU limit", "number", (10, 100), ("10", "100")),
    }
    for key, (name, kind, limits, values) in rows.items():
        for value in values:
            settings = GameSettings(path).load()
            assert settings.set("", key, value), key
            settings.save()
            setting = GameSettings(path).load().find("", key)
            assert (_title_and_text(setting)[0], setting.kind, (setting.minimum, setting.maximum), setting.value) == (name, kind, limits, value)


def test_settings_search_hides_what_does_not_match(qtbot, tmp_path: Path) -> None:
    """User, 2026-12-20: "in settings in the launcher add a search make it index everything": a row's name, description, config
    key and choices are searched, any case and in every category; a rebuild (config.ini changed) keeps the search."""
    from PyQt5.QtWidgets import QLabel
    from gui.game_settings_panel import GameSettingsPanel
    from gui.widgets import filter_setting_rows
    path = tmp_path / "config.ini"
    path.write_text(CONFIG, encoding="utf-8")
    panel = GameSettingsPanel()
    qtbot.addWidget(panel)
    panel.set_file(path)
    def shown() -> set[str]:
        return {label.toolTip() for label in panel.findChildren(QLabel) if label.objectName() == "settingName" and label.isVisibleTo(panel)}
    assert filter_setting_rows(panel, "uncapped") == 1 and shown() == {"max_fps"}        # its description
    assert filter_setting_rows(panel, "ONLINE_SPEED") == 1 and shown() == {"online_speed"}  # its config key
    assert filter_setting_rows(panel, "no such setting") == 0 and not shown()
    panel.search = "brightness"
    panel._reload()
    assert shown() == {"exposure_ev", "hdr_white", "hotkeys"}  # (Brightness up / down)
    panel.search = ""
    filter_setting_rows(panel, "")
    panel.show_category()
    assert panel.category == "Display" and shown() == {"exposure_ev", "hdr", "hdr_white"}
    panel.categories.setCurrentRow([panel.categories.item(i).text() for i in range(panel.categories.count())].index("Performance"))
    assert "max_fps" in shown() and not shown() & {"exposure_ev", "online_speed"}


def test_every_setting_is_in_one_category(qtbot, tmp_path: Path) -> None:
    """User, 2026-12-25: "settings is too cluttered ... it should be categorized": one short category at a time, none left out, also a
    key this launcher does not know yet."""
    from PyQt5.QtWidgets import QLabel
    from backend.hotkeys import DEFAULTS
    from gui.game_settings_panel import CATEGORIES, GameSettingsPanel, _shown
    keys = [key for _, keys in CATEGORIES for key in keys]
    assert len(keys) == len(set(keys))
    path = tmp_path / "config.ini"
    path.write_text(CONFIG.replace("max_fps =", "# Brand new (on / off): something a later game has.\nbrand_new = on\n\nmax_fps =", 1), encoding="utf-8")
    panel = GameSettingsPanel()
    qtbot.addWidget(panel)
    panel.set_file(path)
    seen = []
    for row in range(panel.categories.count()):
        panel.categories.setCurrentRow(row)
        seen += [label.toolTip() for label in panel.findChildren(QLabel) if label.objectName() == "settingName" and label.isVisibleTo(panel)]
    wanted = [s.key for section in panel.settings.sections if not section.developer for s in section.settings if _shown(s)]
    assert seen.count("hotkeys") == len(DEFAULTS) + 1  # (one key of the file, a row a hotkey and Reset)
    assert sorted([key for key in seen if key != "hotkeys"] + ["hotkeys"]) == sorted(wanted) and "brand_new" in seen


def test_a_long_explanation_is_one_line_until_it_is_clicked(qtbot) -> None:
    from PyQt5.QtCore import Qt
    from gui.widgets import ShortText
    label = ShortText("What this does, at length. " * 12)
    qtbot.addWidget(label); label.resize(300, 20); label.show()
    line = label.fontMetrics().height()
    assert label.heightForWidth(300) == line and "at length" in label.toolTip()
    qtbot.mouseClick(label, Qt.LeftButton)
    assert label.heightForWidth(300) > 3 * line
    qtbot.mouseClick(label, Qt.LeftButton)
    assert label.heightForWidth(300) == line


def test_settings_search_box_picks_the_tab(qtbot, services) -> None:
    """The box over the Settings tabs: tabs without a match are hidden and the first with one is shown; cleared, all come back."""
    from gui.main_window import MainWindow
    window = MainWindow(services)
    qtbot.addWidget(window)
    tabs = window.ui.settingsTabs
    names = [tabs.tabText(i) for i in range(tabs.count())]
    launch = names.index("Launch")
    window.settings_search.setText("log files")
    assert tabs.currentIndex() == launch and [tabs.isTabVisible(i) for i in range(tabs.count())].count(True) == 1
    window.settings_search.setText("")
    assert all(tabs.isTabVisible(i) for i in range(tabs.count()))


def test_settings_whose_comment_misleads_are_edited_as_the_game_reads_them(qtbot, tmp_path: Path) -> None:
    """msaa = off is no on / off switch, and fov_percent's comment starts after the one of a setting the game no longer has."""
    from PyQt5.QtWidgets import QComboBox, QLabel, QLineEdit, QSpinBox
    from gui.game_settings_panel import GameSettingsPanel
    path = tmp_path / "config.ini"
    path.write_text("# Settings.\nmax_fps = 60\n\n# DLC challenges (on / off): every challenge is open from the start.\n\n# Field of view (percent of the game's "
                    "camera, 70 to 130): 100 = the real game's view, higher = wider.\nfov_percent = 100\n# Anti-aliasing (MSAA): off, 2, 4 or 8 samples a "
                    "pixel.\nmsaa = off\n# Resolution the game draws at: native or WIDTHxHEIGHT, e.g. 1920x1080.\nresolution = native\n", encoding="utf-8")
    panel = GameSettingsPanel(); qtbot.addWidget(panel); panel.set_file(path)
    names = {label.toolTip(): label.text() for label in panel.findChildren(QLabel) if label.objectName() == "settingName"}
    assert names["fov_percent"] == "Field of view" and names["msaa"] == "Anti-aliasing"
    fov = next(w for w in panel.findChildren(QSpinBox) if w.maximum() == 130)
    assert (fov.minimum(), fov.value()) == (70, 100)
    fov.setValue(110)
    box = next(w for w in panel.findChildren(QComboBox) if w.findData("8") >= 0)
    assert [box.itemText(i) for i in range(box.count())] == ["Off", "2x", "4x", "8x"]
    box.setCurrentIndex(2)
    size = next(w for w in panel.findChildren(QLineEdit) if w.text() == "native")
    size.setText("1920 x"); size.editingFinished.emit(); assert size.text() == "native"  # not one the game reads: put back
    size.setText("1280x720"); size.editingFinished.emit()
    saved = GameSettings(path).load()
    assert [saved.find("", key).value for key in ("fov_percent", "msaa", "resolution")] == ["110", "4", "1280x720"]


def test_the_search_finds_a_category_by_its_name(qtbot, tmp_path: Path) -> None:
    from gui.game_settings_panel import GameSettingsPanel
    from gui.widgets import filter_setting_rows
    path = tmp_path / "config.ini"; path.write_text(CONFIG, encoding="utf-8")
    panel = GameSettingsPanel(); qtbot.addWidget(panel); panel.set_file(path)
    assert filter_setting_rows(panel, "performance") == 2 and filter_setting_rows(panel, "nothing like it") == 0  # max_fps and vulkan


def test_a_change_told_after_the_panel_is_gone_does_no_harm(qtbot, tmp_path: Path) -> None:
    """config.ini changed by the game shows in the open panel, also the first change after the panel added the keys an older file lacks;
    told just after the panel was thrown away, it crashed the launcher."""
    import gc
    from PyQt5.QtWidgets import QApplication, QSpinBox
    from gui.game_settings_panel import GameSettingsPanel
    path = tmp_path / "config.ini"; path.write_text("# Max frames per second.\nmax_fps = 60\n", encoding="utf-8")
    panel = GameSettingsPanel(); qtbot.addWidget(panel); panel.set_file(path)
    whole = path.read_text(encoding="utf-8"); assert "vulkan = " in whole  # (a key it added)
    path.write_text(whole.replace("max_fps = 60", "max_fps = 77"), encoding="utf-8")
    qtbot.waitUntil(lambda: any(w.value() == 77 for w in panel.findChildren(QSpinBox)))
    for fps in range(80, 90):
        gone = GameSettingsPanel(); gone.set_file(path); gone.show(); QApplication.processEvents()
        path.write_text(whole.replace("max_fps = 60", f"max_fps = {fps}"), encoding="utf-8")
        gone.deleteLater(); del gone; gc.collect(); QApplication.processEvents()
