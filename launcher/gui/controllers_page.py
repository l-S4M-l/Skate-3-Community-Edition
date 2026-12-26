"""The Controllers page: RPCS3's Gamepad Settings for the game's input_configs (backend/controllers/editor.py).

It replaces the game's separate controller settings window (the old tools/controller_config). Click a binding and press the
input(s) on the pad (hold several for a combo; Shift+click adds an alternative, right-click clears, Esc cancels). Save writes
the RPCS3 file; a running game reloads it within 2 seconds. Pads are only read while this page shows.
"""
from __future__ import annotations

import time
from pathlib import Path

from PyQt5.QtCore import QEvent, QObject, QPoint, QPointF, QRect, QRectF, QSize, Qt, QTimer, pyqtSignal
from PyQt5.QtGui import QColor, QIcon, QPainter, QPen, QPixmap, QPolygonF
from PyQt5.QtWidgets import (QApplication, QBoxLayout, QCheckBox, QComboBox, QDoubleSpinBox, QGridLayout, QGroupBox, QHBoxLayout, QInputDialog,
                             QLabel, QLayout, QMessageBox, QPushButton, QSizePolicy, QSlider, QSpinBox, QStyle, QStyleOptionTab,
                             QStyledItemDelegate, QStylePainter, QTabBar, QVBoxLayout, QWidget)

from backend.controllers.devices import DeviceManager
from backend.controllers.editor import GAME_SLOTS, Editor
from backend.controllers.pad_config import MAX_PLAYERS, SKATE3_TITLE_IDS, Handler, display_binding, handler_name, thumb_max, trigger_max
from backend.controllers.pad_mapping import XBOX, Ps3Button, XboxPad
from generated.controllersui import Ui_ControllersPage

from .ui_scale import SKIP, scale_of

EDITABLE_HANDLERS = (Handler.null, Handler.keyboard, Handler.ds3, Handler.ds4, Handler.dualsense, Handler.xinput, Handler.mm)
HAS_RUMBLE = (Handler.ds3, Handler.ds4, Handler.dualsense, Handler.xinput)
HAS_RGB = (Handler.ds4, Handler.dualsense)
HAS_PLAYER_LED = (Handler.ds3, Handler.dualsense)
HAS_BATTERY = (Handler.ds3, Handler.ds4, Handler.dualsense)
NARROW = 840  # a page narrower than this (px) has no room for the wide layout even at the smallest scale
HELP = "Click and press the input(s) on the pad (hold several for a combo); Shift+click adds an alternative; right-click clears."


def input_configs_for(executable: str) -> Path | None:
    """The input_configs folder the game reads: gamedata\\input_configs beside skate 3.exe (its game folder layout)."""
    if not executable:
        return None
    return Path(executable).parent / "gamedata" / "input_configs"


class FlowLayout(QLayout):
    """Boxes left to right, wrapping onto a new line when the next one does not fit; each line's boxes share its spare width.
    So the page fits the launcher at any window size (RPCS3's dialog has a fixed width)."""

    def __init__(self, parent: QWidget | None = None, spacing: int = 8):
        super().__init__(parent)
        self._items = []
        self.setSpacing(spacing)
        self.setContentsMargins(0, 0, 0, 0)

    def addItem(self, item) -> None:  # noqa: N802 (Qt)
        self._items.append(item)

    def count(self) -> int:
        return len(self._items)

    def itemAt(self, index: int):  # noqa: N802 (Qt)
        return self._items[index] if 0 <= index < len(self._items) else None

    def takeAt(self, index: int):  # noqa: N802 (Qt)
        return self._items.pop(index) if 0 <= index < len(self._items) else None

    def expandingDirections(self):  # noqa: N802 (Qt)
        return Qt.Orientations(Qt.Horizontal)

    def hasHeightForWidth(self) -> bool:  # noqa: N802 (Qt)
        return True

    def heightForWidth(self, width: int) -> int:  # noqa: N802 (Qt)
        return self._arrange(QRect(0, 0, width, 0), apply=False)

    def setGeometry(self, rect: QRect) -> None:  # noqa: N802 (Qt)
        super().setGeometry(rect)
        self._arrange(rect, apply=True)

    def sizeHint(self) -> QSize:  # noqa: N802 (Qt)
        return self.minimumSize()

    def natural_width(self) -> int:
        """The width with every box on one line (ControllersPage.natural_size)."""
        hints = [item.sizeHint().width() for item in self._items if not item.isEmpty()]
        m = self.contentsMargins()
        return sum(hints) + self.spacing() * max(0, len(hints) - 1) + m.left() + m.right()

    def minimumSize(self) -> QSize:  # noqa: N802 (Qt)
        size = QSize()
        for item in self._items:
            if not item.isEmpty():
                size = size.expandedTo(item.minimumSize())
        m = self.contentsMargins()
        return size + QSize(m.left() + m.right(), m.top() + m.bottom())

    def _arrange(self, rect: QRect, apply: bool) -> int:
        m = self.contentsMargins()
        area = rect.adjusted(m.left(), m.top(), -m.right(), -m.bottom())
        gap = self.spacing()
        rows, row, used = [], [], 0
        for item in self._items:
            if item.isEmpty():  # a hidden box
                continue
            w = item.sizeHint().width()
            if row and used + gap + w > area.width():
                rows.append(row)
                row, used = [], 0
            used += (gap if row else 0) + w
            row.append(item)
        if row:
            rows.append(row)
        y = area.y()
        for row in rows:
            spare = max(0, area.width() - sum(i.sizeHint().width() for i in row) - gap * (len(row) - 1))
            height = max(i.sizeHint().height() for i in row)
            x = area.x()
            for k, item in enumerate(row):
                w = item.sizeHint().width() + spare // len(row) + (spare % len(row) if k == len(row) - 1 else 0)
                if apply:
                    item.setGeometry(QRect(QPoint(x, y), QSize(w, height)))
                x += w + gap
            y += height + gap
        return (y - gap - rect.y() + m.bottom()) if rows else 0


def _flow(*boxes: QWidget) -> QWidget:
    """A widget holding `boxes` in a FlowLayout (a QWidget, so a QVBoxLayout asks it its height for the width it gets)."""
    host = QWidget()
    flow = FlowLayout(host)
    for b in boxes:
        flow.addWidget(b)
    host.setSizePolicy(QSizePolicy.Expanding, QSizePolicy.Preferred)
    return host


class PlayerTabs(QTabBar):
    """Paints each name in its tabTextColor (the stylesheet's tab colour overrides it), so a player with no pad looks off."""

    def paintEvent(self, event) -> None:  # noqa: N802 (Qt)
        p = QStylePainter(self)
        for i in range(self.count()):
            option = QStyleOptionTab()
            self.initStyleOption(option, i)
            p.drawControl(QStyle.CE_TabBarTabShape, option)
            p.setPen(QColor("#747f86") if not self.isEnabled() else QColor("#ff8f33") if option.state & QStyle.State_HasFocus else
                     QColor("#f4f5f6") if option.state & QStyle.State_MouseOver else self.tabTextColor(i))
            gap = round(18 * scale_of(self))  # the tab's margin-right (controllers.qss): the name sits over its underline
            p.drawText(option.rect.adjusted(0, 0, -gap, 0), Qt.AlignCenter, self.tabText(i))


