from __future__ import annotations

from datetime import datetime
from pathlib import Path

import html

from PyQt5.QtCore import QByteArray, QDir, QEasingCurve, QEvent, QFileSystemWatcher, QObject, QPoint, QRunnable, QSize, QThreadPool, QTimer, Qt, QUrl, QVariantAnimation, pyqtSignal
from PyQt5.QtGui import QCloseEvent, QDesktopServices, QIcon, QMouseEvent, QPixmap, QResizeEvent
from PyQt5.QtWidgets import (QApplication, QButtonGroup, QFileDialog, QHBoxLayout, QInputDialog, QLabel, QLineEdit, QListView,
                             QListWidgetItem, QMainWindow, QMessageBox, QProgressDialog, QPushButton, QSizePolicy, QStyle, QVBoxLayout, QWidget)

from backend import cosmetics
from backend.cosmetics import COSMETICS_TYPE
from backend.replay_fx import REPLAY_FX_TYPE, summary_of as replay_fx_summary
from backend.tas import TAS_TYPE
from backend.weather import WEATHER_TYPE, weather_folder
from backend.christmas import CHRISTMAS_TYPE, christmas_folder
from backend.hd_textures import HD_TEXTURES_TYPE
from backend.challenges import CHALLENGES_TYPE
from backend.tricks import TRICKS_TYPE
from backend.plugins import PLUGIN_TYPE
from backend.errors import ConfirmationRequired, LauncherError, ValidationError
from backend.play_time import PlayTime, format_duration, format_last_played
from backend.services import Services
from backend.skater_clip import kept
from generated.mainui import Ui_MainWindowForm
from . import ui_scale
from .controllers_page import ControllersPage, input_configs_for
from .cosmetic_builder_page import CosmeticBuilderPage
from .export_assets_page import ExportAssetsPage
from .cfss_importer_page import CfssImporterPage
from .saved_skaters_page import SavedSkatersPage
from .reel_page import ReelPage
from .game_settings_panel import GameSettingsPanel
from backend.game_settings import GameSettings, config_for, mod_flag, set_mod_flag
from .mod_cards import (BUILTIN_GLYPHS, CARD_MIN_WIDTH, LIST_HEIGHT, PROFILE_ACTIVE, PROFILE_DETAIL, PROFILE_NAME, ROLE_BADGE, ROLE_BLOCKED, ROLE_GROUP,
                        ROLE_PICTURE, ROLE_SUBTITLE, ROLE_SUMMARY, TEXT_HEIGHT, ModCardDelegate, ProfileDelegate, badge_for, badge_label, picture_for, tile)
from .icons import INK, icon, pixmap
from .skater_stage import Film, SkaterStage
from .theme import stylesheet
from .titlebar import TitleBar
from .tray import TrayController
from .widgets import (SCROLLBAR_WIDTH, DatedLine, GutterScrollArea, SettingsCard, StatusLine, ToggleSwitch, filter_setting_rows, scroll_area,
                      section_title, setting_row)

MOD_FILTERS = ("all", "enabled", "builtin", "installed")  # the Mods page's All / Enabled / Built in / Installed buttons
# ==== support ==== the launch page's orange Support us button (user, 2026-12-09) opens this in the browser
SUPPORT_URL = "https://ko-fi.com/skate3community"
# ==== mods list ==== [mods] switches the game's own Mods list does not show (modding/src/builtin_mods.cpp), so no card here either:
# Clean Replays still runs but is unlisted (user, 2026-12-08); Regular Board Catch and Skater Trail were taken out (the game drops
# their keys at its next start, playtest_config::retired_mod_keys; a config.ini read before that still has them).
UNLISTED_BUILTIN_MODS = {"clean_replays", "regular_board_catch", "skater_trail"}
# the game's mods that draw nothing without a pack: [mods] key -> (the pack's mod type, the game's folder for it, its name)
PACK_MODS = {"weather": (WEATHER_TYPE, weather_folder, "Weather Pack"), "christmas": (CHRISTMAS_TYPE, christmas_folder, "Christmas Pack")}
# ==== mods list ==== HUD Options: the game lists HUD Colours, HUD Style and Movable HUD as one card whose page opens each (user,
# 2026-12-08 / 09); so does this page (user, 2026-12-09: "Group them"): one card with an arrow, its details a switch for each.
HUD_OPTIONS_ID = "builtin-group:hud_options"
HUD_OPTIONS_MODS = ("hud_colours", "hud_style", "movable_hud")
HUD_OPTIONS_SUMMARY = ("HUD Colours, HUD Style and Movable HUD: recolour the HUD and the menus, Skate 3's, 2's or 1's HUD, move and size "
                       "every part of the HUD.")
# ==== PB Leaderboard ==== a built-in mod's own switches (its page in the game, Game Settings > Mods > <mod>) on its card's details too
# (user, 2026-12-11: "where is the toggle to turn on and off auto demo pbs"): config key -> (mod id, [(storage key, name, line)]). The
# game reads them from the mod's storage at each run (viewer/examples/pb_book.hpp pb::setting); both start on.
MOD_PAGE_SWITCHES = {"pb_leaderboard": ("pb-leaderboard", (
    ("ghost", "PB Ghost", "Your best run with a demo skates beside you, see-through and wearing that run's skater, in Party Play and on "
                          "your online turns (only you see it)."),
    ("auto_demo", "Auto Save PB Demos", "A new PB saves its run as a demo in the demos' PBs folder (Replay Editor > Load Demo > PBs folder)."),
))}


def _local_time(stamp: str) -> str:
    """An activity's time (kept in UTC) on this PC's clock, always as wide: 2026-12-25 20:17."""
    try: return datetime.fromisoformat(stamp).astimezone().strftime("%Y-%m-%d %H:%M")
    except ValueError: return stamp[:16].replace("T", " ")


class WorkerSignals(QObject):
    result = pyqtSignal(object)
    error = pyqtSignal(object)


class Worker(QRunnable):
    def __init__(self, function: object):
        super().__init__(); self.function = function; self.signals = WorkerSignals()

    def run(self) -> None:
        try: self.signals.result.emit(self.function())
        except Exception as exc: self.signals.error.emit(exc)


