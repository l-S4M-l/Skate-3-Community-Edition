"""The launcher window scales itself to fit (gui/ui_scale.py; user, 2026-11-24: "make it properly scale itself to fit in
smaller and smaller windows")."""
from __future__ import annotations

import shutil
from pathlib import Path

import pytest
from PyQt5.QtCore import QPoint, QSize, Qt
from PyQt5.QtWidgets import QApplication, QStyledItemDelegate

from backend.controllers.pad_config import Handler
from backend.services import Services
from gui import controllers_page, ui_scale

LAUNCHER = Path(__file__).resolve().parents[1]


def test_stylesheet_lengths_scale_but_lines_and_colours_stay() -> None:
    qss = "* { font-size: 10pt; } QPushButton { padding: 10px 14px; border: 1px solid #343e43; letter-spacing: 2px; color: #ff7400; }"
    half = ui_scale.scale_stylesheet(qss, 0.5)
    assert "font-size: 5pt" in half
    assert "padding: 5px 7px" in half
    assert "border: 1px solid #343e43" in half and "letter-spacing: 2px" in half and "#ff7400" in half
    assert ui_scale.scale_stylesheet(qss, 1.0) == qss
    assert "font-size: 7.25pt" in ui_scale.scale_stylesheet("* { font-size: 10pt; }", 0.725)


def test_steps_and_quantize() -> None:
    grid = ui_scale.steps()
    assert grid[0] == ui_scale.MIN_SCALE and grid[-1] == 1.0
    assert all(ui_scale.quantize(s) == s for s in grid)
    assert ui_scale.quantize(0.937) == 0.925
    assert ui_scale.quantize(3.0) == 1.0 and ui_scale.quantize(0.1) == ui_scale.MIN_SCALE


def test_fit_scale_finds_the_largest_step_that_fits() -> None:
    calls = []

    def need(scale: float) -> QSize:  # not in proportion: a fixed part plus a scaled one, like the real window
        calls.append(scale)
        return QSize(round(100 + 900 * scale), round(200 + 1100 * scale))
    assert ui_scale.fit_scale(1000, 1230, need) == 0.925  # 200 + 1100 * 0.925 = 1217.5 fits, 0.95 = 1245 does not
    assert len(calls) <= 6
    assert ui_scale.fit_scale(2000, 2000, need) == 1.0
    assert ui_scale.fit_scale(300, 300, need) == ui_scale.MIN_SCALE  # nothing fits: the smallest scale, the page scrolls


@pytest.fixture
def window(qtbot, tmp_path, monkeypatch):
    shutil.copytree(LAUNCHER / "assets", tmp_path / "assets")  # the stylesheet (resources = the root given)
    monkeypatch.setattr(controllers_page.DeviceManager, "start", lambda self: None)  # never read a pad
    from backend.controllers import devices
    monkeypatch.setattr(devices, "WINDOWS", False)  # nor XInput / joysticks / keys, which the page reads on every tick
    services = Services.create(tmp_path)
    from gui.main_window import MainWindow
    w = MainWindow(services)
    qtbot.addWidget(w)
    w.setAttribute(Qt.WA_DontShowOnScreen, True)
    (tmp_path / "input_configs").mkdir()
    w.controllers.set_input_configs(tmp_path / "input_configs")
    w.navigate(w.CONTROLLERS_PAGE)
    yield w
    w.controllers.shutdown()


def _settle(qtbot, w) -> None:
    qtbot.wait(120)
    w._fit_timer.stop()
    w._fit_ui_scale()
    qtbot.wait(30)


def test_a_small_window_draws_the_controllers_page_smaller_and_whole(qtbot, window) -> None:
    w = window
    w.resize(2560, 1400)
    w.show()
    _settle(qtbot, w)
    assert w.ui_scale == 1.0
    spin = w.controllers.findChild(controllers_page.IntSlider).spin
    assert spin.width() == 74
    sidebar, brand = w.ui.sidebar.width(), w.ui.brandLabel.pixmap().height()
    title_font = w.ui.modsTitle.font().pointSizeF()

    w.resize(1280, 800)
    _settle(qtbot, w)
    assert ui_scale.MIN_SCALE < w.ui_scale < 1.0
    need = w._ui_need()
    assert need.width() <= w.ui.pages.width() and need.height() <= w.ui.pages.height()
    assert w.controllers.ui.controlsScroll.verticalScrollBar().maximum() == 0  # nothing to scroll: it all fits
    assert spin.width() == round(74 * w.ui_scale)  # scaled once, not again at every restyle
    # only the Controllers page scales (user, 2026-11-28): the sidebar and the other pages keep their full size
    assert w.ui.sidebar.width() == sidebar and w.ui.brandLabel.pixmap().height() == brand
    assert w.content.styleSheet() == "" and w.ui.modsTitle.font().pointSizeF() == title_font
    assert w.ui.controllersPage.styleSheet() != ""
    small = w.ui_scale

    w.resize(1500, 950)  # a bit bigger: a bigger scale, still whole
    _settle(qtbot, w)
    assert w.ui_scale > small
    assert w.controllers.ui.controlsScroll.verticalScrollBar().maximum() == 0
    bigger = w.ui_scale

    w.navigate(1)  # another page in front: resizing the window leaves the Controllers page's scale alone
    w.resize(1280, 800)
    _settle(qtbot, w)
    assert w.ui_scale == bigger and w.ui.sidebar.width() == sidebar
    w.navigate(w.CONTROLLERS_PAGE)  # back on Controllers: fitted again at once
    assert w.ui_scale == small

    w.resize(2560, 1400)  # back to full size: exactly the sizes it started with
    _settle(qtbot, w)
    assert w.ui_scale == 1.0
    assert w.ui.sidebar.width() == sidebar and w.ui.brandLabel.pixmap().height() == brand
    assert w.ui.controllersPage.styleSheet() == "" and spin.width() == 74