def _glyph_icon(name: str) -> QIcon:
    """The D-pad / stick arrows and the four face-button shapes, drawn (a font's arrow characters differ in size)."""
    icon = QIcon()
    for mode, colour in ((QIcon.Normal, "#f4f5f6"), (QIcon.Disabled, "#747f86")):
        picture = QPixmap(48, 48)
        picture.fill(Qt.transparent)
        p = QPainter(picture)
        p.setRenderHint(QPainter.Antialiasing)
        arrows = {"up": ((24, 9), (42, 37), (6, 37)), "down": ((24, 39), (6, 11), (42, 11)),
                  "left": ((9, 24), (37, 6), (37, 42)), "right": ((39, 24), (11, 42), (11, 6))}
        if name in arrows:
            p.setPen(Qt.NoPen)
            p.setBrush(QColor(colour))
            p.drawPolygon(QPolygonF([QPointF(x, y) for x, y in arrows[name]]))
        else:
            p.setPen(QPen(QColor(colour), 5, Qt.SolidLine, Qt.RoundCap, Qt.RoundJoin))
            if name == "triangle":
                p.drawPolygon(QPolygonF([QPointF(24, 7), QPointF(43, 40), QPointF(5, 40)]))
            elif name == "square":
                p.drawRect(QRectF(8, 8, 32, 32))
            elif name == "circle":
                p.drawEllipse(QRectF(6, 6, 36, 36))
            else:  # cross
                p.drawLine(QPointF(9, 9), QPointF(39, 39))
                p.drawLine(QPointF(39, 9), QPointF(9, 39))
        p.end()
        icon.addPixmap(picture, mode)
    return icon


class BindingButton(QPushButton):
    """One mapping: click binds, Shift+click adds an alternative, right-click clears. Never takes the keyboard focus (a
    keyboard binding must not press it)."""
    bind_requested = pyqtSignal(bool)
    clear_requested = pyqtSignal()

    def __init__(self, key: str, glyph: str = "", parent: QWidget | None = None):
        super().__init__(parent)
        self.key = key
        if glyph:
            self.setIcon(_glyph_icon(glyph))
            self.setIconSize(QSize(11, 11))
        self.setObjectName("bindingButton")
        self.setFocusPolicy(Qt.NoFocus)
        self.setSizePolicy(QSizePolicy.Expanding, QSizePolicy.Fixed)
        self.setMinimumWidth(56)
        self._state = None
        self._full = ""  # the whole binding text; the button shows it shortened with "…" when narrow (the tooltip has it all)
        self.clicked.connect(lambda: self.bind_requested.emit(bool(QApplication.keyboardModifiers() & Qt.ShiftModifier)))

    def contextMenuEvent(self, event) -> None:  # noqa: N802 (Qt)
        self.clear_requested.emit()

    def sizeHint(self) -> QSize:  # noqa: N802 (Qt): wide enough for the whole text when there is room
        hint = super().sizeHint()
        return QSize(max(hint.width(), self.fontMetrics().horizontalAdvance(self._full) + round(24 * scale_of(self)) + self._icon_room()), hint.height())

    def _icon_room(self) -> int:
        return 0 if self.icon().isNull() else self.iconSize().width() + 6

    def minimumSizeHint(self) -> QSize:  # noqa: N802 (Qt): the text never holds the page wider than the launcher
        return QSize(56, super().minimumSizeHint().height())

    def resizeEvent(self, event) -> None:  # noqa: N802 (Qt)
        super().resizeEvent(event)
        self._elide()

    def _elide(self) -> None:
        text = self.fontMetrics().elidedText(self._full, Qt.ElideRight, max(12, self.width() - 16 - self._icon_room()))
        if self.text() != text:
            self.setText(text)

    def show_state(self, text: str, state: str, tip: str) -> None:
        if self._full != text:
            self._full = text
            self.updateGeometry()
            self._elide()
        if self.toolTip() != tip:
            self.setToolTip(tip)
        if state != self._state:  # "", "live", "capture", "off"
            self._state = state
            self.setProperty("state", state)
            self.style().unpolish(self)
            self.style().polish(self)