class MainWindow(QMainWindow):
    game_exited = pyqtSignal(int)
    install_progress = pyqtSignal(str, int)  # what the import is doing, percent (from the import's thread)
    EDGE = 7
    SETTINGS_PAGE, CONTROLLERS_PAGE = 3, 4  # main.ui's pages: home, mods, profiles, settings, controllers

    def __init__(self, services: Services):
        super().__init__()
        self.services = services; self.selected_mod = ""; self.force_exit = False; self.details_animation = None
        self.pool = QThreadPool.globalInstance(); self.last_verification = None
        self.discord = None  # ==== discord ==== the launcher's Discord status (start_discord_status: main.py, never the tests)
        self.setWindowFlags(Qt.FramelessWindowHint | Qt.Window)
        self.setAttribute(Qt.WA_TranslucentBackground, True)
        self.setWindowTitle("Skate 3 Community Edition")
        self.setWindowIcon(QIcon(str(services.paths.resources / "assets" / "branding" / "logo_orange.png")))
        self.setMouseTracking(True); self.resize(1200, 750)
        self.content = QWidget(self)
        self.ui = Ui_MainWindowForm(); self.ui.setupUi(self.content)
        self.setCentralWidget(self.content)
        self.titlebar = TitleBar(self, services.paths.resources); layout = self.ui.titleHost.layout()
        if layout is None:
            from PyQt5.QtWidgets import QVBoxLayout
            layout = QVBoxLayout(self.ui.titleHost); layout.setContentsMargins(0, 0, 0, 0)
        layout.addWidget(self.titlebar)
        self._style()
        self._configure_home_layout()
        self.controllers = ControllersPage(); self.ui.controllersHostLayout.addWidget(self.controllers); self.controllers_override = None
        self.controllers.contents_changed.connect(lambda: self._fit_timer.start())  # other boxes (a keyboard's): fit again
        self._build_settings_tabs()
        self._add_cosmetic_builder()
        self._mod_view = "grid"; self._mod_filter = "all"; self._pictures = {}; self._configure_mods_page()
        self._scroll_home_page()  # after the Mods page's buttons: moving a page shows (and styles) the next one
        # only the Controllers page scales itself to fit (gui/ui_scale.py); every other page and the sidebar stay full size
        self.ui_scale = 1.0; self._ui_needs = {}; self.scaler = ui_scale.WindowScaler(self.ui.controllersPage, self._base_qss)
        self._fit_timer = QTimer(self); self._fit_timer.setSingleShot(True); self._fit_timer.setInterval(40); self._fit_timer.timeout.connect(self._fit_ui_scale)
        self._connect(); self.clear_mod_details(); self.tray = TrayController(self, self.launch_game, services.paths.resources)
        self.watcher = QFileSystemWatcher([str(services.paths.data), str(services.paths.profiles), str(services.paths.mods)], self)
        self._refresh_timer = QTimer(self); self._refresh_timer.setSingleShot(True); self._refresh_timer.setInterval(100); self._refresh_timer.timeout.connect(self.refresh)
        self.watcher.directoryChanged.connect(lambda _: self._refresh_timer.start())  # the window's own timer: none left once it closes
        self.game_exited.connect(self._on_game_exit)
        self._restore_geometry(); self.refresh(); QTimer.singleShot(0, self.verify_async)
        self._drawn = 0
        self._ready_timer = QTimer(self); self._ready_timer.setSingleShot(True); self._ready_timer.setInterval(600); self._ready_timer.timeout.connect(self._ready_controllers)

    def _configure_home_layout(self) -> None:
        self._logo = QPixmap(str(self.services.paths.resources / "assets" / "branding" / "logo_orange.png")); self._fit_logo()
        self.ui.editionLabel.setText("COMMUNITY EDITION")
        self.ui.sideLayout.setContentsMargins(14, 40, 14, 18)  # the sidebar runs from the window's top (the title strip is beside it)
        self._drag_widgets = (self.ui.sidebar, self.ui.brandLabel, self.ui.editionLabel)
        for widget in self._drag_widgets: widget.installEventFilter(self)
        self.ui.sideLayout.setSpacing(3)
        self.ui.sideLayout.itemAt(2).spacerItem().changeSize(20, 26, QSizePolicy.Minimum, QSizePolicy.Fixed)
        for widget in (self.ui.statusLabel, self.ui.profileStatusLabel):
            widget.hide()
        self.ui.homeLayout.setContentsMargins(30, 13, 30, 26)
        self.ui.heroLayout.setContentsMargins(28, 0, 12, SkaterStage.GROUND)
        self.ui.heroCopy.setMinimumWidth(0)
        self.ui.heroCopyLayout.itemAt(2).spacerItem().changeSize(20, 12, QSizePolicy.Minimum, QSizePolicy.Fixed)  # title, build and Play stay together, in the middle
        self.ui.heroCopyLayout.setContentsMargins(0, 4, 0, 10)
        self.ui.heroCopyLayout.insertStretch(0, 1); self.ui.heroCopyLayout.addStretch(1)
        self.ui.heroCopy.setSizePolicy(QSizePolicy.Ignored, QSizePolicy.Preferred)
        # the stage in place of the picture (gui/skater_stage.py), the whole card behind the words: the player's own skater, riding
        self.ui.heroLayout.removeWidget(self.ui.heroImage); self.ui.heroImage.hide(); self.ui.heroLayout.addStretch(1)
        self.ui.heroLayout.setStretch(0, 1); self.ui.hero.setMinimumHeight(228)
        self.stage = SkaterStage(self.ui.hero); self.stage.lower()
        self.film = Film(self, lambda: str(self.services.settings.get("game.executable") or ""), self.services.paths.data / "skater",
                         lambda: self.services.launcher.running)
        self.film.note.connect(self.stage.set_caption); self.film.ready.connect(lambda: self.stage.set_reel(kept(self.film.folder)))
        self.ui.verificationLabel.setMinimumWidth(0)
        self.ui.verificationLabel.setSizePolicy(QSizePolicy.Ignored, QSizePolicy.Preferred)
        self.ui.verificationLabel.setTextFormat(Qt.PlainText)
        # four cards of one width under the header (Play Time added 2026-11-29); the game's path is one line cut short in the middle
        # (the whole path in its tooltip) instead of widening or lengthening its card
        for i in range(self.ui.summaryLayout.count()): self.ui.summaryLayout.setStretch(i, 1)
        for frame in (self.ui.modsSummary, self.ui.profileSummary, self.ui.installSummary, self.ui.playTimeSummary):
            frame.setMinimumWidth(0); frame.setSizePolicy(QSizePolicy.Ignored, QSizePolicy.Preferred)
        self.ui.exePathLabel.setTextFormat(Qt.PlainText); self.ui.exePathLabel.setWordWrap(False)
        self.ui.exePathLabel.setMinimumWidth(0); self.ui.exePathLabel.setSizePolicy(QSizePolicy.Ignored, QSizePolicy.Preferred)
        self.ui.exePathLabel.installEventFilter(self)
        # the four cards alike: a heading, what it is about, and what there is to press on one line along the bottom
        self.ui.homeLayout.setSpacing(12); self.ui.summaryLayout.setSpacing(12)
        for i, share in ((self.ui.homeLayout.indexOf(self.ui.hero), 3), (self.ui.homeLayout.indexOf(self.ui.activityList), 2)):
            self.ui.homeLayout.setStretch(i, share)  # a tall window's room goes to the skater and the activity, not to the cards
        for frame in (self.ui.modsSummary, self.ui.profileSummary, self.ui.installSummary, self.ui.playTimeSummary):
            box = frame.layout(); box.setContentsMargins(13, 13, 13, 14); box.setSpacing(8)
            box.insertStretch(2, 1)
        self.ui.activityList.setItemDelegate(DatedLine(self.ui.activityList))
        self.ui.activityList.setSelectionMode(QListView.NoSelection); self.ui.activityList.setFocusPolicy(Qt.NoFocus)  # to read, not to pick from
        for label in (self.ui.modsCountLabel, self.ui.dependencyLabel, self.ui.playTimeLabel): label.setWordWrap(True)  # the narrowest window: two lines, not cut off
        self.ui.playButton.setIcon(icon("play", INK)); self.ui.playButton.setIconSize(QSize(20, 20))
        self.ui.supportButton.setIcon(icon("heart", "#ff7400")); self.ui.importModButton.setIcon(icon("plus", INK))

    def _fit_logo(self) -> None:
        """The sidebar's logo gives way in a short window, so it never runs into the words under it; sharp at any Windows scaling."""
        side, ratio = max(72, min(116, self.height() - 524)), self.devicePixelRatioF()
        if self.ui.brandLabel.property("drawn") == (side, ratio): return
        picture = self._logo.scaled(round(side * ratio), round(side * ratio), Qt.KeepAspectRatio, Qt.SmoothTransformation)
        picture.setDevicePixelRatio(ratio)
        self.ui.brandLabel.setPixmap(picture); self.ui.brandLabel.setFixedHeight(side); self.ui.brandLabel.setProperty("drawn", (side, ratio))

    def _scroll_home_page(self) -> None:
        """A short window: the activity list shrinks first, then the page scrolls (it overlapped itself at 125% and up)."""
        self.ui.activityList.setMinimumHeight(60)  # so it still fits the smallest window at 100%
        self.ui.pages.removeWidget(self.ui.homePage); self.ui.pages.insertWidget(0, scroll_area(self.ui.homePage))

    def _style(self) -> None:
        QDir.addSearchPath("assets", str(self.services.paths.resources / "assets"))
        self._base_qss = stylesheet(self.services.paths.resources)
        if self._base_qss: self.setStyleSheet(self._base_qss)

    def _update_window_shape(self) -> None:
        """Rounded corners with a thin outline (main.qss MainWindowForm / sidebar), square and edge to edge when maximised
        (user, 2026-11-28: "round the corners"). The window is see-through outside the rounded content, so the corners are
        drawn smooth; the old window mask cut them with a jagged edge."""
        square = self.isMaximized() or self.isFullScreen()
        self.clearMask()
        if self.content.property("square") != square:
            self.content.setProperty("square", square)
            for w in (self.content, self.ui.sidebar):
                w.style().unpolish(w); w.style().polish(w); w.update()
        edge = 0 if square else 1  # room for the outline
        self.ui.rootLayout.setContentsMargins(edge, edge, edge, edge)
        self.titlebar.maximise.update()

    def begin_edge_resize(self, global_pos) -> bool:
        """A press within EDGE of the window's border (on the window or on the title strip / sidebar over it) resizes it."""
        if self.isMaximized() or not hasattr(self.windowHandle(), "startSystemResize"):
            return False
        pos = self.mapFromGlobal(global_pos); x, y, w, h = pos.x(), pos.y(), self.width(), self.height(); edges = Qt.Edges()
        if x <= self.EDGE: edges |= Qt.LeftEdge
        elif x >= w - self.EDGE: edges |= Qt.RightEdge
        if y <= self.EDGE: edges |= Qt.TopEdge
        elif y >= h - self.EDGE: edges |= Qt.BottomEdge
        return bool(edges) and bool(self.windowHandle().startSystemResize(edges))

    def _sidebar_drag(self, event: QEvent) -> bool:
        """The sidebar's empty space and logo move the window like the title strip (the strip is only above the page now)."""
        if event.type() == QEvent.MouseButtonDblClick and event.button() == Qt.LeftButton:
            self.titlebar.toggle_maximise(); return True
        if event.type() != QEvent.MouseButtonPress or event.button() != Qt.LeftButton:
            return False
        if self.begin_edge_resize(event.globalPos()):
            return True
        handle = self.windowHandle()
        return bool(handle is not None and hasattr(handle, "startSystemMove") and handle.startSystemMove())

    def _connect(self) -> None:
        self.nav = [(self.ui.homeButton, 0), (self.ui.modsButton, 1), (self.ui.profilesButton, 2), (self.ui.settingsButton, self.SETTINGS_PAGE), (self.ui.controllersButton, self.CONTROLLERS_PAGE),
                    (self.cosmetic_builder_button, self.COSMETIC_BUILDER_PAGE), (self.export_assets_button, self.EXPORT_ASSETS_PAGE),
                    (self.cfss_importer_button, self.CFSS_IMPORTER_PAGE), (self.saved_skaters_button, self.SAVED_SKATERS_PAGE),
                    (self.reel_button, self.REEL_PAGE)]
        names = ("home", "mods", "profiles", "settings", "controllers", "builder", "export", "import", "skaters", "reel")
        for (button, _), name in zip(self.nav, names): button.setIcon(icon(name, "#a6b0b6", on=INK)); button.setIconSize(QSize(18, 18))
        for button, page in self.nav:
            button.setCheckable(True); button.clicked.connect(lambda _=False, i=page: self.navigate(i)); button.setFocusPolicy(Qt.TabFocus)
        self.ui.manageProfilesButton.clicked.connect(lambda: self.navigate(2)); self.ui.playButton.clicked.connect(self.launch_game)
        self.ui.supportButton.setCursor(Qt.PointingHandCursor); self.ui.supportButton.clicked.connect(lambda: QDesktopServices.openUrl(QUrl(SUPPORT_URL)))
        self.ui.changeExeButton.clicked.connect(self.choose_executable); self.browse_exe_button.clicked.connect(self.choose_executable); self.verify_exe_button.clicked.connect(self.verify)
        self.exe_edit.editingFinished.connect(self.save_launch_settings); self.args_edit.editingFinished.connect(self.save_launch_settings)
        self.ui.profileCombo.currentIndexChanged.connect(self.select_profile); self.ui.importModButton.clicked.connect(self.import_mod)
        self.ui.gridButton.clicked.connect(lambda: self.set_mod_view("grid")); self.ui.listButton.clicked.connect(lambda: self.set_mod_view("list"))
        self.open_logs_button.clicked.connect(lambda: QDesktopServices.openUrl(QUrl.fromLocalFile(str(self.services.paths.logs))))
        self.ui.modSearch.textChanged.connect(self.refresh_mods); self.ui.modList.currentItemChanged.connect(self.show_mod)
        self.ui.modList.itemChanged.connect(self.mod_checkbox_changed)
        self.ui.toggleModButton.clicked.connect(self.toggle_mod); self.ui.removeModButton.clicked.connect(self.remove_mod)
        self.ui.closeDetailsButton.clicked.connect(self.close_mod_details)
        self.ui.createProfileButton.clicked.connect(self.create_profile); self.ui.renameProfileButton.clicked.connect(self.rename_profile); self.ui.duplicateProfileButton.clicked.connect(self.duplicate_profile); self.ui.deleteProfileButton.clicked.connect(self.delete_profile)
        self.ui.importProfileButton.clicked.connect(self.import_profile); self.ui.exportProfileButton.clicked.connect(self.export_profile)
        self.ui.profilesList.itemActivated.connect(lambda item: self.services.profiles.select(item.data(Qt.UserRole)) or self.refresh())
        self._install_queue: list[Path] = []
        self.install_bar = QProgressDialog("", None, 0, 100, self); self.install_bar.setWindowTitle("Importing"); self.install_bar.setMinimumWidth(440)
        self.install_bar.setMinimumDuration(500); self.install_bar.setAutoReset(False)  # (a small mod is in before it would show)
        self.install_bar.setWindowFlag(Qt.WindowCloseButtonHint, False); self.install_bar.reset()  # (a new one shows itself unasked)
        self.install_progress.connect(self._show_install_progress)
        self.drop_overlay = QLabel("Drop files here to install", self); self.drop_overlay.setObjectName("dropOverlay"); self.drop_overlay.setAlignment(Qt.AlignCenter); self.drop_overlay.hide()
        arrow = QLabel(); arrow.setPixmap(pixmap("import", "#ff7400", 40)); box = QVBoxLayout(self.drop_overlay)  # over the words (mods.qss)
        box.addStretch(); box.addWidget(arrow, 0, Qt.AlignHCenter); box.addSpacing(96); box.addStretch()
        self.setAcceptDrops(True); self.navigate(0)
        self.content.setFocus()  # (else the window opens with the keyboard's ring on Home)

    def navigate(self, index: int) -> None:
        self.ui.pages.setCurrentIndex(index)
        for button, page in self.nav: button.setChecked(page == index)
        if index == self.CONTROLLERS_PAGE and hasattr(self, "_fit_timer"): self._fit_ui_scale()  # sized before its first frame

    # ==== Settings ==== (user, 2026-11-28: "clean up the settings"): Game = the game's config.ini (gui/game_settings_panel.py),
    # Launch = which skate 3.exe and how it starts, Developer = the mod-making tools and the [dev] testing settings
    def _build_settings_tabs(self) -> None:
        tabs = self.ui.settingsTabs
        # ==== settings search ==== (user 2026-12-20) one box over every tab: the rows whose words match, the tabs without any hidden
        self.settings_search = QLineEdit(); self.settings_search.setObjectName("settingsSearch")
        self.settings_search.setPlaceholderText("Search settings"); self.settings_search.setClearButtonEnabled(True)
        self.settings_search.addAction(icon("search", "#a6b0b6"), QLineEdit.LeadingPosition)
        gutter = SCROLLBAR_WIDTH + 6  # the tabs' cards stop this far short of their right edge (their scroll bar's room)
        self.ui.settingsLayout.setContentsMargins(30, 26, 30 - gutter, 26)
        self.settings_no_match = QLabel(); self.settings_no_match.setObjectName("settingsNoMatch"); self.settings_no_match.setTextFormat(Qt.PlainText)
        self.settings_no_match.setWordWrap(True); self.settings_no_match.hide()
        box = QVBoxLayout(); box.setContentsMargins(0, 0, gutter, 0); box.setSpacing(10)
        box.addWidget(self.settings_search); box.addWidget(self.settings_no_match)
        self.ui.settingsLayout.insertLayout(self.ui.settingsLayout.indexOf(tabs), box)
        self.settings_search.textChanged.connect(self._search_settings)
        self.game_settings = GameSettingsPanel(); tabs.addTab(self.game_settings, "Game"); self.game_settings.browsed.connect(self.settings_search.clear)
        launch = QWidget(); layout = QVBoxLayout(launch); layout.setContentsMargins(0, 0, 6, 0); layout.setSpacing(8)
        self.exe_edit = QLineEdit(); self.exe_edit.setPlaceholderText("skate 3.exe")
        self.browse_exe_button = QPushButton("Browse…"); self.verify_exe_button = QPushButton("Verify")
        exe = QWidget(); row = QHBoxLayout(exe); row.setContentsMargins(0, 0, 0, 0); row.setSpacing(8)
        row.addWidget(self.exe_edit, 1); row.addWidget(self.browse_exe_button); row.addWidget(self.verify_exe_button)
        self.args_edit = QLineEdit(); self.args_edit.setPlaceholderText("None")
        self.open_logs_button = QPushButton("Open folder"); self.open_logs_button.setMinimumWidth(170)
        for button in (self.browse_exe_button, self.verify_exe_button): button.setMinimumWidth(104)
        layout.addWidget(section_title("Game"))
        card = SettingsCard()
        card.add_row(setting_row("Game executable", "The Community Edition's skate 3.exe. Verify checks that it is a build this launcher supports.", exe, below=True))
        card.add_row(setting_row("Launch options", "Extra command-line options for the game. Most players leave this empty.", self.args_edit, below=True))
        layout.addWidget(card); layout.addSpacing(2)
        layout.addWidget(section_title("Launcher"))
        card = SettingsCard(); card.add_row(setting_row("Logs", "The launcher's log files, for bug reports.", self.open_logs_button))
        self._add_update_rows(card)
        layout.addWidget(card); layout.addStretch(1)
        tabs.addTab(scroll_area(launch, GutterScrollArea), "Launch"); tabs.setCurrentIndex(0)

    def _search_settings(self, text: str) -> None:
        tabs = self.ui.settingsTabs
        current = tabs.currentIndex()  # (hiding the current tab moves to its neighbour: the first with a match is wanted)
        hits = []
        for i in range(tabs.count()):
            page = tabs.widget(i)
            hits.append(filter_setting_rows(page, text))
            for panel in [page, *page.findChildren(GameSettingsPanel)]:
                if not isinstance(panel, GameSettingsPanel): continue
                if panel.search != text: panel.scroll.verticalScrollBar().setValue(0)  # what was found starts at the top
                panel.search = text; panel.show_category()  # (its rows are rebuilt when config.ini changes)
        query = bool(text.strip())
        self.settings_no_match.setText(f'No settings match "{text.strip()}".'); self.settings_no_match.setVisible(query and not any(hits))
        for i, n in enumerate(hits): tabs.setTabVisible(i, not query or n > 0 or not any(hits))  # no match at all: every tab stays
        if query and any(hits) and not hits[current]: tabs.setCurrentIndex(next(i for i, n in enumerate(hits) if n))

    # ==== updates ==== (user, 2026-12-07: "checks for updates on launch and then asks the user to download the new version",
    # "make auto updating disablable and all test builds have that off", "keep the last build for rollback"; backend/updater.py)
    def _add_update_rows(self, card: SettingsCard) -> None:
        from backend.updater import Updater
        self.updater = Updater.for_services(self.services); self._pending_update = None
        self.auto_update_box = ToggleSwitch(bool(self.services.settings.load()["updates"].get("check_on_launch", True)))
        self.auto_update_box.toggled.connect(lambda on: self.services.settings.set("updates.check_on_launch", bool(on)))
        card.add_row(setting_row("Automatic updates", "Check GitHub for a new build when the launcher starts, and ask before installing it.",
                                 self.auto_update_box))
        self.update_status = StatusLine(); self.update_status.setObjectName("settingDescription")
        self.check_updates_button = QPushButton("Check now"); self.check_updates_button.setMinimumWidth(170); self.check_updates_button.clicked.connect(lambda: self.check_updates(manual=True))
        row = card.add_row(setting_row("Updates", "The launcher and the game from the Community Edition's GitHub releases.", self.check_updates_button))
        row.layout().addWidget(self.update_status)  # what the check found, the row's whole width
        self.rollback_button = QPushButton("Roll back…"); self.rollback_button.setMinimumWidth(170); self.rollback_button.clicked.connect(self.roll_back_update)
        self.rollback_row = card.add_row(setting_row("Roll back", "Put back the build from before the last update.", self.rollback_button))
        self._refresh_update_rows()

    def _refresh_update_rows(self) -> None:
        previous = self.updater.previous()
        self.rollback_row.setProperty("unavailable", previous is None)  # (the settings search leaves it hidden)
        self.rollback_row.setVisible(previous is not None)
        if previous is not None:
            self.rollback_button.setText(f"Roll back to build {previous['build_id']}…" if previous.get("build_id") else "Roll back…")

    def _say_update(self, text: str, bad: bool = False) -> None:
        self._mark(self.update_status, "bad", bad); self.update_status.setText(text[:1].upper() + text[1:])

    def start_update_check(self, after_update: bool = False) -> None:
        """main.py, once the window is up: the check on launch (when on), and "updated" after an update restarted the launcher."""
        if after_update:
            from backend.verification import read_pack_build
            build = read_pack_build(self.services.paths.root / "skate 3.exe") or ""
            QTimer.singleShot(400, lambda: QMessageBox.information(self, "Updated", "Skate 3 Community Edition is updated" + (f": build {build}." if build else ".")))
        if self.updater.check_on_launch():
            QTimer.singleShot(1500, lambda: self.check_updates(manual=False))

    def check_updates(self, manual: bool = True) -> None:
        self.check_updates_button.setEnabled(False); self._say_update("Checking GitHub…")
        def done(result: object) -> None:
            self.check_updates_button.setEnabled(True)
            latest = result.latest.label() if result.latest else ""
            self._say_update({"update": f"Update available: {latest}", "current": f"Up to date: {latest}",
                                        "unknown": f"This folder's build is not a GitHub release. Latest: {latest}",
                                        "skipped": f"Skipped: {latest}", "none": "No releases on GitHub yet",
                                        "unsigned": f"{latest} is on GitHub but not signed yet"}[result.status])
            if result.status == "update" or (manual and result.status in ("unknown", "skipped")):
                if self.services.launcher.running: self._pending_update = result  # asked when the game closes
                else: self.offer_update(result)
            elif manual and result.status == "current":
                QMessageBox.information(self, "Updates", f"You have the latest build: {latest}.")
            elif manual and result.status == "unsigned": self._say_unsigned(latest)
        def failed(exc: Exception) -> None:
            self.check_updates_button.setEnabled(True); self._say_update(f"Could not check: {exc}", bad=True)
            if manual: QMessageBox.warning(self, "Updates", str(exc))
        self._work(lambda: self.updater.check(force=manual), done, failed)

    def _say_unsigned(self, latest: str) -> None:
        self._say_update(f"{latest} is on GitHub but not signed yet")
        QMessageBox.information(self, "Updates", f"{latest[:1].upper()}{latest[1:]} is on GitHub but its signature (the sce-release .sig file) is not, "
                                "so it cannot be installed yet. Check again later.")

    def offer_update(self, result: object) -> None:
        from .update_dialog import UpdatePromptDialog
        dialog = UpdatePromptDialog(result, self); dialog.exec_()
        if dialog.choice == "skip": self.updater.skip(result.latest); self._say_update(f"Skipped: {result.latest.label()}")
        elif dialog.choice == "update": self.run_update(result)

    def update_and_play(self, game_pid: int = 0) -> None:
        """==== update check ==== The game's Options > Check for Updates > Yes (main.py --update-and-play PID; the game closes itself): once
        it has ended, the update with no second question (the player said yes in the game), then the game again, which starts where the
        player was (its last-position.txt). Nothing newer, or no update after all: the game again as it is."""
        from .update_dialog import UpdatePromptDialog
        self._pending_update = None  # (this launcher's own offer, waiting or on show: the player has just answered it in the game)
        for prompt in self.findChildren(UpdatePromptDialog): prompt.reject()
        self.show_and_raise(); self._say_update("Waiting for Skate 3 to close…")
        def work() -> object:
            from backend.updater import wait_for_process
            if game_pid > 0: wait_for_process(game_pid, timeout=60.0)
            return self.updater.check(force=True)
        def done(result: object) -> None:
            if result.status in ("update", "unknown", "skipped"): self.run_update(result, play=True); return
            if result.status == "unsigned": self._say_unsigned(result.latest.label())
            else: self._say_update(f"Up to date: {result.latest.label()}" if result.latest else "No releases on GitHub yet")
            self.launch_game()
        def failed(exc: Exception) -> None:
            self._say_update(f"Could not update: {exc}", bad=True); QMessageBox.warning(self, "Updates", str(exc)); self.launch_game()
        self._work(work, done, failed)

    def run_update(self, result: object, play: bool = False) -> None:
        from backend.updater import UpdateCancelled
        from .update_dialog import UpdateProgressDialog, UpdateSignals
        if self.services.launcher.running:
            QMessageBox.warning(self, "Updates", "Close Skate 3 to update it."); return
        progress = UpdateProgressDialog(result, self); signals = UpdateSignals(progress); signals.progress.connect(progress.set_progress)
        def work() -> bool:
            staged = self.updater.download(result, signals.progress.emit, progress.is_cancelled)
            signals.progress.emit("", 0, 0)
            return self.updater.install(result, staged, self.services.launcher.running)
        def done(restart: object) -> None:
            progress.done(0)
            if restart: self._restart_launcher(play); return
            if play: self.verify_async(); self._refresh_update_rows(); self.launch_game(); return  # ==== update check ==== back into the game
            QMessageBox.information(self, "Updated", f"Skate 3 is now {result.latest.label()}.")
            self.verify_async(); self._refresh_update_rows(); self._say_update(f"Up to date: {result.latest.label()}")
        def failed(exc: Exception) -> None:
            progress.done(0); self.verify_async(); self._refresh_update_rows()  # (the game can be the new one when only the launcher failed)
            if not isinstance(exc, UpdateCancelled): self._update_failed(str(exc), result.latest.page)
            if play: self.launch_game()  # (it closed itself for the update)
        progress.show(); self._work(work, done, failed)

    def _update_failed(self, text: str, page: str) -> None:
        box = QMessageBox(QMessageBox.Warning, "Update failed", text, QMessageBox.Close, self)
        open_page = box.addButton("Open release page", QMessageBox.ActionRole); box.setDefaultButton(QMessageBox.Close); box.exec_()
        if box.clickedButton() is open_page: QDesktopServices.openUrl(QUrl(page))

    def _restart_launcher(self, play: bool = False) -> None:
        """The new launcher.exe is in place: start it (it waits for this one to end; `play`: it starts the game) and quit."""
        try: self.updater.relaunch(("--play",) if play else ())
        except OSError as exc:
            QMessageBox.warning(self, "Updated", f"The launcher was updated but could not restart itself ({exc}). Start launcher.exe again.")
            if play: self.launch_game()
            return
        # The normal close first (settings saved, the controllers page stopped), then end the process at once: Qt's teardown after
        # QApplication.quit ended this launcher with an access violation (0xC0000005) in the end-to-end test, after all the work.
        self.force_exit = True; self.close(); QTimer.singleShot(0, self._exit_for_update)

    def _exit_for_update(self) -> None:
        import logging, os
        self.film.stop(); self.stop_discord_status(); logging.shutdown()
        os._exit(0)  # the new launcher waits for this process; its lock file is stale once this pid is gone (QLockFile)

    def roll_back_update(self) -> None:
        previous = self.updater.previous()
        if previous is None: return
        build = f"build {previous['build_id']}" if previous.get("build_id") else "the earlier build"
        if not self._sure("Roll back", f"Put back {build}? The current build is kept, so you can update again later."): return
        def done(restart: object) -> None:
            if restart: self._restart_launcher(); return
            QMessageBox.information(self, "Roll back", f"Skate 3 is back to {build}."); self.verify_async(); self._refresh_update_rows()
        self._work(lambda: self.updater.roll_back(self.services.launcher.running), done, lambda exc: QMessageBox.warning(self, "Roll back", str(exc)))

    # ==== Cosmetic Builder ==== the builder's sidebar button and page (gui/cosmetic_builder_page.py, backend/cosmetic_builder.py);
    # always shown (user 2026-12-20: no developer mode toggle)
    def _add_cosmetic_builder(self) -> None:
        work = self.services.paths.data / "cosmetic_builder"; work.mkdir(parents=True, exist_ok=True)
        self.cosmetic_builder = CosmeticBuilderPage(lambda: str(self.services.settings.get("game.executable") or ""), self._install_built_pack, work)
        self.COSMETIC_BUILDER_PAGE = self.ui.pages.addWidget(self.cosmetic_builder)
        self.cosmetic_builder_button = QPushButton("Cosmetic Builder")
        self.ui.sideLayout.insertWidget(self.ui.sideLayout.indexOf(self.ui.controllersButton) + 1, self.cosmetic_builder_button)
        # ==== Export Assets ==== an Edit Skater item's model as a .glb / .obj (gui/export_assets_page.py)
        self.export_assets = ExportAssetsPage(lambda: str(self.services.settings.get("game.executable") or ""), work / "exports")
        self.EXPORT_ASSETS_PAGE = self.ui.pages.addWidget(scroll_area(self.export_assets))
        self.export_assets_button = QPushButton("Export Assets")
        self.ui.sideLayout.insertWidget(self.ui.sideLayout.indexOf(self.cosmetic_builder_button) + 1, self.export_assets_button)
        # ==== CFSS Importer ==== (every player) an RPCS3 .cfss skater package as a cosmetics pack + a Swap Skater
        self.cfss_importer = CfssImporterPage(lambda: str(self.services.settings.get("game.executable") or ""), self._install_built_pack,
                                              self.services.paths.data / "cfss_import")
        self.CFSS_IMPORTER_PAGE = self.ui.pages.addWidget(self.cfss_importer)
        self.cfss_importer_button = QPushButton("CFSS Importer")
        self.ui.sideLayout.insertWidget(self.ui.sideLayout.indexOf(self.export_assets_button) + 1, self.cfss_importer_button)
        # ==== Saved Skaters ==== (every player) the Swap Skater setups: seen, exported with their cosmetics packs, imported
        self.saved_skaters = SavedSkatersPage(lambda: str(self.services.settings.get("game.executable") or ""), self.services.paths.mods,
                                              lambda sce: self.services.mods.install(sce).id, self._enable_imported_pack,
                                              self.services.paths.data / "saved_skaters")
        self.SAVED_SKATERS_PAGE = self.ui.pages.addWidget(self.saved_skaters)
        self.saved_skaters_button = QPushButton("Saved Skaters")
        self.ui.sideLayout.insertWidget(self.ui.sideLayout.indexOf(self.cfss_importer_button) + 1, self.saved_skaters_button)
        # ==== Reel ==== (every player) the demos and saved replays: exported, renamed, deleted, rendered (gui/reel_page.py)
        self.reel = ReelPage(lambda: str(self.services.settings.get("game.executable") or ""), self.services.paths.data / "reel")
        self.REEL_PAGE = self.ui.pages.addWidget(self.reel)
        self.reel_button = QPushButton("Reel")
        self.ui.sideLayout.insertWidget(self.ui.sideLayout.indexOf(self.saved_skaters_button) + 1, self.reel_button)
        developer = QWidget(); layout = QVBoxLayout(developer); layout.setContentsMargins(0, 0, 0, 0); layout.setSpacing(8)
        self.testing_settings = GameSettingsPanel(developer=True)  # config.ini's [dev] keys
        layout.addWidget(self.testing_settings, 1)
        self.ui.settingsTabs.addTab(developer, "Developer")

    def _enable_imported_pack(self, mod_id: str) -> None: # ==== Saved Skaters ==== an imported skater's pack, on in the active profile
        self.services.mods.set_enabled(mod_id, self.services.settings.get("active_profile"), True, confirmed=True)
        self.refresh()

    def _install_built_pack(self, folder: Path) -> str:
        metadata = self.services.mods.install_folder(folder, replace=True)
        self.services.mods.set_enabled(metadata.id, self.services.settings.get("active_profile"), True, confirmed=True)
        self.refresh()
        return f"Installed and enabled {metadata.name} ({metadata.id}): its items are in Edit Skater from the next launch."

    def show_controllers(self, input_configs: str | None = None) -> None:
        """The Controllers page in front (the game's F8 / `skate 3.exe -controller`), on `input_configs` when given."""
        if input_configs: self.controllers_override = Path(input_configs)
        self.refresh(); self.navigate(self.CONTROLLERS_PAGE); self.show_and_raise()

    def refresh(self) -> None:
        settings = self.services.settings.load(); profiles = self.services.profiles.list(); active = settings["active_profile"]
        profile = self.services.profiles.get(active)
        valid = bool(self.last_verification and self.last_verification.path == settings["game"]["executable"] and self.last_verification.valid)
        self.ui.statusLabel.setText("●  READY" if valid else "●  NOT READY"); self.ui.statusLabel.setStyleSheet("color:#73d895" if valid else "color:#f08b65")
        self.ui.profileStatusLabel.setText(f"Profile: {profile.name}")
        self.ui.exePathLabel.setToolTip(settings["game"]["executable"]); self._show_exe_path(); self.exe_edit.setText(settings["game"]["executable"]); self.args_edit.setText(settings["game"]["launch_arguments"])
        self.ui.profileCombo.blockSignals(True); self.ui.profileCombo.clear()
        chosen = self._selected_profile(); self.ui.profilesList.clear(); played = self._show_play_time(profile)
        for p in profiles:
            hours = f"   ·   {format_duration(played.for_profile(p.id))} played" if played and played.for_profile(p.id) >= 60 else ""
            self.ui.profileCombo.addItem(p.name, p.id); item = QListWidgetItem(f"{p.name}   ·   {len(p.enabled_mods)} enabled{hours}"); item.setData(Qt.UserRole, p.id); self.ui.profilesList.addItem(item)
            count = len(p.enabled_mods)
            item.setData(PROFILE_NAME, p.name); item.setData(PROFILE_DETAIL, f"{count} installed mod{'' if count == 1 else 's'} enabled{hours}"); item.setData(PROFILE_ACTIVE, p.id == active)
            if p.id == active: item.setData(Qt.AccessibleTextRole, item.text() + ", active")
            if p.id == chosen: self.ui.profilesList.setCurrentItem(item)  # (the data folder's watcher refreshes while you choose)
        self._update_profile_buttons()
        self.ui.profileCombo.setCurrentIndex(max(0, self.ui.profileCombo.findData(active))); self.ui.profileCombo.blockSignals(False)
        self.set_mod_view(settings["ui"].get("mod_view", "grid"), save=False)
        self.controllers.set_input_configs(self.controllers_override or input_configs_for(settings["game"]["executable"]))
        self.game_settings.set_file(config_for(settings["game"]["executable"])); self.testing_settings.set_file(config_for(settings["game"]["executable"]))
        self.ui.activityList.clear()
        for event in self.services.activity.list(10):
            item = QListWidgetItem(event["message"]); item.setData(Qt.UserRole, _local_time(event["timestamp"])); item.setData(Qt.AccessibleTextRole, f"{item.text()}, {item.data(Qt.UserRole)}")
            self.ui.activityList.addItem(item)
        self.refresh_mods()
        if self.settings_search.text(): self._search_settings(self.settings_search.text())  # (another config.ini: other tabs may hold it now)

    def _show_exe_path(self) -> None:
        """Home's Installation card: the game's path on one line, its folders cut short to the card's width (all of it in the tooltip)."""
        label = self.ui.exePathLabel; exe = label.toolTip(); fm = label.fontMetrics(); room = max(label.width(), 40)
        folder, slash, name = exe.replace("/", "\\").rpartition("\\"); room_left = room - fm.horizontalAdvance(slash + name)
        shown = fm.elidedText(folder, Qt.ElideMiddle, room_left) + slash + name if room_left > 0 else fm.elidedText(name, Qt.ElideMiddle, room)
        label.setText(shown if exe else "Not selected")

    def _show_play_time(self, profile) -> PlayTime | None:
        """Home's Play Time card (user, 2026-11-29: "make the launcher track hours"; backend/play_time.py): the total, the last
        session and, once more than one profile has been played, this profile's share. The data folder's watcher refreshes it
        each minute the game runs."""
        try:
            played = self.services.play_time.load()
        except (ValidationError, OSError, TypeError, ValueError):
            self.ui.playTimeLabel.setText("Not available"); self.ui.playTimeDetail.setText("play_time.json could not be read"); return None
        self.ui.playTimeLabel.setText(format_duration(played.total_seconds))
        lines = []
        if self.services.launcher.running:
            lines.append(f"Playing now, {format_duration(played.last_session_seconds)}" if played.last_session_seconds >= 60 else "Playing now")
        elif played.last_played:
            session = f" for {format_duration(played.last_session_seconds)}" if played.last_session_seconds >= 60 else ""
            lines.append(f"Last played {format_last_played(played.last_played)}{session}")
        mine = played.for_profile(profile.id)
        if played.total_seconds >= 60 and format_duration(mine) != format_duration(played.total_seconds):
            lines.append(f"{format_duration(mine)} on {profile.name}" if mine >= 60 else f"Not played on {profile.name} yet")
        self.ui.playTimeDetail.setText("\n".join(lines) if lines else "Counted while the game runs from here")
        return played

    # ==== Mods page ==== (user, 2026-11-28: "the mod cards do with some work"): cards drawn by gui/mod_cards.py, All / Enabled /
    # Built in / Installed buttons, a details panel with the mod's picture
    def _configure_mods_page(self) -> None:
        view = self.ui.modList
        self.mod_delegate = ModCardDelegate(view); view.setItemDelegate(self.mod_delegate)
        view.setMouseTracking(True); view.viewport().setAttribute(Qt.WA_Hover, True)
        view.setSpacing(0); view.setUniformItemSizes(True); view.setSelectionMode(QListView.SingleSelection); view.setEditTriggers(QListView.NoEditTriggers)
        view.setVerticalScrollMode(QListView.ScrollPerPixel); view.verticalScrollBar().setSingleStep(24); view.setHorizontalScrollBarPolicy(Qt.ScrollBarAlwaysOff)
        view.installEventFilter(self)
        self.mod_filter_group = QButtonGroup(self)
        for key, button in zip(MOD_FILTERS, (self.ui.modFilterAll, self.ui.modFilterEnabled, self.ui.modFilterBuiltin, self.ui.modFilterInstalled)):
            self.mod_filter_group.addButton(button); button.setProperty("segment", True)
            button.clicked.connect(lambda _=False, k=key: self.set_mod_filter(k))
        self.ui.modFilterAll.setChecked(True); self.ui.modSearch.addAction(icon("search", "#a6b0b6"), QLineEdit.LeadingPosition); self.ui.modSearch.setClearButtonEnabled(True)
        self.mod_view_group = QButtonGroup(self)
        for button in (self.ui.gridButton, self.ui.listButton):
            self.mod_view_group.addButton(button); button.setProperty("segment", True)
        self.ui.importModButton.setToolTip("Install a mod from an .sce or .zip package. You can also drop packages or mod folders on the window.")
        self.ui.detailBody.setTextFormat(Qt.PlainText); self.ui.detailMeta.setTextFormat(Qt.PlainText); self.ui.detailTitle.setTextFormat(Qt.PlainText)
        self.ui.detailInfo.setTextFormat(Qt.RichText); self.ui.detailInfo.setOpenExternalLinks(True); self.ui.detailInfo.setTextInteractionFlags(Qt.TextBrowserInteraction)
        for label in (self.ui.detailTitle, self.ui.detailMeta, self.ui.detailBody, self.ui.detailInfo):
            label.setMinimumWidth(1); label.setSizePolicy(QSizePolicy.Ignored, QSizePolicy.Preferred)
        self.ui.detailBody.setTextInteractionFlags(Qt.TextSelectableByMouse); self.ui.detailScroll.setFocusPolicy(Qt.NoFocus)
        self.hud_options_box = SettingsCard(); self.hud_options_box.setVisible(False)  # HUD Options' switches (show_mod)
        self.ui.detailInnerLayout.insertWidget(self.ui.detailInnerLayout.indexOf(self.ui.detailInfo) + 1, self.hud_options_box)
        # (methods, not lambdas, here: Qt drops a method with its window; a lambda ran after the window was collected and crashed)
        self.ui.detailScroll.verticalScrollBar().rangeChanged.connect(self._pad_detail_text)
        self.ui.closeDetailsButton.setIcon(icon("close", "#a6b0b6", size=16)); self.ui.closeDetailsButton.setAccessibleName("Close")
        self.mods_empty = QLabel(view.viewport()); self.mods_empty.setObjectName("modsEmpty"); self.mods_empty.setAlignment(Qt.AlignCenter)
        self.mods_empty.setWordWrap(True); self.mods_empty.hide()
        self._configure_profiles_page()

    def _configure_profiles_page(self) -> None:
        view = self.ui.profilesList
        view.setItemDelegate(ProfileDelegate(view)); view.setMouseTracking(True); view.viewport().setAttribute(Qt.WA_Hover, True)
        view.setUniformItemSizes(True); view.setVerticalScrollMode(QListView.ScrollPerPixel); view.setHorizontalScrollBarPolicy(Qt.ScrollBarAlwaysOff)
        view.currentItemChanged.connect(self._update_profile_buttons)
        for button, name in ((self.ui.createProfileButton, "plus"), (self.ui.importProfileButton, "import"), (self.ui.renameProfileButton, "builder"),
                             (self.ui.duplicateProfileButton, "copy"), (self.ui.exportProfileButton, "export"), (self.ui.deleteProfileButton, "trash")):
            button.setIcon(icon(name, INK if name == "plus" else "#f8837d" if name == "trash" else "#f4f5f6", size=16)); button.setIconSize(QSize(16, 16))
        self._update_profile_buttons()

    def _update_profile_buttons(self, *_: object) -> None:
        chosen = self._selected_profile()
        for button in (self.ui.renameProfileButton, self.ui.duplicateProfileButton, self.ui.exportProfileButton): button.setEnabled(chosen is not None)
        self.ui.deleteProfileButton.setEnabled(chosen not in (None, "default"))
        self.ui.deleteProfileButton.setToolTip("The default profile cannot be deleted." if chosen == "default" else "")

    def eventFilter(self, obj: QObject, event: QEvent) -> bool:  # noqa: N802 (Qt)
        if obj is self.ui.modList and event.type() == QEvent.Resize:
            self._layout_mod_cards()
        elif obj is self.ui.modList and event.type() == QEvent.FocusIn and event.reason() != Qt.TabFocusReason and self.ui.modList.currentItem() is None:
            return True  # (the window is back in front: Qt would make the first card the current one, which opens it)
        elif obj is self.ui.exePathLabel and event.type() == QEvent.Resize:
            self._show_exe_path()
        elif obj in getattr(self, "_drag_widgets", ()) and self._sidebar_drag(event):
            return True
        return super().eventFilter(obj, event)

    def _layout_mod_cards(self) -> None:
        """Cards as wide as the row shares out (at least CARD_MIN_WIDTH), or list rows as wide as the list."""
        view = self.ui.modList  # the width QListView lays out in: it keeps the style's scroll bar width free (prepareItemsLayout)
        width = view.maximumViewportSize().width() - view.style().pixelMetric(QStyle.PM_ScrollBarExtent, None, view.verticalScrollBar()) - 2
        self.mods_empty.setGeometry(0, 0, view.width() - 14, view.height()); self._size_detail_picture()
        if width <= 0: return
        if self._mod_view == "grid":
            columns = max(1, width // CARD_MIN_WIDTH); cell_width = width // columns
            cell = QSize(cell_width, round((cell_width - 12) * 9 / 16) + TEXT_HEIGHT + 12)
        else:
            cell = QSize(width, LIST_HEIGHT)
        if self.mod_delegate.set_layout(self._mod_view, cell): view.setGridSize(cell)

    def set_mod_filter(self, key: str) -> None:
        self._mod_filter = key if key in MOD_FILTERS else "all"; self.refresh_mods()

    def _mod_picture(self, name: str, thumbnail: Path | None, builtin: bool, key_name: str = "") -> QPixmap:
        """The mod's thumb.png, or its tile: a built-in mod's icon (`key_name`, its [mods] key) or initials (cached: refresh runs often)."""
        stamp = None
        if thumbnail is not None:
            try: stamp = thumbnail.stat().st_mtime_ns
            except OSError: thumbnail = None
        key = (str(thumbnail) if thumbnail else "", name, stamp, builtin)
        picture = self._pictures.get(key)
        if picture is None:
            picture = tile(name, BUILTIN_GLYPHS.get(key_name, "")) if builtin else picture_for(str(thumbnail) if thumbnail else "", name)
            self._pictures[key] = picture
        return picture

    def _mod_entries(self) -> list[dict]:
        """Every mod the page can show: the game's own ([mods] in config.ini) first, then the installed ones."""
        enabled = set(self.services.profiles.get(self.services.settings.get("active_profile")).enabled_mods)
        entries = []
        builtin = self._builtin_mods()
        grouped = [m for m in builtin if m.key in HUD_OPTIONS_MODS]
        for mod in builtin:  # the Community Edition's mods: part of the game, switched in its config.ini [mods]
            if mod.key in HUD_OPTIONS_MODS:  # HUD Options: one card where the first of its mods is
                if mod is grouped[0]:
                    on = sum(1 for m in grouped if m.value.lower() == "on")
                    entries.append(dict(id=HUD_OPTIONS_ID, name="HUD Options", subtitle=f"Part of the game  ·  {on} of {len(grouped)} on",
                                        badge="BUILT IN", summary=HUD_OPTIONS_SUMMARY, picture=self._mod_picture("HUD Options", None, True, "hud_options"),
                                        on=on > 0, builtin=True, group=True,
                                        search="HUD Options built in " + " ".join(f"{self._builtin_name(m)} {m.key} {m.description}" for m in grouped)))
                continue
            name = self._builtin_name(mod)
            blocked = self._builtin_blocked(mod)
            entries.append(dict(id="builtin:" + mod.key, name=name, subtitle=blocked or "Part of the game", badge="BUILT IN", summary=self._builtin_summary(mod),
                                picture=self._mod_picture(name, None, True, mod.key), on=mod.value.lower() == "on", builtin=True, blocked=bool(blocked),
                                search=f"{name} {mod.key} built in {mod.description}"))
        for mod in self.services.mods.list().values():
            author = mod.author if mod.author and mod.author != "Unknown" else ""
            thumbnail = self.services.paths.mods / mod.id / "thumb.png"
            entries.append(dict(id=mod.id, name=mod.name, subtitle="  ·  ".join(x for x in (f"v{mod.version}" if mod.version else "", author) if x),
                                badge=badge_for(mod.type), summary=((mod.description or "").strip().splitlines() or [""])[0],
                                picture=self._mod_picture(mod.name, thumbnail if thumbnail.is_file() else None, False), on=mod.id in enabled,
                                builtin=False, search=" ".join([mod.name, mod.author, mod.type, *mod.tags])))
        return entries

    def refresh_mods(self) -> None:
        query = self.ui.modSearch.text().casefold(); entries = self._mod_entries()
        on = sum(1 for e in entries if e["on"])
        count = f"{on} of {len(entries)} enabled"; self.ui.modsPageCount.setText(count if entries else ""); self.ui.modsCountLabel.setText(count)  # (Home's card)
        wanted = {"all": lambda e: True, "enabled": lambda e: e["on"], "builtin": lambda e: e["builtin"], "installed": lambda e: not e["builtin"]}[self._mod_filter]
        selected_item = None
        self.ui.modList.blockSignals(True)
        try:
            self.ui.modList.clear()
            for entry in entries:
                if not wanted(entry) or (query and query not in entry["search"].casefold()): continue
                item = QListWidgetItem(entry["name"])
                if entry.get("group"):  # no switch of its own: its mods' switches are in its details
                    item.setData(ROLE_GROUP, True); item.setFlags(item.flags() & ~Qt.ItemIsUserCheckable)
                else: item.setFlags(item.flags() | Qt.ItemIsUserCheckable)
                item.setCheckState(Qt.Checked if entry["on"] else Qt.Unchecked)
                item.setData(Qt.UserRole, entry["id"]); item.setData(ROLE_SUBTITLE, entry["subtitle"]); item.setData(ROLE_BADGE, entry["badge"])
                item.setData(ROLE_SUMMARY, entry["summary"]); item.setData(ROLE_PICTURE, entry["picture"]); item.setData(ROLE_BLOCKED, entry.get("blocked", False))
                item.setToolTip("<p>" + "<br>".join(html.escape(entry[k]) for k in ("name", "summary") if entry[k]) + "</p>")  # (rich text: it wraps)
                self.ui.modList.addItem(item)
                if entry["id"] == self.selected_mod: selected_item = item
            if selected_item is not None:
                self.ui.modList.setCurrentItem(selected_item)
        finally:
            self.ui.modList.blockSignals(False)
        self.mods_empty.setText("No mods match your search." if query else
                                {"enabled": "No mods are enabled. Turn one on with its switch under All.",
                                 "builtin": "Choose skate 3.exe in Settings > Launch first."}.get(
                                    self._mod_filter, "No mods installed yet. Import an .sce or .zip package, or drop it on the window."))
        self.mods_empty.setVisible(not self.ui.modList.count())
        if selected_item is not None:
            self.show_mod(selected_item)
        elif self.selected_mod:
            self.clear_mod_details()

    def set_mod_view(self, mode: str, save: bool = True) -> None:
        grid = mode == "grid"; self._mod_view = "grid" if grid else "list"; view = self.ui.modList
        view.setViewMode(QListView.IconMode if grid else QListView.ListMode)  # (IconMode also makes the cards draggable: not here)
        view.setFlow(QListView.LeftToRight if grid else QListView.TopToBottom); view.setWrapping(grid)
        view.setMovement(QListView.Static); view.setDragEnabled(False); view.setResizeMode(QListView.Adjust)
        self.ui.gridButton.setChecked(grid); self.ui.listButton.setChecked(not grid)
        self._layout_mod_cards()
        if save:
            settings = self.services.settings.load(); settings["ui"]["mod_view"] = self._mod_view; self.services.settings.save(settings)

    def _pad_detail_text(self, _low: int, most: int) -> None:
        """The details' 10px gutter: the scroll bar's when there is one, else padding, so text, picture and buttons end on one edge."""
        self.ui.detailInnerLayout.setContentsMargins(0, 0, 0 if most else 10, 0)

    def _show_opened_card(self) -> None:
        item = self.ui.modList.currentItem()
        if item is not None: self.ui.modList.scrollToItem(item)

    def _size_detail_picture(self) -> None:
        """The details' picture: a third of the panel; smaller above a box of switches, and gone there in a short window."""
        switches, tall = not self.hud_options_box.isHidden(), self.ui.modList.height()
        self.ui.detailThumb.setFixedHeight(120 if switches else max(120, min(196, tall // 3)))
        self.ui.detailThumb.setVisible(not switches or tall >= 480)

    def _place_details(self, shown: bool) -> None:
        self.ui.modDetails.setMaximumWidth(380 if shown else 0); self.ui.modDetails.setVisible(shown)
        self.ui.modContentLayout.setContentsMargins(0, 0, 22 if shown else 0, 0)

    def _open_mod_details(self) -> None:
        if self.ui.modDetails.isHidden(): self._glide(True)
        self._size_detail_picture()

    def _glide(self, opening: bool) -> None:
        """The details slide in or out beside the cards, which glide to their new places. The page is laid out once, at the start; only
        what is drawn moves (laying it out at every step scaled every picture again: it stuttered)."""
        view, panel = self.ui.modList, self.ui.modDetails
        self._end_glide()
        alive = view.isVisible()
        seen = view.viewport().rect().adjusted(0, -400, 0, 400)
        spots = lambda: {item.data(Qt.UserRole): self.mod_delegate.card(rect) for item, rect in ((i, view.visualItemRect(i)) for i in map(view.item, range(view.count()))) if rect.intersects(seen)}
        before = spots() if alive else {}
        ghost = QLabel(panel.parentWidget()) if alive and not opening else None
        if ghost is not None:
            ghost.setAttribute(Qt.WA_TransparentForMouseEvents); ghost.setPixmap(panel.grab()); ghost.setGeometry(panel.geometry())
        self._place_details(opening); self._size_detail_picture()
        if not alive: return
        self.ui.modContentLayout.activate(); view.doItemsLayout()
        if opening: self._show_opened_card()
        moving = panel if opening else ghost
        moving.raise_(); moving.show()
        self.mod_delegate.before = before
        self._gliding = (moving, moving.pos(), ghost)
        animation = self.details_animation = QVariantAnimation(self); animation.setDuration(220); animation.setEasingCurve(QEasingCurve.OutCubic)
        # (methods, not closures: Qt drops them with the window)
        animation.setStartValue(0.0); animation.setEndValue(1.0); animation.valueChanged.connect(self._glide_step); animation.finished.connect(self._end_glide)
        self._glide_step(0.0); animation.start()

    def _glide_step(self, way: float) -> None:
        moving, home, ghost = self._gliding; away = moving.parentWidget().width() + 30 - home.x()
        self.mod_delegate.way = way; self.ui.modList.viewport().update()
        moving.move(home + QPoint(round(away * (way if ghost else 1 - way)), 0))

    def _end_glide(self) -> None:
        """The glide is over, or something else begins: everything in its place."""
        if self.details_animation is None: return
        animation, self.details_animation = self.details_animation, None; animation.stop(); animation.deleteLater()
        moving, home, ghost = self._gliding
        if ghost is not None: ghost.hide(); ghost.deleteLater()
        else: moving.move(home)
        self.mod_delegate.way = 1.0; self.mod_delegate.before = {}; self.ui.modList.viewport().update()

    @staticmethod
    def _info_table(rows: list[tuple[str, str]]) -> str:
        """Rows of (name, html) as a small two-column table (the details panel)."""
        if not rows: return ""
        cells = "".join(f'<tr><td style="color:#a6b0b6; padding:3px 14px 3px 0; white-space:nowrap">{html.escape(name)}</td>'
                        f'<td style="padding:3px 0">{value}</td></tr>' for name, value in rows)
        return f'<table cellspacing="0" cellpadding="0">{cells}</table>'

    def show_mod(self, current: QListWidgetItem | None, _: object = None) -> None:
        if not current:
            self.clear_mod_details(); return
        if current.data(Qt.UserRole) != self.selected_mod: self.ui.detailScroll.verticalScrollBar().setValue(0)
        self.selected_mod = current.data(Qt.UserRole)
        self.ui.detailThumb.set_picture(current.data(ROLE_PICTURE) or QPixmap())
        self.hud_options_box.setVisible(False); self.ui.toggleModButton.setVisible(True)
        if self.selected_mod == HUD_OPTIONS_ID:
            grouped = sorted((m for m in self._builtin_mods() if m.key in HUD_OPTIONS_MODS), key=lambda m: HUD_OPTIONS_MODS.index(m.key))
            if not grouped:
                self.clear_mod_details(); return
            self.ui.detailTitle.setText("HUD Options")
            self._set_meta(f"Part of the game  ·  {len(grouped)} mods")
            self.ui.detailBody.setText(HUD_OPTIONS_SUMMARY)
            keys = ", ".join(f"<span style='color:#ff8f33'>{html.escape(m.key)}</span>" for m in grouped)
            self.ui.detailInfo.setText(self._info_table([("Saved in", f"config.ini [mods] {keys}"),
                                                         ("In game", "Pause > Game Settings > Mods > HUD Options switches them too")]))
            self._show_hud_options(grouped)
            self.ui.toggleModButton.setVisible(False); self.ui.removeModButton.setVisible(False)
            self._open_mod_details(); return
        if self.selected_mod.startswith("builtin:"):
            mod = self._builtin_mod(self.selected_mod)
            if mod is None:
                self.clear_mod_details(); return
            on = mod.value.lower() == "on"; blocked = self._builtin_blocked(mod)
            self.ui.detailTitle.setText(self._builtin_name(mod))
            self._set_meta(f"{blocked} (greyed out in the game too)" if blocked else "Part of the game", warn=bool(blocked))
            self.ui.detailBody.setText(self._builtin_summary(mod))
            self.ui.detailInfo.setText(self._info_table([("Saved in", f"config.ini [mods] <span style='color:#ff8f33'>{html.escape(mod.key)}</span>"),
                                                         ("In game", "Pause > Game Settings > Mods switches it too")]))
            self.ui.toggleModButton.setText("Disable" if on else "Enable"); self._mark(self.ui.toggleModButton, "primary", not on)
            self.ui.toggleModButton.setEnabled(not blocked); self.ui.removeModButton.setEnabled(False); self.ui.removeModButton.setVisible(False)
            if mod.key in MOD_PAGE_SWITCHES: self._show_mod_page_switches(mod.key, *MOD_PAGE_SWITCHES[mod.key])
            self._open_mod_details(); return
        mod = self.services.mods.get(self.selected_mod)
        author = mod.author if mod.author and mod.author != "Unknown" else ""
        self.ui.detailTitle.setText(mod.name)
        self._set_meta("  ·  ".join(x for x in (f"v{mod.version}" if mod.version else "", f"by {author}" if author else "", badge_label(badge_for(mod.type))) if x))
        self.ui.detailBody.setText(mod.description or "No description.")
        runtime = ("Edit Skater items in the Community Edition game" if mod.type == COSMETICS_TYPE else
                   "Presets and cameras in the Community Edition Replay Editor" if mod.type == REPLAY_FX_TYPE else
                   "The TAS tools in the Community Edition game (F7 in Free Skate or Party Play)" if mod.type == TAS_TYPE else
                   "Rain, snow, lightning and thunder in the Community Edition game (its Weather mod: Game Settings > Mods > Weather)"
                   if mod.type == WEATHER_TYPE else
                   "Christmas trees and hanging lights in the Community Edition game (its Christmas mod: Game Settings > Mods > Christmas)"
                   if mod.type == CHRISTMAS_TYPE else
                   "Challenges in the Community Edition game's Party Play (its Custom Challenges mod: Game Settings > Mods > Custom Challenges)"
                   if mod.type == CHALLENGES_TYPE else
                   "New flick tricks in the Community Edition game (its Trick Packs mod: Game Settings > Mods > Trick Packs)"
                   if mod.type == TRICKS_TYPE else
                   "Code in the Community Edition game: its own entry on Game Settings > Mods (signed by the Community Edition)"
                   if mod.type == PLUGIN_TYPE else
                   "Sharper textures in the Community Edition game (opened by your own game files; from the next launch)"
                   if mod.type == HD_TEXTURES_TYPE else "Not supported by this launcher yet")
        rows = [("Runs as", html.escape(runtime))]
        if mod.tags: rows.append(("Tags", html.escape(", ".join(mod.tags))))
        if mod.dependencies: rows.append(("Needs", html.escape(", ".join(mod.dependencies))))
        if mod.conflicts: rows.append(("Conflicts with", html.escape(", ".join(mod.conflicts))))
        if mod.website:
            shown = mod.website if len(mod.website) <= 34 else mod.website[:33] + "…"  # (a URL has no place to wrap)
            rows.append(("Website", f'<a href="{html.escape(mod.website, quote=True)}" style="color:#ff8f33">{html.escape(shown)}</a>'))
        info = self._info_table(rows)
        if mod.type == COSMETICS_TYPE:  # each item: its name and the model it goes on (backend/cosmetics.py)
            listed = cosmetics.items_of(mod.extra, self.services.paths.mods / mod.id)
            lines = "<br>".join(f"{html.escape(i.name)} <span style='color:#a6b0b6'>· {html.escape(i.model_label)}, {html.escape(i.shading_label)}</span>" for i in listed[:12])
            more = f"<br><span style='color:#a6b0b6'>… and {len(listed) - 12} more</span>" if len(listed) > 12 else ""
            info += (f"<p style='margin-top:12px; margin-bottom:4px; color:#a6b0b6'>{len(listed)} item{'s' if len(listed) != 1 else ''}: in Edit Skater "
                     f"(Merchandise) from the next launch</p><p style='margin-top:0'>{lines}{more}</p>")
        if mod.type == REPLAY_FX_TYPE:  # its presets and cameras (backend/replay_fx.py)
            presets, cameras = replay_fx_summary(mod.extra)
            for title, names in (("preset", presets), ("camera", cameras)):
                if not names: continue
                shown = "<br>".join(html.escape(n) for n in names[:12])
                more = f"<br><span style='color:#a6b0b6'>… and {len(names) - 12} more</span>" if len(names) > 12 else ""
                info += (f"<p style='margin-top:12px; margin-bottom:4px; color:#a6b0b6'>{len(names)} {title}{'s' if len(names) != 1 else ''}: in the "
                         f"Replay Editor's {'FX' if title == 'preset' else 'Cameras'} tab from the next launch</p><p style='margin-top:0'>{shown}{more}</p>")
        self.ui.detailInfo.setText(info)
        enabled = self.selected_mod in self.services.profiles.get(self.services.settings.get("active_profile")).enabled_mods
        self.ui.toggleModButton.setText("Disable" if enabled else "Enable"); self._mark(self.ui.toggleModButton, "primary", not enabled)
        self.ui.toggleModButton.setEnabled(True); self.ui.removeModButton.setVisible(True); self.ui.removeModButton.setEnabled(True)
        self._open_mod_details()

    def _clear_detail_switches(self) -> SettingsCard:
        """The details' box of switches (HUD Options', a built-in mod's own), emptied."""
        box = self.hud_options_box
        while box.rows.count():
            widget = box.rows.takeAt(0).widget()
            if widget is not None: widget.deleteLater()
        return box

    def _show_mod_page_switches(self, key: str, mod_id: str, switches: tuple) -> None:
        """A built-in mod's own switches (MOD_PAGE_SWITCHES) under its details, read from the game's storage of them."""
        config = config_for(self.services.settings.get("game.executable"))
        if config is None: return
        box = self._clear_detail_switches()
        for flag, title, text in switches:
            switch = ToggleSwitch(mod_flag(config, mod_id, flag, True))
            switch.setObjectName(f"modPageSwitch_{key}_{flag}")
            switch.toggled.connect(lambda on, flag=flag: self._set_mod_page_flag(config, mod_id, flag, on))
            box.add_row(setting_row(title, text, switch)).layout().setContentsMargins(12, 6, 12, 7)
        box.setVisible(True)

    def _set_mod_page_flag(self, config, mod_id: str, flag: str, on: bool) -> None:
        try:
            set_mod_flag(config, mod_id, flag, on)
            self.services.activity.add("mod_setting", f"{mod_id} {flag} {'on' if on else 'off'}")
        except OSError as exc:
            QMessageBox.warning(self, "Cannot change the setting", f"The game's mod settings could not be written: {exc}")

    def _show_hud_options(self, grouped: list) -> None:
        """HUD Options' details: a row with a switch for each of its mods (built again on every refresh)."""
        box = self._clear_detail_switches()
        for mod in grouped:
            switch = ToggleSwitch(mod.value.lower() == "on")
            switch.setObjectName(f"hudOptionsSwitch_{mod.key}")
            # after the click (the refresh it makes builds these rows again, the clicked switch with them)
            switch.toggled.connect(lambda on, key=mod.key: QTimer.singleShot(0, lambda: self._set_mod_enabled("builtin:" + key, on)))
            box.add_row(setting_row(self._builtin_name(mod), self._builtin_summary(mod), switch)).layout().setContentsMargins(12, 6, 12, 7)
        box.setVisible(True)

    def clear_mod_details(self) -> None:
        self.selected_mod = ""
        if not self.ui.modDetails.isHidden(): self._glide(False)
        self.hud_options_box.setVisible(False); self.ui.toggleModButton.setVisible(True)
        self.ui.detailTitle.setText("Select a mod to inspect it")
        self._set_meta(""); self.ui.detailInfo.setText(""); self.ui.detailThumb.set_picture(QPixmap())
        self.ui.detailBody.setText("SCE package details, dependencies and runtime capability appear here.")
        self.ui.toggleModButton.setText("Enable / Disable"); self._mark(self.ui.toggleModButton, "primary", False)
        self.ui.toggleModButton.setEnabled(False); self.ui.removeModButton.setEnabled(False)
        self._place_details(False)

    @staticmethod
    def _mark(widget: QWidget, name: str, on: bool) -> None:
        """A look of its own from the stylesheet: [primary="true"] is the orange button, [bad="true"] and [warn="true"] a line's color."""
        if bool(widget.property(name)) != on:
            widget.setProperty(name, on); widget.style().unpolish(widget); widget.style().polish(widget)

    def _set_meta(self, text: str, warn: bool = False) -> None:
        self._mark(self.ui.detailMeta, "warn", warn); self.ui.detailMeta.setText(text)

    def _sure(self, title: str, text: str) -> bool:
        """Yes or No, for what cannot be undone with a click: Enter alone says No."""
        return QMessageBox.question(self, title, text, QMessageBox.Yes | QMessageBox.No, QMessageBox.No) == QMessageBox.Yes

    def close_mod_details(self) -> None:
        self.ui.modList.blockSignals(True)
        try: self.ui.modList.setCurrentRow(-1); self.ui.modList.clearSelection()
        finally: self.ui.modList.blockSignals(False)
        self.clear_mod_details()

    def mod_checkbox_changed(self, item: QListWidgetItem) -> None:
        mod_id = item.data(Qt.UserRole)
        if mod_id and mod_id != HUD_OPTIONS_ID:
            self._set_mod_enabled(mod_id, item.checkState() == Qt.Checked)

    def choose_executable(self) -> None:
        path, _ = QFileDialog.getOpenFileName(self, "Select supported Skate 3 executable", "", "Executables (*.exe)")
        if path: self.exe_edit.setText(path); self.save_launch_settings(); self.verify_async()

    def save_launch_settings(self) -> None:
        settings = self.services.settings.load(); settings["game"].update(executable=self.exe_edit.text().strip(), launch_arguments=self.args_edit.text().strip()); self.services.settings.save(settings); self.refresh()

    def _work(self, function: object, success: object, failure: object | None = None) -> None:
        worker = Worker(function); worker.signals.result.connect(success); worker.signals.error.connect(failure or (lambda exc: QMessageBox.critical(self, "Operation failed", str(exc)))); self.pool.start(worker)

    def verify(self) -> None:
        self.save_launch_settings(); self.verify_async(show_dialog=True)

    def verify_async(self, show_dialog: bool = False) -> None:
        if not self.services.settings.get("game.executable"):
            self.last_verification = None; return
        self._say_game("Verifying executable…")
        def done(result: object) -> None:
            build = {"community": f"Community Edition build {result.build_id}".rstrip() + "\n", "recomp": "Recomp build\n"}.get(getattr(result, "kind", ""), "")
            self.last_verification = result; digest = result.actual_hash
            self._say_game(f"{build}Verified SHA-256: {digest[:8]}…{digest[-8:]}" if result.valid else result.error, digest if result.valid else ""); self.refresh()
            if show_dialog: (QMessageBox.information if result.valid else QMessageBox.warning)(self, "Executable verification", "Supported build verified." if result.valid else result.error)
        self._work(self.services.launcher.verify, done)

    def _say_game(self, text: str, whole: str = "") -> None:
        self.ui.verificationLabel.setText(text); self.ui.verificationLabel.setToolTip(whole)

    def start_skater(self) -> None:
        """main.py (never the tests: it starts the game out of sight): the start page's skater, filmed again when his look changed."""
        self.stage.set_reel(kept(self.film.folder)); self.film.check()

    def launch_game(self) -> None:
        self.film.stop()  # one game at a time
        self.ui.playButton.setEnabled(False); self._say_game("Verifying and launching…")
        def done(process: object) -> None:
            self.ui.playButton.setEnabled(True); self._say_game(f"Running (PID {process.pid})"); self.tray.hide_for_game(self)
            if self.discord: self.discord.set_game_running(True)  # the game's own status takes over
        def failed(exc: Exception) -> None:
            self.ui.playButton.setEnabled(True); QMessageBox.critical(self, "Cannot launch", str(exc))
        self._work(lambda: self.services.launcher.launch(on_exit=lambda code: self.game_exited.emit(code)), done, failed)

    def _on_game_exit(self, code: int) -> None:
        self.show_and_raise(); self._say_game(f"Game exited with code {code}"); self.refresh()
        if self.discord: self.discord.set_game_running(False)  # "In the launcher" again
        self.start_skater()  # (he may wear something else now)
        QTimer.singleShot(500, self._offer_pending_update)

    def _offer_pending_update(self) -> None:
        result, self._pending_update = self._pending_update, None
        if result is not None: self.offer_update(result)  # the check found an update while the game ran

    # ---- ==== discord ==== "In the launcher" on the player's Discord while the game is closed (backend/discord_presence.py; user,
    # 2026-12-06: "have a thing that says in launcher when the game is not open"), as the game's discord_status allows
    def start_discord_status(self) -> None:
        from backend.discord_presence import DiscordPresence
        self.discord = DiscordPresence(self._discord_enabled, self._discord_build)
        self.discord.set_game_running(self.services.launcher.running)
        self.discord.start()

    def stop_discord_status(self) -> None:
        if self.discord: self.discord.stop()

    def _discord_enabled(self) -> bool:
        """The game's config.ini discord_status (on unless it says off); no game folder: no status."""
        path = config_for(self.services.settings.get("game.executable"))
        if path is None or not path.is_file(): return False
        setting = GameSettings(path).load().find("", "discord_status")
        return setting is None or setting.value.strip().lower() != "off"

    def _discord_build(self) -> str:
        """The game folder's build number (its build stamp), as the game shows "Playtest build N"; empty for a dev build."""
        from backend.verification import read_build_stamp
        executable = self.services.settings.get("game.executable")
        stamp = read_build_stamp(Path(executable)) if executable else None
        return stamp["build_id"] if stamp and stamp["build_id"].isdigit() else ""

    def show_and_raise(self) -> None:
        self.show(); self.showNormal() if self.isMinimized() else None; self.raise_(); self.activateWindow()

    def select_profile(self, index: int) -> None:
        profile_id = self.ui.profileCombo.itemData(index)
        if profile_id: self.services.profiles.select(profile_id); self.services.activity.add("profile_selected", f"Selected profile {self.services.profiles.get(profile_id).name}"); self.refresh()

    def import_mod(self) -> None:
        paths, _ = QFileDialog.getOpenFileNames(self, "Import SCE packages", "", "Skate 3 mod (*.sce *.zip)")
        self._install_mods([Path(p) for p in paths])

    def _install_mods(self, paths: list[Path]) -> None:
        # one at a time: installs share the mods folder and the profile; files dropped while busy join the queue
        idle = not self._install_queue; self._install_queue += paths
        if idle and self._install_queue: self._install_next()

    def _show_install_progress(self, text: str, percent: int) -> None:
        self.install_bar.setLabelText(text); self.install_bar.setValue(percent)

    def _install_next(self) -> None:
        path, left = self._install_queue[0], len(self._install_queue)
        self.ui.importModButton.setEnabled(False); self.ui.importModButton.setText(f"Importing… ({left} left)" if left > 1 else "Importing…")
        def install(replace: bool, failure: object) -> None:
            self._show_install_progress(f"Importing {path.name}…", 0)
            def progress(step: str, done: int, total: int) -> None:
                self.install_progress.emit(f"{step} {path.name}: {done / 1e6:.0f} / {total / 1e6:.0f} MB", done * 100 // total)
            self._work(lambda: self.services.mods.install_path(path, replace=replace, progress=progress), finished, failure)
        def finished(_: object = None) -> None:
            self.install_bar.reset(); self._install_queue.pop(0)
            if self._install_queue: self._install_next(); return
            self.ui.importModButton.setEnabled(True); self.ui.importModButton.setText("Import mod…"); self.refresh()
        def report(exc: Exception) -> None:
            self.install_bar.reset(); QMessageBox.critical(self, "Import failed", f"{path.name}: {exc}"); finished()
        def failed(exc: Exception) -> None:
            self.install_bar.reset()
            if not isinstance(exc, ConfirmationRequired): report(exc)
            elif self._sure("Replace installed mod", self._replace_question(str(exc))): install(True, report)
            else: finished()
        install(False, failed)

    @staticmethod
    def _replace_question(reason: str) -> str:
        """The backend's words are the command line's: "x is already installed; downgrade requires --yes."."""
        installed, _, how = reason.partition(";")
        return f"{installed}. Replace it with this {'older ' if 'downgrade' in how else 'newer ' if 'upgrade' in how else ''}version?"

    def toggle_mod(self) -> None:
        if not self.selected_mod or self.selected_mod == HUD_OPTIONS_ID: return
        if self.selected_mod.startswith("builtin:"):
            mod = self._builtin_mod(self.selected_mod)
            if mod is not None: self._set_mod_enabled(self.selected_mod, mod.value.lower() != "on")
            return
        profile = self.services.profiles.get(self.services.settings.get("active_profile")); enable = self.selected_mod not in profile.enabled_mods
        self._set_mod_enabled(self.selected_mod, enable)

    def _set_mod_enabled(self, mod_id: str, enable: bool) -> None:
        if mod_id.startswith("builtin:"):
            mod = self._builtin_mod(mod_id)
            if mod is not None and self._builtin_blocked(mod): return  # greyed out: no pack, or the Graphics Overhaul is off
            path = config_for(self.services.settings.get("game.executable"))
            try:
                settings = GameSettings(path).load()
                if settings.set("mods", mod_id.partition(":")[2], "on" if enable else "off"): settings.save()
                self.services.activity.add("mod_toggled", f"{'Enabled' if enable else 'Disabled'} {mod_id.partition(':')[2]} (config.ini)")
            except OSError as exc:
                QMessageBox.warning(self, "Cannot change mod", f"config.ini could not be written: {exc}")
            self.refresh(); return
        profile = self.services.profiles.get(self.services.settings.get("active_profile"))
        if (mod_id in profile.enabled_mods) == enable: return
        try: self.services.mods.set_enabled(mod_id, profile.id, enable); self.refresh()
        except ConfirmationRequired as exc:
            others = str(exc).partition(": ")[2].partition(". Use --yes")[0].split(", "); installed = self.services.mods.list()
            named = ", ".join(installed[other].name if other in installed else other for other in others)
            if QMessageBox.question(self, "Resolve dependencies", f"This also changes {named}. Go on?") == QMessageBox.Yes:
                self.services.mods.set_enabled(mod_id, profile.id, enable, confirmed=True)
            self.refresh()
        except ValidationError as exc:
            QMessageBox.warning(self, "Cannot change mod", str(exc)); self.refresh()

    def remove_mod(self) -> None:
        if not self.selected_mod or self.selected_mod.startswith("builtin"): return  # builtin: / builtin-group: (the game's own)
        used = [self.services.profiles.get(profile).name for profile in self.services.mods.removal_impact(self.selected_mod)]
        where = f" It is enabled in {', '.join(used)}." if used else ""
        if not self._sure("Uninstall mod", f"Uninstall {self.services.mods.get(self.selected_mod).name}? Its files are deleted.{where}"): return
        self.services.mods.remove(self.selected_mod, confirmed=True)
        self.clear_mod_details(); self.refresh()

    def _builtin_mods(self) -> list:
        """The game's own mods: the [mods] switches of the config.ini beside the selected skate 3.exe (empty without one), less the
        ones the game does not list (UNLISTED_BUILTIN_MODS)."""
        path = config_for(self.services.settings.get("game.executable"))
        if path is None or not path.is_file(): return []
        try:
            settings = GameSettings(path).load()
        except OSError:
            return []
        return [m for section in settings.sections if section.name.lower() == "mods" for m in section.settings
                if m.kind == "switch" and m.key not in UNLISTED_BUILTIN_MODS]

    def _builtin_blocked(self, mod) -> str:
        """Why a game mod is greyed out here as in the game (Game Settings > Mods: "Weather (Needs Weather Pack)"), its switch left
        alone; "" when it is not. Weather and Christmas need their pack (user 2026-12-18: "dont let you use them until youve downloaded
        the relevant packs"), Weather the Graphics Overhaul on too."""
        if mod.key in PACK_MODS:
            kind, folder_of, pack = PACK_MODS[mod.key]
            if not self._has_pack(kind, folder_of): return f"Needs {pack}"
        if mod.key != "weather": return ""
        overhaul = next((m for m in self._builtin_mods() if m.key == "graphics_overhaul"), None)
        return "Needs Graphics Overhaul" if overhaul is not None and overhaul.value.lower() != "on" else ""

    def _has_pack(self, kind: str, folder_of) -> bool:
        """An enabled pack of `kind` in the launcher (the launch copies it to the game), or one of the player's own in the game's folder
        for it (no launcher marker: the launch leaves it there)."""
        mods = self.services.mods.list()
        if any(m in mods and mods[m].type == kind for m in self.services.profiles.get(self.services.settings.get("active_profile")).enabled_mods):
            return True
        exe = self.services.settings.get("game.executable")
        folder = folder_of(Path(exe).parent) if exe else None
        return folder is not None and folder.is_dir() and any(p.is_dir() and not (p / cosmetics.MANAGED_MARKER).exists() for p in folder.iterdir())

    def _builtin_mod(self, mod_id: str):
        key = mod_id.partition(":")[2]
        return next((m for m in self._builtin_mods() if m.key == key), None)

    @staticmethod
    def _builtin_name(mod) -> str:
        """'Graphics Overhaul: dynamic lighting ...' -> 'Graphics Overhaul'; else the key as words."""
        head = mod.description.split(":", 1)[0].strip()
        return head if head and len(head) <= 40 and ":" in mod.description else mod.label

    @classmethod
    def _builtin_summary(cls, mod) -> str:
        """'Graphics Overhaul: dynamic lighting ...' -> 'Dynamic lighting ...' (what the card's name does not already say)."""
        text = mod.description.strip()
        if ":" in text and cls._builtin_name(mod) == text.split(":", 1)[0].strip():
            text = text.split(":", 1)[1].strip()
        return text[:1].upper() + text[1:]

    def _selected_profile(self) -> str | None:
        item = self.ui.profilesList.currentItem(); return item.data(Qt.UserRole) if item else None

    def create_profile(self) -> None:
        name, ok = QInputDialog.getText(self, "Create profile", "Name")
        if ok and name.strip(): self._name_profile(lambda: self.services.profiles.create(name))

    def rename_profile(self) -> None:
        pid = self._selected_profile()
        if pid:
            name, ok = QInputDialog.getText(self, "Rename profile", "Name", text=self.services.profiles.get(pid).name)
            if ok: self.services.profiles.rename(pid, name); self.refresh()

    def duplicate_profile(self) -> None:
        pid = self._selected_profile()
        if pid:
            name, ok = QInputDialog.getText(self, "Duplicate profile", "New name")
            if ok and name.strip(): self._name_profile(lambda: self.services.profiles.duplicate(pid, name))

    def _name_profile(self, make: object) -> None:
        try: make(); self.refresh()
        except ValidationError as exc: QMessageBox.warning(self, "Cannot use this name", str(exc))

    def delete_profile(self) -> None:
        pid = self._selected_profile()
        if pid and self._sure("Delete profile", f"Delete the profile {self.services.profiles.get(pid).name}?"):
            try: self.services.profiles.delete(pid); self.refresh()
            except ValidationError as exc: QMessageBox.warning(self, "Cannot delete", str(exc))

    def import_profile(self) -> None:
        path, _ = QFileDialog.getOpenFileName(self, "Import profile", "", "JSON (*.json)")
        if path:
            try: self.services.profiles.import_profile(Path(path)); self.refresh()
            except ValidationError as exc: QMessageBox.warning(self, "Import failed", str(exc))

    def export_profile(self) -> None:
        pid = self._selected_profile()
        if pid:
            path, _ = QFileDialog.getSaveFileName(self, "Export profile", f"{pid}.json", "JSON (*.json)")
            if path: self.services.profiles.export_profile(pid, Path(path))

    @staticmethod
    def _installable(local: str) -> bool:  # an .sce / .zip package, or a mod folder (info.json inside)
        return bool(local) and (local.lower().endswith((".sce", ".zip")) or (Path(local).is_dir() and (Path(local) / "info.json").is_file()))

    def dragEnterEvent(self, event: object) -> None:
        if any(self._installable(url.toLocalFile()) for url in event.mimeData().urls()):
            event.acceptProposedAction()
            self.drop_overlay.setGeometry(self.rect().adjusted(12, 12, -12, -12)); self.drop_overlay.raise_(); self.drop_overlay.show()

    def dragLeaveEvent(self, event: object) -> None:
        self.drop_overlay.hide()

    def dropEvent(self, event: object) -> None:
        self.drop_overlay.hide()
        self._install_mods([Path(url.toLocalFile()) for url in event.mimeData().urls() if self._installable(url.toLocalFile())])

    def _restore_geometry(self) -> None:
        settings = self.services.settings.load()["ui"]
        if settings.get("geometry"):
            try: self.restoreGeometry(QByteArray.fromBase64(settings["geometry"].encode("ascii")))
            except Exception: pass
        screen = self.screen().availableGeometry()
        if self.devicePixelRatioF() > 1:  # Windows' display scaling leaves a small screen less room than the window wants
            self.content.setMinimumSize(self.content.minimumSize().boundedTo(screen.size())); self.resize(self.size().boundedTo(screen.size()))
        if not screen.intersects(self.frameGeometry()): self.move(screen.center() - self.rect().center())
        if settings.get("maximized"): self.showMaximized()

    def closeEvent(self, event: QCloseEvent) -> None:
        settings = self.services.settings.load(); settings["ui"]["geometry"] = bytes(self.saveGeometry().toBase64()).decode("ascii"); settings["ui"]["maximized"] = self.isMaximized(); self.services.settings.save(settings)
        if self.services.launcher.running and self.tray.tray and not self.force_exit: event.ignore(); self.hide(); return
        if not self.controllers.ask_to_save(): event.ignore(); return
        self.film.stop(); self.controllers.shutdown(); event.accept()

    def resizeEvent(self, event: QResizeEvent) -> None:
        super().resizeEvent(event); self._update_window_shape()
        if hasattr(self, "_logo"): self._fit_logo()
        if hasattr(self, "_fit_timer"): self._fit_timer.start()
        if hasattr(self, "_ready_timer"): self._ready_timer.start()

    def showEvent(self, event: QEvent) -> None:
        super().showEvent(event)
        if hasattr(self, "_fit_timer"): self._fit_ui_scale()  # before the first frame: no full-size flash

    # ------------------------------------------------------------------------------------------------ the Controllers page's scale
    def _ready_controllers(self) -> None:
        """The window is up, or has a new size: its one page that measures itself does so now, not when its tab is clicked."""
        if self.ui.pages.currentIndex() != self.CONTROLLERS_PAGE:
            self.controllers.fill_status(); self._fit_ui_scale(hidden=True)
        if not self._drawn: self._draw_ahead()

    def _draw_ahead(self) -> None:
        """Every page once, out of sight and one at a time: styling and laying it out is what a first click would wait for."""
        page = self.ui.pages.widget(self._drawn); self._drawn += 1
        if page is None: return
        if page is not self.ui.pages.currentWidget(): page.resize(self.ui.pages.size()); page.grab()
        QTimer.singleShot(30, self._draw_ahead)

    def _fit_ui_scale(self, hidden: bool = False) -> None:
        """The largest scale (never above 1, gui/ui_scale.py) at which the Controllers page fits its area with every row of
        boxes on one line. Only that page scales (user, 2026-11-28: "remove the autoscale thing from every tab but the
        controller config"); it is worked out while the page is in front, and once ahead (_ready_controllers)."""
        if not self.isVisible() or (self.ui.pages.currentIndex() != self.CONTROLLERS_PAGE and not hidden) or self.ui.pages.width() <= 0 or self.ui.pages.height() <= 0:
            return
        # what the page needs at each scale does not depend on the window's size: kept until the page itself changes
        # (another handler's boxes, a longer device name), which a new look at the current scale shows
        now = self._ui_need()
        if self._ui_needs.get(self.ui_scale, now) != now:
            self._ui_needs.clear()
        self._ui_needs[self.ui_scale] = now

        def need_at(scale: float) -> QSize:
            if scale not in self._ui_needs:
                self._apply_ui_scale(scale)
                self._ui_needs[scale] = self._ui_need()
            return self._ui_needs[scale]
        best = ui_scale.fit_scale(self.ui.pages.width(), self.ui.pages.height(), need_at)
        if best != self.ui_scale:
            self._apply_ui_scale(best)

    def _apply_ui_scale(self, scale: float) -> None:
        self.ui_scale = scale
        self.scaler.apply(scale)
        self.ui.controllersPage.layout().activate()

    def _ui_need(self) -> QSize:
        """The page area's size for the Controllers page unwrapped and unscrolled, at the current scale."""
        page = self.controllers.natural_size()
        m = self.ui.controllersHostLayout.contentsMargins()
        return QSize(page.width() + m.left() + m.right(), page.height() + m.top() + m.bottom())

    def changeEvent(self, event: QEvent) -> None:
        super().changeEvent(event)
        if event.type() == QEvent.WindowStateChange: QTimer.singleShot(0, self._update_window_shape)

    def mousePressEvent(self, event: QMouseEvent) -> None:
        if event.button() == Qt.LeftButton and self.begin_edge_resize(event.globalPos()):
            return
        super().mousePressEvent(event)