def test_the_minimum_window_rearranges_the_page_instead_of_scrolling_sideways(qtbot, window) -> None:
    w = window
    scroll = w.controllers.ui.controlsScroll
    for size in ((960, 620), (1100, 700), (1920, 1080), (960, 620)):
        w.resize(*size)
        w.show()
        _settle(qtbot, w)
        assert scroll.horizontalScrollBar().maximum() == 0, size
        assert w.ui.sidebar.minimumSizeHint().height() <= w.height(), size  # every tab fits: the logo gives way (_fit_logo)
    assert w.ui_scale == ui_scale.MIN_SCALE and scroll.verticalScrollBar().maximum() > 0


def test_a_tiny_window_stops_at_the_smallest_scale_and_scrolls(qtbot, window) -> None:
    w = window
    w.resize(700, 440)
    w.show()
    _settle(qtbot, w)
    assert w.ui_scale == ui_scale.MIN_SCALE
    assert w.controllers.ui.controlsScroll.verticalScrollBar().maximum() > 0


def test_the_page_lines_up_with_the_other_pages_and_itself(qtbot, window, monkeypatch) -> None:
    w, page = window, window.controllers
    monkeypatch.setattr(page, "ask_to_save", lambda: True)  # closing with changes would stop at a real dialog
    assert "font-size: 9pt" in ui_scale.scale_stylesheet("* { font-size: 10pt; }", ui_scale.MIN_SCALE)  # nothing under 9 pt
    w.show()
    boxes = {b.key: b for b in page._bindings}
    for size in ((960, 620), (1920, 1080), (1200, 750)):
        w.resize(*size)
        _settle(qtbot, w)
        title = page.ui.controllersTitle
        assert title.mapTo(page, QPoint(0, 0)) == QPoint(30, 26), size  # where Settings and Profiles have theirs, at every scale
        assert title.font().pointSizeF() == w.ui.settingsTitle.font().pointSizeF()
        for keys in (("L2", "L1", "L3"), ("R2", "R1", "R3")):
            assert len({boxes[k].mapTo(page, QPoint(0, 0)).x() for k in keys}) == 1, (size, keys)
    qtbot.wait(100)  # the cards follow the side column one layout pass later
    assert page._card_boxes[0].width() == boxes["L2"].parentWidget().width()  # the first card ends with its column
    assert page.ui.saveControllersButton.mapTo(page, QPoint(0, 0)).x() + page.ui.saveControllersButton.width() == \
        boxes["R2"].parentWidget().mapTo(page, QPoint(0, 0)).x() + boxes["R2"].parentWidget().width()
    page.editor.current().handler = Handler.sdl  # not in the list: the box turns editable, its popup rows stay full height
    page._show_model()
    page._show_model()
    assert page.ui.handlerCombo.isEditable() and isinstance(page.ui.handlerCombo.itemDelegate(), QStyledItemDelegate)


def test_the_window_can_be_resized_from_every_edge_and_corner(qtbot, window) -> None:
    """User, 2026-12-30: "allow the launcher to be resized". Windows asks a window without a frame where its border is."""
    import ctypes
    from ctypes import wintypes
    w = window
    w.resize(1200, 750); w.show(); w.navigate(0); _settle(qtbot, w)
    # Windows' names: left 10, right 11, top 12, top left 13, top right 14, bottom 15, bottom left 16, bottom right 17
    places = {(3, 300): 10, (1196, 300): 11, (600, 3): 12, (3, 12): 13, (12, 3): 13, (1196, 12): 14, (600, 746): 15, (12, 746): 16, (1190, 746): 17,
              (600, 300): 0, (12, 12): 0, (w.titlebar.close.mapTo(w, w.titlebar.close.rect().topRight()).x(), 9): 0}  # inside: the page, the close button
    assert {at: w._border_at(*at, 1200, 750) for at in places} == places
    assert w._border_at(10, 300, 1800, 1125, 1.5) == 10 and w._border_at(11, 300, 1800, 1125, 1.5) == 0  # 150 % display scaling: 10.5 pixels

    def ask(x: int, y: int):  # as Windows does, in screen pixels
        r = wintypes.RECT(); ctypes.windll.user32.GetWindowRect(wintypes.HWND(int(w.winId())), ctypes.byref(r))
        msg = wintypes.MSG(int(w.winId()), 0x0084, 0, ((r.top + y) & 0xFFFF) << 16 | (r.left + x) & 0xFFFF)
        return w.nativeEvent(b"windows_generic_MSG", ctypes.addressof(msg))
    if QApplication.platformName() != "windows": return  # (offscreen has no real window to ask about)
    assert ask(3, 300) == (True, 10) and ask(600, 300)[0] is False
    w.showMaximized()
    assert ask(3, 300)[0] is False