class IntSlider(QWidget):
    """A slider and its number (type it, or use the arrows; Shift-scroll moves 10 steps)."""
    valueChanged = pyqtSignal(int)

    def __init__(self, minimum: int, maximum: int, parent: QWidget | None = None, suffix: str = ""):
        super().__init__(parent)
        layout = QHBoxLayout(self)
        layout.setContentsMargins(0, 0, 0, 0)
        layout.setSpacing(6)
        self.slider, self.spin = QSlider(Qt.Horizontal), QSpinBox()
        self.spin.setSuffix(suffix)
        self.spin.setFixedWidth(74)
        self.slider.setMinimumWidth(40)
        self.slider.setFocusPolicy(Qt.NoFocus)
        layout.addWidget(self.slider, 1)
        layout.addWidget(self.spin)
        self.set_range(minimum, maximum)
        self.slider.valueChanged.connect(self._from_slider)
        self.spin.valueChanged.connect(self._from_spin)

    def set_range(self, minimum: int, maximum: int) -> None:
        maximum = max(maximum, minimum + 1)
        for w in (self.slider, self.spin):
            w.blockSignals(True)
            w.setRange(minimum, maximum)
            w.blockSignals(False)
        self.slider.setPageStep(max(1, (maximum - minimum) // 20))
        self.slider.setSingleStep(max(1, (maximum - minimum) // 100))

    def value(self) -> int:
        return self.spin.value()

    def setValue(self, value: int) -> None:  # noqa: N802 (Qt)
        for w in (self.slider, self.spin):
            w.blockSignals(True)
            w.setValue(value)
            w.blockSignals(False)

    def _from_slider(self, v: int) -> None:
        self.spin.blockSignals(True)
        self.spin.setValue(v)
        self.spin.blockSignals(False)
        self.valueChanged.emit(v)

    def _from_spin(self, v: int) -> None:
        self.slider.blockSignals(True)
        self.slider.setValue(v)
        self.slider.blockSignals(False)
        self.valueChanged.emit(v)


class HundredthsBox(QDoubleSpinBox):
    """A value stored as hundredths (100 = 1.00), as RPCS3's multipliers / lerp factors."""
    hundredthsChanged = pyqtSignal(int)

    def __init__(self, maximum: int, step: int, parent: QWidget | None = None):
        super().__init__(parent)
        self.setDecimals(2)
        self.setRange(0.0, maximum / 100.0)
        self.setSingleStep(step / 100.0)
        self.valueChanged.connect(lambda v: self.hundredthsChanged.emit(round(v * 100)))

    def set_hundredths(self, value: int) -> None:
        self.blockSignals(True)
        self.setValue(value / 100.0)
        self.blockSignals(False)


class StickPreview(QWidget):
    """Grey: the pad's input. Orange: what the game gets after the deadzone (shaded), anti-deadzone (ring), multiplier and
    squircling. The yellow line on a trigger is its threshold."""

    def __init__(self, parent: QWidget | None = None):
        super().__init__(parent)
        self.setMinimumSize(300, 90)  # short enough that a second game line never scrolls the page
        self.editor: Editor | None = None
        self._k = 1.0

    def paintEvent(self, event) -> None:  # noqa: N802 (Qt)
        e = self.editor
        if e is None:
            return
        p = QPainter(self)
        p.setRenderHint(QPainter.Antialiasing)
        font = self.font()
        font.setFamily("Segoe UI Semibold")
        p.setFont(font)
        live, c = e.live, e.current().config
        h = e.native_handler()
        thumb, trig = thumb_max(h), trigger_max(h)
        k = self._k = scale_of(self)  # the window's scale (gui/ui_scale.py): every length below is a full-size one times k
        w = self.width()
        label = p.fontMetrics().height() + 2 * k
        left_x = (w * 0.5 - 46 * k) / 2.0  # each stick centred in the space beside the two trigger bars
        radius = max(20.0 * k, min(110.0 * k, (self.height() - label - 4 * k) / 2.0, left_x - 8 * k))
        top = max(1.0, (self.height() - 2 * radius - label) / 2.0)
        cy = top + radius
        right_x = w - left_x
        self._stick(p, QPointF(left_x, cy), radius, "Left", live.raw.lx, live.raw.ly, live.emulated.lx, live.emulated.ly,
                    c.lstickdeadzone, c.lstick_anti_deadzone, thumb, live.connected)
        self._stick(p, QPointF(right_x, cy), radius, "Right", live.raw.rx, live.raw.ry, live.emulated.rx, live.emulated.ry,
                    c.rstickdeadzone, c.rstick_anti_deadzone, thumb, live.connected)
        self._trigger(p, QRectF(w * 0.5 - 34 * k, top, 22 * k, radius * 2), "L2", live.raw[Ps3Button.l2], live.emulated[Ps3Button.l2], c.ltriggerthreshold, trig, live.connected)
        self._trigger(p, QRectF(w * 0.5 + 12 * k, top, 22 * k, radius * 2), "R2", live.raw[Ps3Button.r2], live.emulated[Ps3Button.r2], c.rtriggerthreshold, trig, live.connected)
        p.end()

    def _text(self, p: QPainter, x: float, y: float, half: float, text: str, bright: bool) -> None:
        p.setPen(QColor("#747f86" if not self.isEnabled() else "#f4f5f6" if bright else "#a6b0b6"))
        p.drawText(QRectF(x - half, y, 2 * half, p.fontMetrics().height()), Qt.AlignCenter, text)

    def _stick(self, p: QPainter, c: QPointF, r: float, name: str, raw_x: int, raw_y: int, x: int, y: int, dz: int, adz: int,
               thumb: int, connected: bool) -> None:
        k = self._k
        line = QColor("#3a444a" if self.isEnabled() else "#2b3338")
        p.setPen(QPen(line, 1.5))
        p.setBrush(QColor("#121618"))
        p.drawEllipse(c, r, r)
        if thumb:
            dz_r = r * min(1.0, dz / thumb)
            if dz_r > 0:
                p.setPen(Qt.NoPen)
                p.setBrush(QColor("#363f45"))
                p.drawEllipse(c, dz_r, dz_r)
            adz_r = r * min(1.0, adz / thumb)
            if adz_r > 0:
                p.setPen(QPen(QColor("#ff7400"), 1))
                p.setBrush(Qt.NoBrush)
                p.drawEllipse(c, adz_r, adz_r)
        p.setPen(QPen(line, 1))
        p.drawLine(QPointF(c.x() - r, c.y()), QPointF(c.x() + r, c.y()))
        p.drawLine(QPointF(c.x(), c.y() - r), QPointF(c.x(), c.y() + r))
        if connected:
            def pos(v: int) -> float:
                return (v - 127.5) / 127.5 * r
            p.setPen(Qt.NoPen)
            p.setBrush(QColor("#a6b0b6"))
            p.drawEllipse(QPointF(c.x() + pos(raw_x), c.y() + pos(raw_y)), 4.5 * k, 4.5 * k)
            p.setBrush(QColor("#ff7400"))
            p.drawEllipse(QPointF(c.x() + pos(x), c.y() + pos(y)), 6 * k, 6 * k)
        half = min(c.x(), self.width() - c.x(), max(r, 62.0 * k))  # inside the widget and clear of the trigger labels
        self._text(p, c.x(), c.y() + r + 2 * k, half, f"{name}  {x}, {y}" if connected else name, connected)

    def _trigger(self, p: QPainter, rect: QRectF, name: str, raw: int, value: int, threshold: int, trig: int, connected: bool) -> None:
        k = self._k
        p.setPen(QPen(QColor("#3a444a" if self.isEnabled() else "#2b3338"), 1.5))
        p.setBrush(QColor("#121618"))
        p.drawRoundedRect(rect, 4 * k, 4 * k)
        inner = rect.height() - 4 * k
        if connected:
            p.setPen(Qt.NoPen)
            raw_h, value_h = raw * inner / 255, value * inner / 255
            p.setBrush(QColor("#a6b0b6"))
            p.drawRect(QRectF(rect.x() + 2 * k, rect.bottom() - 2 * k - raw_h, 8 * k, raw_h))
            p.setBrush(QColor("#ff7400"))
            p.drawRect(QRectF(rect.x() + 12 * k, rect.bottom() - 2 * k - value_h, 8 * k, value_h))
        if trig:
            ty = rect.bottom() - 2 * k - inner * min(1.0, threshold / trig)
            p.setPen(QPen(QColor("#f2b24c" if self.isEnabled() else "#747f86"), 1.5))
            p.drawLine(QPointF(rect.x() - 3 * k, ty), QPointF(rect.right() + 3 * k, ty))
        self._text(p, rect.center().x(), rect.bottom() + 2 * k, 20 * k, name, False)


def game_word(pad: XboxPad) -> str:
    names = ((XBOX.a, "A"), (XBOX.b, "B"), (XBOX.x, "X"), (XBOX.y, "Y"), (XBOX.left_shoulder, "LB"), (XBOX.right_shoulder, "RB"),
             (XBOX.back, "Back"), (XBOX.start, "Start"), (XBOX.guide, "Guide"), (XBOX.left_thumb, "LS click"), (XBOX.right_thumb, "RS click"),
             (XBOX.dpad_up, "Up"), (XBOX.dpad_down, "Down"), (XBOX.dpad_left, "Left"), (XBOX.dpad_right, "Right"))
    held = " + ".join(n for bit, n in names if pad.buttons & bit) or "no buttons"
    return (f"{held}, LT {pad.left_trigger}, RT {pad.right_trigger}, left stick {pad.left_x} / {pad.left_y}, "
            f"right stick {pad.right_x} / {pad.right_y}")


class _KeyGate(QObject):
    """While a binding waits: the keyboard belongs to it (the pads are read directly); Esc cancels."""

    def __init__(self, page: "ControllersPage"):
        super().__init__(page)
        self.page = page

    def eventFilter(self, obj: QObject, event: QEvent) -> bool:  # noqa: N802 (Qt)
        if event.type() in (QEvent.KeyPress, QEvent.KeyRelease, QEvent.ShortcutOverride) and self.page.editor and self.page.editor.capturing:
            if event.type() == QEvent.KeyPress and event.key() == Qt.Key_Escape:
                self.page.editor.cancel_capture()
            return True
        return False


class ControllersPage(QWidget):
    contents_changed = pyqtSignal()  # after the boxes shown change (the window fits its scale again)

    def __init__(self, parent: QWidget | None = None):
        super().__init__(parent)
        self.ui = Ui_ControllersPage()
        self.ui.setupUi(self)
        self.devices = DeviceManager()
        self.editor: Editor | None = None
        self.input_configs: Path | None = None
        self._last = time.monotonic()
        self._slow = 1e9
        self._bindings: list[BindingButton] = []
        self._refreshers: list = []  # callables that show the model's values in the widgets (on player / profile changes)
        self._shown_signature = None
        self._narrow = False
        self._gate = _KeyGate(self)
        self._unsaved, self._compared = False, 0.0
        self._timer = QTimer(self)
        self._timer.setInterval(16)
        self._timer.timeout.connect(self._tick)
        self.tabs = PlayerTabs()
        self.tabs.setObjectName("playerTabs")
        self.tabs.setDrawBase(False)
        self.tabs.setExpanding(False)
        for p in range(MAX_PLAYERS):
            self.tabs.addTab(f"Player {p + 1}")
            self.tabs.setTabToolTip(p, f"Player {p + 1} is the game's pad {p + 1}." if p < GAME_SLOTS
                                    else f"The game has {GAME_SLOTS} pads: player {p + 1} is saved in the file but not used.")
        self.ui.playerTabsLayout.addWidget(self.tabs)
        self.ui.playerTabsLayout.addStretch(1)
        for h in EDITABLE_HANDLERS:
            self.ui.handlerCombo.addItem(handler_name(h), h)
        for combo, width in ((self.ui.handlerCombo, 120), (self.ui.deviceCombo, 345), (self.ui.profileCombo, 190)):
            combo.setSizeAdjustPolicy(QComboBox.AdjustToMinimumContentsLengthWithIcon)  # a long pad name never wraps the row
            combo.setMinimumWidth(width)
        self.ui.controllersTitle.setStyleSheet("font-size: 23pt; max-height: 46px;")  # the title every page has: not scaled
        for layout in (self.ui.pageLayout, self.ui.headerLayout):  # nor the page margins and the gap under the title
            layout.setProperty(SKIP, True)
        pickers = [self.ui.handlerGroup, self.ui.deviceGroup, self.ui.profileGroup]
        for g in pickers:  # out of the .ui's fixed row: they wrap when the launcher is narrow
            self.ui.pickersLayout.removeWidget(g)
            g.setProperty("bare", True)  # no frame: just a caption over the controls (controllers.qss)
            g.layout().setContentsMargins(0, 0, 0, 0)
            g.layout().setSpacing(8)
            g.layout().setStretch(0, 1)  # spare width goes to the combo box, not the buttons
        for b in (self.ui.refreshButton, self.ui.addProfileButton, self.ui.removeProfileButton):
            b.setSizePolicy(QSizePolicy.Fixed, QSizePolicy.Fixed)
        self._pickers = _flow(*pickers)
        self._pickers.layout().setSpacing(14)
        self.ui.pageLayout.insertWidget(self.ui.pageLayout.indexOf(self.ui.playerTabsHost) + 1, self._pickers)
        self.ui.saveControllersButton.setObjectName("saveControllersButton")
        self.ui.filesLabel.setWordWrap(True)  # the input_configs path: wraps instead of widening the page
        for label in (self.ui.statusLabel, self.ui.filesLabel):
            label.setSizePolicy(QSizePolicy.Ignored, QSizePolicy.Preferred)
        self._build_controls()
        self._connect()
        self._set_enabled(False)

    # ------------------------------------------------------------------------------------------------ building
    def _group(self, title: str, inline: bool = False) -> tuple[QGroupBox, QGridLayout]:
        """A card. `inline`: its title on one line with the single control it holds (put that in column 1)."""
        box = QGroupBox("" if inline else title)
        grid = QGridLayout(box)
        grid.setContentsMargins(0, 0, 0, 0)
        grid.setHorizontalSpacing(8)
        grid.setVerticalSpacing(4)
        if inline:
            box.setProperty("inline", True)
            label = QLabel(title)
            label.setObjectName("cardTitle")
            grid.addWidget(label, 0, 0)
            grid.setColumnStretch(1, 1)
        return box, grid

    def _binding(self, key: str, glyph: str = "") -> BindingButton:
        b = BindingButton(key, glyph)
        b.bind_requested.connect(lambda alt, k=key: self._start_capture(k, alt))
        b.clear_requested.connect(lambda k=key: self._clear(k))
        self._bindings.append(b)
        return b

    def _single(self, title: str, key: str) -> QGroupBox:
        box, grid = self._group(title, inline=True)
        if len(title) == 2:  # L1 .. R3: one label width, so their buttons start on one line
            grid.itemAtPosition(0, 0).widget().setMinimumWidth(16)
        grid.addWidget(self._binding(key), 0, 1)
        box.setSizePolicy(QSizePolicy.Preferred, QSizePolicy.Fixed)
        return box

    def _cross(self, title: str, keys: tuple[str, str, str, str], glyphs: tuple[str, str, str, str]) -> QGroupBox:
        """keys: up / left / right / down"""
        box, grid = self._group(title)
        box.setProperty("cross", True)
        grid.setAlignment(Qt.AlignVCenter)  # a taller box keeps the four together
        grid.addWidget(self._binding(keys[0], glyphs[0]), 1, 0, 1, 2, Qt.AlignHCenter)
        grid.addWidget(self._binding(keys[1], glyphs[1]), 2, 0)
        grid.addWidget(self._binding(keys[2], glyphs[2]), 2, 1)
        grid.addWidget(self._binding(keys[3], glyphs[3]), 3, 0, 1, 2, Qt.AlignHCenter)
        return box

    def _int_field(self, grid: QGridLayout, row: int, label: str, attr: str, maximum, tip: str, suffix: str = "") -> IntSlider:
        """maximum: a number, or a callable of the handler (the stick / trigger units)."""
        if label:
            grid.addWidget(QLabel(label), row, 0)
        w = IntSlider(0, maximum if isinstance(maximum, int) else 255, suffix=suffix)
        w.setToolTip(tip)
        grid.addWidget(w, row, 1)
        w.valueChanged.connect(lambda v, a=attr: self._set(a, v))

        def refresh(a=attr, widget=w, m=maximum) -> None:
            if callable(m):
                widget.set_range(0, max(m(self.editor.native_handler()), 1))
            widget.setValue(getattr(self.editor.current().config, a))
        self._refreshers.append(refresh)
        return w

    def _spin_field(self, grid: QGridLayout, row: int, col: int, attr: str, maximum: int, step: int, tip: str, suffix: str = "") -> QSpinBox:
        w = QSpinBox()
        w.setRange(0, maximum)
        w.setSingleStep(step)
        w.setSuffix(suffix)
        w.setToolTip(tip)
        grid.addWidget(w, row, col)
        w.valueChanged.connect(lambda v, a=attr: self._set(a, v))

        def refresh(a=attr, widget=w) -> None:
            widget.blockSignals(True)
            widget.setValue(getattr(self.editor.current().config, a))
            widget.blockSignals(False)
        self._refreshers.append(refresh)
        return w

    def _hundredths_field(self, grid: QGridLayout, row: int, col: int, attr: str, maximum: int, step: int, tip: str) -> HundredthsBox:
        w = HundredthsBox(maximum, step)
        w.setToolTip(tip)
        grid.addWidget(w, row, col)
        w.hundredthsChanged.connect(lambda v, a=attr: self._set(a, v))
        self._refreshers.append(lambda a=attr, widget=w: widget.set_hundredths(getattr(self.editor.current().config, a)))
        return w

    def _check_field(self, grid: QGridLayout, row: int, col: int, attr: str, text: str, tip: str) -> QCheckBox:
        w = QCheckBox(text)
        w.setToolTip(tip)
        grid.addWidget(w, row, col)
        w.toggled.connect(lambda v, a=attr: self._set(a, bool(v)))

        def refresh(a=attr, widget=w) -> None:
            widget.blockSignals(True)
            widget.setChecked(getattr(self.editor.current().config, a))
            widget.blockSignals(False)
        self._refreshers.append(refresh)
        return w

    def _build_controls(self) -> None:
        body = self.ui.controlsLayout
        top = QGridLayout()
        top.setContentsMargins(0, 0, 0, 0)
        top.setHorizontalSpacing(6)
        arrows = ("up", "left", "right", "down")
        sides = []
        for shoulder, trigger, stick, cross in (
                ("L1", "L2", "L3", (("D-Pad", ("Up", "Left", "Right", "Down"), arrows),
                                    ("Left Stick", ("Left Stick Up", "Left Stick Left", "Left Stick Right", "Left Stick Down"), arrows))),
                ("R1", "R2", "R3", (("Face Buttons", ("Triangle", "Square", "Circle", "Cross"), ("triangle", "square", "circle", "cross")),
                                    ("Right Stick", ("Right Stick Up", "Right Stick Left", "Right Stick Right", "Right Stick Down"), arrows)))):
            side = QVBoxLayout()
            side.setSpacing(6)
            side.addWidget(self._single(trigger, trigger))
            side.addWidget(self._single(shoulder, shoulder))
            for title, keys, glyphs in cross:
                side.addWidget(self._cross(title, keys, glyphs), 1)
            side.addWidget(self._single(stick, stick))
            sides.append(side)
        middle = QVBoxLayout()
        middle.setSpacing(6)
        row = QHBoxLayout()
        row.setSpacing(6)
        for title, key in (("Select", "Select"), ("PS Button", "PS Button"), ("Start", "Start")):
            row.addWidget(self._single(title, key))
        middle.addLayout(row)
        self._system_row = row
        preview_box, preview_grid = self._group("Stick Preview")
        preview_grid.setVerticalSpacing(2)
        self.preview = StickPreview()
        self.preview.setToolTip(StickPreview.__doc__.replace("\n    ", " "))
        preview_grid.addWidget(self.preview, 0, 0)
        preview_grid.setRowStretch(0, 1)
        self.game_line = QLabel()
        self.game_line.setObjectName("gameLine")
        self.game_line.setAlignment(Qt.AlignCenter)
        self.game_line.setWordWrap(True)  # a long held-buttons line never holds the page wider than the launcher
        preview_grid.addWidget(self.game_line, 1, 0)
        middle.addWidget(preview_box, 1)
        # under the preview: Vibration / LEDs, or the keyboard's Mouse / Stick Interpolation
        options = QHBoxLayout()
        options.setSpacing(6)
        self.vibration_box, g = self._group("Vibration")
        g.addWidget(QLabel("Large motor"), 0, 0)
        self._spin_field(g, 0, 1, "multiplier_vibration_motor_large", 200, 5, "Large Vibration Motor Multiplier.", "%")
        g.addWidget(QLabel("Small motor"), 1, 0)
        self._spin_field(g, 1, 1, "multiplier_vibration_motor_small", 200, 5, "Small Vibration Motor Multiplier.", "%")
        self._int_field(g, 2, "Threshold", "vibration_threshold", 255, "Vibration Threshold: a small-motor value at or above it turns the motor on.")
        self._check_field(g, 3, 0, "switch_vibration_motors", "Switch motors", "Switch Vibration Motors.")
        g.setRowStretch(4, 1)
        self.led_box, g = self._group("")
        self.led_box.setProperty("inline", "head")
        head = QHBoxLayout()  # the title and the battery readout share one line
        head.setSpacing(6)
        title = QLabel("Battery and LED")
        title.setObjectName("cardTitle")
        head.addWidget(title)
        head.addStretch(1)
        head.addWidget(QLabel("Battery"))
        self.battery_label = QLabel("-")
        head.addWidget(self.battery_label)
        g.addLayout(head, 0, 0, 1, 3)
        for i, (name, attr) in enumerate((("R", "color_r"), ("G", "color_g"), ("B", "color_b"))):
            self._int_field(g, 1 + i, name, attr, 255, "Lightbar colour (Color Value R / G / B).")
        self.led_swatch = QLabel()
        self.led_swatch.setFixedWidth(18)  # as high as the three rows beside it
        g.addWidget(self.led_swatch, 1, 2, 3, 1)
        sub = QGridLayout()
        sub.setContentsMargins(0, 0, 0, 0)
        g.addLayout(sub, 4, 0, 1, 3)
        self.led_battery = self._check_field(sub, 0, 0, "led_battery_indicator", "Battery", "Use the lightbar as a battery indicator.")
        self.led_blink = self._check_field(sub, 0, 1, "led_low_battery_blink", "Blink", "Blink the lightbar when the battery is below 20%.")
        self.player_led = self._check_field(sub, 0, 2, "player_led_enabled", "Player LED", "Light the player number LEDs.")
        g.setRowStretch(5, 1)
        self.mouse_box, g = self._group("Mouse")
        g.addWidget(QLabel("Movement"), 0, 0)
        self.mouse_mode = QComboBox()
        self.mouse_mode.setObjectName("mouseMode")
        self.mouse_mode.addItems(["Relative", "Absolute"])
        self.mouse_mode.setToolTip("Mouse Movement Mode (the game has no mouse input: kept in the file for RPCS3).")
        self.mouse_mode.currentTextChanged.connect(lambda t: self._set("mouse_move_mode", t))
        self._refreshers.append(lambda: self._set_combo_text(self.mouse_mode, self.editor.current().config.mouse_move_mode))
        g.addWidget(self.mouse_mode, 0, 1, 1, 2)
        g.addWidget(QLabel("Acceleration"), 1, 0)
        self._hundredths_field(g, 1, 1, "mouse_acceleration_x", 1000, 10, "Mouse Acceleration X Axis.")
        self._hundredths_field(g, 1, 2, "mouse_acceleration_y", 1000, 10, "Mouse Acceleration Y Axis.")
        g.addWidget(QLabel("Deadzone"), 2, 0)
        self._spin_field(g, 2, 1, "mouse_deadzone_x", 255, 5, "Mouse Deadzone X Axis.")
        self._spin_field(g, 2, 2, "mouse_deadzone_y", 255, 5, "Mouse Deadzone Y Axis.")
        g.setRowStretch(3, 1)
        self.lerp_box, g = self._group("Stick Interpolation")
        g.addWidget(QLabel("Left"), 0, 0)
        self._hundredths_field(g, 0, 1, "l_stick_lerp_factor", 100, 5, "Left Stick Lerp Factor: how fast the keyboard stick moves (1.00 = at once).")
        g.addWidget(QLabel("Right"), 1, 0)
        self._hundredths_field(g, 1, 1, "r_stick_lerp_factor", 100, 5, "Right Stick Lerp Factor.")
        g.setRowStretch(2, 1)
        for box in (self.vibration_box, self.led_box, self.mouse_box, self.lerp_box):
            options.addWidget(box, 1)
        options.setContentsMargins(0, 0, 0, 0)
        self._options = QWidget()  # under the preview, or across the whole page when it is narrow
        self._options.setLayout(options)
        self._middle = middle
        middle.addWidget(self._options)
        for column, (layout, stretch) in enumerate(((sides[0], 2), (middle, 5), (sides[1], 2))):
            top.addLayout(layout, 0, column)
            top.setColumnStretch(column, stretch)
        host = QWidget()  # capped, so a tall window does not pull the buttons and the preview apart
        host.setLayout(top)
        host.setMaximumHeight(540)
        body.addWidget(host, 1)
        self._top = top
        # the stick and trigger numbers, then the limiter / pressure / game cards: one grid, so their edges line up
        cards = QGridLayout()
        cards.setContentsMargins(0, 0, 0, 0)
        cards.setHorizontalSpacing(6)
        cards.setVerticalSpacing(6)
        self._card_boxes = []
        for column, (title, rows) in enumerate((
                ("Analog Stick Deadzones", (("L", "lstickdeadzone", "Left Stick Deadzone (in the handler's units)."),
                                            ("R", "rstickdeadzone", "Right Stick Deadzone."))),
                ("Analog Stick Anti-Deadzones", (("L", "lstick_anti_deadzone", "Left Stick Anti-Deadzone: the smallest push the game sees."),
                                                 ("R", "rstick_anti_deadzone", "Right Stick Anti-Deadzone."))),
                ("Trigger Thresholds", (("L", "ltriggerthreshold", "Left Trigger Threshold."),
                                        ("R", "rtriggerthreshold", "Right Trigger Threshold."))))):
            box, g = self._group(title)
            unit = trigger_max if "Trigger" in title else thumb_max
            for r, (label, attr, tip) in enumerate(rows):
                self._int_field(g, r, label, attr, unit, tip)
            self._card_boxes.append(box)
        box, g = self._group("Stick Multipliers")
        g.addWidget(QLabel("L"), 0, 0)
        self._hundredths_field(g, 0, 1, "lstickmultiplier", 200, 5, "Left Stick Multiplier (applied while the Analog Limiter is active).")
        g.addWidget(QLabel("R"), 1, 0)
        self._hundredths_field(g, 1, 1, "rstickmultiplier", 200, 5, "Right Stick Multiplier.")
        g.setColumnStretch(1, 1)
        self._card_boxes.append(box)
        box, g = self._group("Squircle Values")
        g.addWidget(QLabel("L"), 0, 0)
        self._spin_field(g, 0, 1, "lpadsquircling", 20000, 500,
                         "Left Pad Squircling Factor: lets the stick reach the corners of its square range (0 = off, RPCS3's default 4000).")
        g.addWidget(QLabel("R"), 1, 0)
        self._spin_field(g, 1, 1, "rpadsquircling", 20000, 500, "Right Pad Squircling Factor.")
        g.setColumnStretch(1, 1)
        self._card_boxes.append(box)
        box, g = self._group("Analog Limiter")
        g.addWidget(self._binding("Analog Limiter Button"), 0, 0)
        self._check_field(g, 0, 1, "analog_limiter_toggle_mode", "Toggle", "Analog Limiter Toggle Mode: press once to turn it on, again to turn it off.")
        self._card_boxes.append(box)
        box, g = self._group("Pressure Sensitivity Mode")
        g.addWidget(self._binding("Pressure Intensity Button"), 0, 0)
        self._spin_field(g, 0, 1, "pressure_intensity", 100, 5, "Pressure Intensity Percent: how hard the face buttons press while the button is held.", "%")
        self._check_field(g, 0, 2, "pressure_intensity_toggle_mode", "Toggle", "Pressure Intensity Toggle Mode.")
        self._card_boxes.append(box)
        box, g = self._group("Pressure Sensitivity Deadzone")
        self._int_field(g, 0, "", "pressure_intensity_deadzone", 255, "Pressure Intensity Deadzone (0..255).")
        self._card_boxes.append(box)
        box, g = self._group("Game")
        g.setVerticalSpacing(0)
        self.game_slot_label = QLabel()
        g.addWidget(self.game_slot_label, 0, 0)
        note = QLabel("Save, and a running game picks it up.")
        note.setObjectName("dimLabel")
        note.setWordWrap(True)
        g.addWidget(note, 1, 0)
        self._card_boxes.append(box)
        body.addLayout(cards)
        self._cards = cards
        self._side = sides[0].itemAt(0).widget()  # as wide as its column
        self._side.installEventFilter(self)
        self._place_cards()
        body.addStretch(0)

    def _place_cards(self) -> None:
        """Five in a row then four (the last one double), or three by three on a narrow page."""
        for box in self._card_boxes:
            self._cards.removeWidget(box)
        for i, box in enumerate(self._card_boxes):
            if self._narrow:
                self._cards.addWidget(box, i // 3, i % 3)
            else:
                self._cards.addWidget(box, i // 5, i % 5, 1, 2 if i == 8 else 1)
        for column, stretch in enumerate((1, 1, 1, 0, 0) if self._narrow else (0, 3, 3, 2, 2)):
            self._cards.setColumnStretch(column, stretch)
        self._fit_first_card()

    def _fit_first_card(self) -> None:
        """The first card ends where the side column above it does."""
        self._cards.setColumnMinimumWidth(0, 0 if self._narrow else self._side.width())

    def eventFilter(self, obj: QObject, event: QEvent) -> bool:  # noqa: N802 (Qt)
        if obj is self._side and event.type() == QEvent.Resize:
            self._fit_first_card()
        return False

    def resizeEvent(self, event) -> None:  # noqa: N802 (Qt)
        super().resizeEvent(event)
        narrow = event.size().width() < NARROW
        if narrow == self._narrow:
            return
        self._narrow = narrow
        if narrow:
            self.ui.controlsLayout.insertWidget(1, self._options)
        else:
            self._middle.addWidget(self._options)
        # Select / PS / Start stack, so the button columns are wide enough for their names
        self._system_row.setDirection(QBoxLayout.TopToBottom if narrow else QBoxLayout.LeftToRight)
        for i in range(3):  # stacked, the three buttons start on one line (PS Button's label is the widest)
            self._system_row.itemAt(i).widget().layout().itemAtPosition(0, 0).widget().setMinimumWidth(62 if narrow else 0)
        for column, stretch in enumerate((2, 3, 2) if narrow else (2, 5, 2)):
            self._top.setColumnStretch(column, stretch)
        self._place_cards()
        self.contents_changed.emit()

    def natural_size(self) -> QSize:
        """The page's size with every row of boxes on one line and nothing scrolled, at the window's current scale. The
        window draws itself at the scale that makes this fit (MainWindow._fit_ui_scale, gui/ui_scale.py)."""
        self.ensurePolished()
        page = self.ui.pageLayout
        scroll = self.ui.controlsScroll
        controls = scroll.widget()
        frame = 2 * scroll.frameWidth()
        cm = controls.layout().contentsMargins()
        self._cards.setColumnMinimumWidth(0, 0)  # it follows the side column's present width, not what the page needs
        inner = max(self._top.sizeHint().width(), self._cards.sizeHint().width())
        self._fit_first_card()
        width = max(inner + cm.left() + cm.right() + frame, self._pickers.layout().natural_width())
        items = [page.itemAt(i) for i in range(page.count())]
        items = [item for item in items if not item.isEmpty()]
        for item in items:
            if item.widget() not in (scroll, self._pickers):
                width = max(width, item.sizeHint().width())
        height = 0
        for item in items:
            if item.widget() is scroll:
                inside = controls.heightForWidth(width - frame) if controls.hasHeightForWidth() else -1
                height += (inside if inside >= 0 else controls.sizeHint().height()) + frame
            elif item.hasHeightForWidth():
                height += item.heightForWidth(width)
            else:
                height += item.sizeHint().height()
        m = page.contentsMargins()
        height += page.spacing() * max(0, len(items) - 1) + m.top() + m.bottom()
        return QSize(width + m.left() + m.right(), height)

    @staticmethod
    def _set_combo_text(combo: QComboBox, text: str) -> None:
        combo.blockSignals(True)
        combo.setCurrentIndex(max(0, combo.findText(text)))
        combo.blockSignals(False)

    def _connect(self) -> None:
        self.tabs.currentChanged.connect(self._select_player)
        self.ui.handlerCombo.activated.connect(self._pick_handler)
        self.ui.deviceCombo.activated.connect(self._pick_device)
        self.ui.profileCombo.activated.connect(self._pick_profile)
        self.ui.refreshButton.clicked.connect(lambda: (self.devices.refresh(), self.editor and self.editor.refresh()))
        self.ui.addProfileButton.clicked.connect(self._add_profile)
        self.ui.removeProfileButton.clicked.connect(self._remove_profile)
        self.ui.restoreDefaultsButton.clicked.connect(lambda: self._act(lambda e: e.restore_defaults()))
        self.ui.revertButton.clicked.connect(lambda: self._act(lambda e: e.revert()))
        self.ui.saveControllersButton.clicked.connect(lambda: self._act(lambda e: e.save()))

    # ------------------------------------------------------------------------------------------------ the folder
    def set_input_configs(self, folder: Path | None) -> None:
        """The game's input_configs folder (None: no game chosen yet)."""
        folder = Path(folder) if folder else None
        if folder == self.input_configs and self.editor is not None:
            return
        self.input_configs = folder
        self.editor = Editor(self.devices, folder) if folder else None
        self.preview.editor = self.editor
        self._set_enabled(self.editor is not None)
        if self.editor is None:
            self.ui.statusLabel.setText("")
            self.ui.filesLabel.setText("Choose skate 3.exe in Settings > Launch first.")  # level with the buttons
            self.ui.filesLabel.setToolTip("")
            return
        self.tabs.blockSignals(True)
        self.tabs.setCurrentIndex(0)
        self.tabs.blockSignals(False)
        self._show_model()

    def _set_enabled(self, on: bool) -> None:
        for w in (self.tabs, self.ui.handlerGroup, self.ui.deviceGroup, self.ui.profileGroup, self.ui.controlsScroll,
                  self.ui.restoreDefaultsButton, self.ui.revertButton, self.ui.saveControllersButton):
            w.setEnabled(on)

    # ------------------------------------------------------------------------------------------------ lifetime
    def showEvent(self, event) -> None:  # noqa: N802 (Qt)
        super().showEvent(event)
        self.devices.start()
        if self.editor:
            self.editor.refresh()
        self._last = time.monotonic()
        self._timer.start()
        QApplication.instance().installEventFilter(self._gate)

    def hideEvent(self, event) -> None:  # noqa: N802 (Qt)
        super().hideEvent(event)
        self._timer.stop()
        QApplication.instance().removeEventFilter(self._gate)
        if self.editor:
            self.editor.cancel_capture()
        self.devices.stop()

    def fill_status(self) -> None:
        """What the page says about the files and the devices, before its first visit: its size depends on it."""
        if self.editor is None or self.isVisible():
            return
        self.devices.start()
        self.editor.refresh()
        self._tick()
        self.devices.stop()

    def shutdown(self) -> None:
        self._timer.stop()
        self.devices.stop()

    def has_unsaved_changes(self) -> bool:
        return bool(self.editor and self.editor.dirty)

    def ask_to_save(self) -> bool:
        """Unsaved changes: Save / Don't Save / Cancel. False = cancelled."""
        if not self.has_unsaved_changes():
            return True
        answer = QMessageBox.question(self, "Unsaved controller settings", f'Save the changes to "{self.editor.profile}" first?',
                                      QMessageBox.Save | QMessageBox.Discard | QMessageBox.Cancel, QMessageBox.Save)
        if answer == QMessageBox.Cancel:
            return False
        if answer == QMessageBox.Save:
            return self.editor.save()
        self.editor.revert()
        return True

    # ------------------------------------------------------------------------------------------------ actions
    def _act(self, action) -> None:
        if self.editor:
            action(self.editor)
            self._show_model()

    def _set(self, attr: str, value) -> None:
        if self.editor and getattr(self.editor.current().config, attr) != value:
            setattr(self.editor.current().config, attr, value)

    def _select_player(self, index: int) -> None:
        if self.editor:
            self.editor.set_player(index)
            self._show_model()

    def _pick_handler(self, index: int) -> None:
        if self.editor:
            self.editor.set_handler(self.ui.handlerCombo.itemData(index))
            self._show_model()

    def _pick_device(self, index: int) -> None:
        if self.editor:
            self.editor.current().device = self.ui.deviceCombo.itemData(index)
            self._show_model()

    def _pick_profile(self, index: int) -> None:
        if not self.editor:
            return
        name = self.ui.profileCombo.itemData(index)
        if name == self.editor.profile:
            return
        if not self.ask_to_save():
            self._show_model()
            return
        self.editor.select_profile(name)
        self._show_model()

    def _add_profile(self) -> None:
        if not self.editor or not self.ask_to_save():
            return
        while True:
            name, ok = QInputDialog.getText(self, "New profile", "Name (saved as input_configs\\global\\<name>.yml):")
            if not ok:
                return
            problem = self.editor.add_profile(name)
            if not problem:
                break
            QMessageBox.warning(self, "New profile", problem)
        self._show_model()

    def _remove_profile(self) -> None:
        if not self.editor or not self.editor.removable:
            return
        if QMessageBox.question(self, "Remove profile", f'Delete "{self.editor.profile}" ({self.editor.file.name})? This can\'t be undone.',
                                QMessageBox.Yes | QMessageBox.No, QMessageBox.No) == QMessageBox.Yes:
            self.editor.remove_profile()
            self._show_model()

    def _start_capture(self, key: str, alternative: bool) -> None:
        if self.editor:
            self.editor.start_capture(key, alternative)

    def _clear(self, key: str) -> None:
        if self.editor and not self.editor.capturing:
            self.editor.clear_binding(key)

    # ------------------------------------------------------------------------------------------------ showing the model
    def _show_model(self) -> None:
        """Everything from the model (after a player / handler / profile / file change)."""
        e = self.editor
        if e is None:
            return
        self._fill_profiles()
        p = e.current()
        self.ui.handlerCombo.blockSignals(True)
        index = self.ui.handlerCombo.findData(p.handler)
        if index < 0:
            shown = f"{p.unknown_handler} (not known here)" if p.unknown_handler else f"{handler_name(p.handler)} (not supported)"
            if p.handler is Handler.sdl:
                shown = "SDL (RPCS3's; drives the pad natively)"
            self.ui.handlerCombo.setEditable(True)
            self.ui.handlerCombo.setEditText(shown)
            self.ui.handlerCombo.setToolTip(shown)
            if not isinstance(self.ui.handlerCombo.itemDelegate(), QStyledItemDelegate):  # an editable box's own rows are cramped
                self.ui.handlerCombo.setItemDelegate(QStyledItemDelegate(self.ui.handlerCombo))
        else:
            self.ui.handlerCombo.setEditable(False)
            self.ui.handlerCombo.setCurrentIndex(index)
            self.ui.handlerCombo.setToolTip("")
        self.ui.handlerCombo.blockSignals(False)
        self._fill_devices()
        keyboard = p.handler is Handler.keyboard
        on = p.handler is not Handler.null
        h = e.native_handler()
        for box in (self.vibration_box, self.led_box):
            box.setVisible(not keyboard)
        for box in (self.mouse_box, self.lerp_box):
            box.setVisible(keyboard)
        self.vibration_box.setEnabled(on and h in HAS_RUMBLE)
        rgb = on and h in HAS_RGB
        for w in (self.led_battery, self.led_blink):
            w.setEnabled(rgb)
        self.player_led.setEnabled(on and h in HAS_PLAYER_LED)
        self.ui.controlsScroll.widget().setEnabled(on)
        for refresh in self._refreshers:
            refresh()
        slot = e.player
        self.game_slot_label.setText(f"Player {slot + 1} = the game's pad {slot + 1}" if slot < GAME_SLOTS
                                     else f"Not used (the game has {GAME_SLOTS} pads)")
        self.ui.restoreDefaultsButton.setEnabled(on)
        self._shown_signature = None
        self._tick_view()
        self.contents_changed.emit()

    def _fill_profiles(self) -> None:
        e = self.editor
        combo = self.ui.profileCombo
        combo.blockSignals(True)
        combo.clear()
        for name in e.profiles:
            combo.addItem(f"{name} (Skate 3 per-game config)" if name in SKATE3_TITLE_IDS else name, name)
        index = combo.findData(e.profile)
        if index < 0:
            combo.addItem(e.profile, e.profile)
            index = combo.count() - 1
        if not e.file_exists:
            combo.setItemText(index, combo.itemText(index) + "   (not saved yet)")
        combo.setCurrentIndex(index)
        combo.setToolTip(combo.currentText())
        combo.blockSignals(False)
        self.ui.removeProfileButton.setEnabled(e.removable)

    def _fill_devices(self) -> None:
        e = self.editor
        combo = self.ui.deviceCombo
        if combo.view().isVisible():
            return  # the list is open: refreshed when it closes
        choices = e.device_choices()
        items = [(f"{d}   ({e.device_detail(d)})" if e.device_detail(d) else d, d) for d in choices]
        if [(combo.itemText(i), combo.itemData(i)) for i in range(combo.count())] != items:
            combo.blockSignals(True)
            combo.clear()
            for text, data in items:
                combo.addItem(text, data)
            combo.blockSignals(False)
        combo.blockSignals(True)
        combo.setCurrentIndex(max(0, combo.findData(e.current().device)))
        combo.blockSignals(False)
        handler = e.current().handler
        combo.setEnabled(handler not in (Handler.null, Handler.keyboard, Handler.sdl))
        combo.setToolTip(combo.currentText())

    def _tick(self) -> None:
        now = time.monotonic()
        seconds = min(max(now - self._last, 0.0), 0.1)
        self._last = now
        if self.editor is None:
            return
        self.editor.update(seconds)
        self._slow += seconds
        if self._slow >= 1.0:
            self._slow = 0.0
            self._fill_devices()
        self._tick_view()

    def _tick_view(self) -> None:
        e = self.editor
        if e is None:
            return
        on = e.current().handler is not Handler.null
        for b in self._bindings:
            mapping = e.binding(b.key)
            waiting = e.capturing and e.capture_key == b.key
            text = f"[ Waiting {e.capture_seconds} ]" if waiting else display_binding(mapping)
            state = "capture" if waiting else ("live" if e.binding_active(b.key) else "")
            b.show_state(text, state, f"{b.key}: {display_binding(mapping)}. {HELP}")
            b.setEnabled(on)
        live = e.live
        if not on:
            line = "This player has no pad (handler Null)."
        elif not live.connected:
            line = f"{e.current().device} is not connected."
        else:
            line = "The game gets: " + game_word(live.game)
        if self.game_line.text() != line:
            self.game_line.setText(line)
        self.preview.update()
        c = e.current().config
        swatch = f"background: rgb({c.color_r}, {c.color_g}, {c.color_b}); border-radius: 4px;" if self.led_battery.isEnabled() else "background: #2b3338; border-radius: 4px;"
        if self.led_swatch.styleSheet() != swatch:
            self.led_swatch.setStyleSheet(swatch)
        detail = e.device_detail(e.current().device)
        battery = detail[detail.find("battery ") + 8:].rstrip("%") if "battery " in detail else ""
        self.battery_label.setText(f"{battery}%" if battery else ("-" if e.native_handler() in HAS_BATTERY else "n/a"))
        status = e.status
        if self.ui.statusLabel.text() != status:
            self.ui.statusLabel.setText(status)
        if self.ui.statusLabel.property("capturing") != e.capturing:
            self.ui.statusLabel.setProperty("capturing", e.capturing)
            self.ui.statusLabel.style().unpolish(self.ui.statusLabel)
            self.ui.statusLabel.style().polish(self.ui.statusLabel)
        files = f"{e.game_status}\nFiles: {e.dir}"
        if self.ui.filesLabel.text() != files:
            self.ui.filesLabel.setText(files)
            self.ui.filesLabel.setToolTip(str(e.dir))  # (a long path is cut in a small window)
        if time.monotonic() - self._compared > 0.25:  # (it writes both configs out to compare them: not at every tick)
            self._unsaved, self._compared = e.dirty, time.monotonic()
        self.ui.revertButton.setEnabled(self._unsaved)
        for p in range(MAX_PLAYERS):
            colour = QColor("#f4f5f6") if p == e.player else QColor("#747f86") if e.draft_player(p).handler is Handler.null else QColor("#a6b0b6")
            if self.tabs.tabTextColor(p) != colour:
                self.tabs.setTabTextColor(p, colour)
        title = f"{e.profile}{' *' if self._unsaved else ''}"
        self.ui.gameStatusLabel.setText(f"Editing {title}")
