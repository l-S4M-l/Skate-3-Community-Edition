from __future__ import annotations

import logging
import textwrap
import time
from pathlib import Path
from typing import Callable

from PyQt5.QtCore import QBuffer, QEasingCurve, QEvent, QIODevice, QObject, QPoint, QProcess, QRectF, QSize, QTimer, Qt, QVariantAnimation
from PyQt5.QtGui import QColor, QFocusEvent, QImage, QImageReader, QMouseEvent, QPainter, QPainterPath, QPaintEvent, QPen, QPixmap
from PyQt5.QtWidgets import (QAbstractItemView, QAbstractScrollArea, QAbstractSlider, QAbstractSpinBox, QApplication, QCheckBox,
                             QComboBox, QFrame, QHBoxLayout, QLabel, QScrollArea, QScrollBar, QSizePolicy, QToolButton, QVBoxLayout, QWidget)

from backend import crash_report

ACCENT = QColor("#ff7400")
SCROLLBAR_WIDTH = 10  # main.qss QScrollBar:vertical


class ToggleSwitch(QCheckBox):
    """An on / off switch (a QCheckBox underneath: isChecked, toggled). Drawn as a track and a knob, no text."""

    def __init__(self, checked: bool = False, parent: QWidget | None = None):
        super().__init__(parent)
        self.setChecked(checked)
        self.setCursor(Qt.PointingHandCursor)
        self.setSizePolicy(QSizePolicy.Fixed, QSizePolicy.Fixed)
        self._ring = False  # reached with the keyboard: show where the focus is (a click needs no ring)

    def focusInEvent(self, event: QFocusEvent) -> None:  # noqa: N802 (Qt)
        self._ring = event.reason() in (Qt.TabFocusReason, Qt.BacktabFocusReason, Qt.ShortcutFocusReason)
        super().focusInEvent(event)

    def sizeHint(self) -> QSize:  # noqa: N802 (Qt)
        return QSize(42, 24)

    def minimumSizeHint(self) -> QSize:  # noqa: N802 (Qt)
        return self.sizeHint()

    def hitButton(self, pos: QPoint) -> bool:  # noqa: N802 (Qt)
        return self.rect().contains(pos)

    def paintEvent(self, _event: object) -> None:  # noqa: N802 (Qt)
        painter = QPainter(self)
        track = QRectF(self.rect()).adjusted(0, 1, 0, -1)
        paint_switch(painter, track, self.isChecked(), self.isEnabled(), self.underMouse())
        if self._ring and self.hasFocus():
            painter.setRenderHint(QPainter.Antialiasing, True)
            painter.setPen(QPen(QColor("#f4f5f6"), 2))
            painter.setBrush(Qt.NoBrush)
            inner = track.adjusted(1, 1, -1, -1)
            painter.drawRoundedRect(inner, inner.height() / 2, inner.height() / 2)
        painter.end()


def paint_switch(painter: QPainter, rect: QRectF, on: bool, enabled: bool = True, hot: bool = False) -> None:
    """The switch drawn in `rect` (also by the mod cards, gui/mod_cards.py)."""
    painter.save()
    painter.setRenderHint(QPainter.Antialiasing, True)
    if not enabled:
        painter.setOpacity(0.4)
    radius = rect.height() / 2
    if on:
        painter.setPen(Qt.NoPen)
        painter.setBrush(QColor("#ff8f33") if hot else ACCENT)
        painter.drawRoundedRect(rect, radius, radius)
    else:
        painter.setPen(QPen(QColor("#a6b0b6" if hot else "#5b676e"), 1))
        painter.setBrush(QColor("#121618"))
        painter.drawRoundedRect(rect.adjusted(0.5, 0.5, -0.5, -0.5), radius, radius)
    knob = rect.height() - 8
    x = rect.right() - 4 - knob if on else rect.left() + 4
    painter.setPen(Qt.NoPen)
    painter.setBrush(QColor("#160900" if on else "#a6b0b6"))
    painter.drawEllipse(QRectF(x, rect.top() + 4, knob, knob))
    painter.restore()


class SettingsCard(QFrame):
    """A rounded box of setting rows with a thin line between them (the Settings tabs)."""

    def __init__(self, parent: QWidget | None = None):
        super().__init__(parent)
        self.setObjectName("settingsCard")
        self.rows = QVBoxLayout(self)
        self.rows.setContentsMargins(0, 0, 0, 0)
        self.rows.setSpacing(0)

    def add_row(self, row: QWidget) -> QWidget:
        if self.rows.count():
            line = QFrame()
            line.setObjectName("settingDivider")
            line.setFixedHeight(1)
            self.rows.addWidget(line)
        self.rows.addWidget(row)
        row.installEventFilter(self)
        return row

    def eventFilter(self, obj: QObject, event: QEvent) -> bool:  # noqa: N802 (Qt)
        if event.type() in (QEvent.ShowToParent, QEvent.HideToParent):
            self._place_dividers()
        return False

    def _place_dividers(self) -> None:
        """A line only between two rows that show: a hidden row (the search, Roll back) takes its line with it."""
        line, above = None, False
        for i in range(self.rows.count()):
            w = self.rows.itemAt(i).widget()
            if w is None:
                continue
            if w.objectName() == "settingDivider":
                line = w
                continue
            shown = not (w.isHidden() and w.testAttribute(Qt.WA_WState_ExplicitShowHide))  # (not yet shown counts as shown)
            if line is not None:
                line.setVisible(shown and above)
            line, above = None, above or shown


class ShortText(QLabel):
    """A setting's explanation on one line, cut with an ellipsis; all of it in the tooltip, and in place after a click (again: short)."""

    def __init__(self, text: str):
        super().__init__(text)
        self.setObjectName("settingDescription"); self.setTextFormat(Qt.PlainText); self.setWordWrap(True)
        self.setMinimumWidth(1); self.setSizePolicy(QSizePolicy.Ignored, QSizePolicy.Preferred)
        self.open = False

    def _cut(self) -> bool:
        return self.fontMetrics().horizontalAdvance(self.text()) > self.width()

    def heightForWidth(self, width: int) -> int:  # noqa: N802 (Qt)
        return super().heightForWidth(width) if self.open else self.fontMetrics().height()

    def sizeHint(self) -> QSize:  # noqa: N802 (Qt)
        return super().sizeHint() if self.open else QSize(1, self.fontMetrics().height())

    def minimumSizeHint(self) -> QSize:  # noqa: N802 (Qt)
        return QSize(1, self.fontMetrics().height())

    def resizeEvent(self, event: object) -> None:  # noqa: N802 (Qt)
        super().resizeEvent(event)
        more = self.open or self._cut()
        self.setToolTip("" if self.open or not more else textwrap.fill(self.text(), 90))
        self.setCursor(Qt.PointingHandCursor if more else Qt.ArrowCursor)

    def mouseReleaseEvent(self, event: QMouseEvent) -> None:  # noqa: N802 (Qt)
        if event.button() == Qt.LeftButton and self.rect().contains(event.pos()) and (self.open or self._cut()):
            self.open = not self.open; self.updateGeometry(); self.update()

    def paintEvent(self, event: QPaintEvent) -> None:  # noqa: N802 (Qt)
        if self.open: super().paintEvent(event); return
        painter = QPainter(self); painter.setPen(self.palette().color(self.foregroundRole()))
        painter.drawText(self.rect(), Qt.AlignLeft | Qt.AlignVCenter, self.fontMetrics().elidedText(self.text(), Qt.ElideRight, self.width())); painter.end()


class StatusLine(QLabel):
    """A result line that takes no room while it has nothing to say."""

    def __init__(self, parent: QWidget | None = None):
        super().__init__(parent)
        self.setWordWrap(True)
        self.hide()

    def setText(self, text: str) -> None:  # noqa: N802 (Qt)
        super().setText(text)
        self.setVisible(bool(text))


def setting_row(title: str, text: str = "", editor: QWidget | None = None, below: bool = False, tooltip: str = "") -> QWidget:
    """One setting: its name and a line on what it does (ShortText) on the left, its control on the right (or under the text, `below`,
    for a wide one such as a path)."""
    row = QWidget()
    row.setObjectName("settingRow")
    outer = QVBoxLayout(row)
    outer.setContentsMargins(16, 6, 16, 7)
    outer.setSpacing(6)
    line = QHBoxLayout()
    line.setSpacing(18)
    words = QVBoxLayout()
    words.setSpacing(1)
    words.addStretch(1)  # beside a taller control the name and its line stay together, in the middle
    name = QLabel(title)
    name.setObjectName("settingName")
    if tooltip:
        name.setToolTip(tooltip)
    words.addWidget(name)
    if text:
        words.addWidget(ShortText(text))
    words.addStretch(1)
    line.addLayout(words, 1)
    line.addStretch(0)  # takes what the capped words leave: they stay on the left
    outer.addLayout(line)
    if editor is not None:
        if below:
            outer.addWidget(editor)
        else:
            line.addWidget(editor, 0, Qt.AlignRight | Qt.AlignVCenter)
    return row


class _ScrollBody(QWidget):
    """What scroll_area scrolls. A scroll area asks for the preferred height; this answers with the least the page needs at
    that width, so its lists shrink first and it scrolls only when its rows would be squashed."""

    def __init__(self, page: QWidget):
        super().__init__()
        self.page = page
        layout = QVBoxLayout(self)
        layout.setContentsMargins(0, 0, 0, 0)
        layout.addWidget(page)

    def heightForWidth(self, width: int) -> int:  # noqa: N802 (Qt)
        return self.page.layout().minimumHeightForWidth(width)


class GutterScrollArea(QScrollArea):
    """Keeps the scroll bar's room while there is none, so what is in it ends at the same place either way (the Settings tabs)."""

    def __init__(self, parent: QWidget | None = None):
        super().__init__(parent)
        self.setFocusPolicy(Qt.NoFocus)  # Tab goes to what is in it, not to the area itself
        # a method, not a closure: Qt drops the connection with the area
        self.verticalScrollBar().rangeChanged.connect(self._keep_gutter)
        self._keep_gutter(0, 0)

    def _keep_gutter(self, low: int, high: int) -> None:
        self.setViewportMargins(0, 0, 0 if high > low else SCROLLBAR_WIDTH, 0)

    def showEvent(self, event: object) -> None:  # noqa: N802 (Qt)
        super().showEvent(event)
        QTimer.singleShot(0, self._lay_out_again)

    def _lay_out_again(self) -> None:
        """The window had another size while this tab was away: without it the page keeps the width from before the gutter."""
        layout = self.widget().layout() if self.widget() else None
        if layout is not None:
            layout.invalidate(); layout.activate()


def scroll_area(page: QWidget, kind: type[QScrollArea] = QScrollArea) -> QScrollArea:
    """`page` in a scroll area (the Game tab's look, main.qss settingsScroll): in a window too small for it, it scrolls instead
    of squashing its rows."""
    scroll = kind()
    scroll.setObjectName("settingsScroll")
    scroll.setWidgetResizable(True)
    scroll.setFrameShape(QScrollArea.NoFrame)
    scroll.setFocusPolicy(Qt.NoFocus)
    body = _ScrollBody(page)
    scroll.setWidget(body)
    body.setAutoFillBackground(False)  # setWidget turns it on
    page.show()  # a page taken out of a stacked widget comes hidden
    return scroll


def section_title(text: str) -> QLabel:
    label = QLabel(text)
    label.setObjectName("settingsSectionTitle")
    return label


def start_hidden_game(process: QProcess, run: object, finished: Callable[[int], None], status: QLabel) -> None:
    """Start a page's hidden game (`run`: its command and folder); `finished(exit code)` once it has ended. One that cannot be started
    never says finished: it ends here at once, and `status` says why."""
    def failed(error: QProcess.ProcessError) -> None:
        if error == QProcess.FailedToStart: finished(-1); status.setText("skate 3.exe could not be started.")
    started = time.time()
    def ended(code: int, _status: QProcess.ExitStatus) -> None:
        finished(code)
        if crash_report.is_crash(code): hidden_game_crashed(Path(run.command[0]), code, started, status)
    process.finished.connect(ended); process.errorOccurred.connect(failed)
    process.setWorkingDirectory(str(run.cwd)); process.start(run.command[0], run.command[1:])


def hidden_game_crashed(executable: Path, code: int, started: float, status: QLabel) -> None:
    """==== crash report ==== What happened, under what the page says already, and the crash window (gui/main_window.py show_crash)."""
    try: report = crash_report.finish(crash_report.of_run(executable, code, started, hidden=True))
    except OSError as exc:
        logging.getLogger("launcher.crash").warning("No crash report: %s", exc)
        status.setText(f"{status.text()}\nSkate 3 crashed. {crash_report.in_words(code)}"); return
    status.setText(f"{status.text()}\nSkate 3 crashed. {report.what}")
    window = status.window()
    if hasattr(window, "show_crash"): QTimer.singleShot(0, lambda: window.show_crash(report.path))  # (it stays open: not in the process's slot)


def filter_setting_rows(root: QWidget, query: str) -> int:
    """Settings search (user 2026-12-20: "add a search make it index everything"): under `root`, every setting row whose name,
    description, config key (its tooltip), choices or section (its title and intro) lack `query` is hidden, and so are the cards, section
    titles and section intros left empty. Returns how many rows match; an empty query shows everything again, but a row its page hid (its "unavailable" property)."""
    q = " ".join(query.split()).casefold()
    matched = 0
    for card in root.findChildren(SettingsCard):
        # the title and intro just above the card in its layout
        layout = card.parentWidget().layout() if card.parentWidget() else None
        at = layout.indexOf(card) if layout is not None else -1
        heads = []
        for k in range(at - 1, -1, -1):
            above = layout.itemAt(k).widget()
            if above is None:
                continue
            if isinstance(above, SettingsCard):
                break
            if above.objectName() in ("settingsSectionTitle", "settingDescription"):
                heads.append(above)
        section = [head.text() for head in heads]
        visible = 0
        for i in range(card.rows.count()):
            w = card.rows.itemAt(i).widget()
            if w is None:
                continue
            if w.objectName() == "settingRow":
                words = [label.text() + " " + label.toolTip() for label in w.findChildren(QLabel)]
                words += section + [box.itemText(k) for box in w.findChildren(QComboBox) for k in range(box.count())]
                hit = not w.property("unavailable") and (not q or q in " ".join(words).casefold())
                w.setVisible(hit)
                visible += hit
        card.setVisible(visible > 0)
        matched += visible
        for head in heads:
            head.setVisible(visible > 0)
    return matched


def read_picture(source: str | bytes, *formats: bytes) -> QImage:
    """A picture out of a file somebody shared (its path or its bytes), read as one of `formats` only; a null one when it is none of them.
    Left to itself Qt goes by the content whatever the file is called, and some of its readers (WebP) are old ones with known holes."""
    for fmt in formats:
        device = QBuffer()
        if isinstance(source, bytes):
            device.setData(source); device.open(QIODevice.ReadOnly)
        reader = QImageReader(device, fmt) if isinstance(source, bytes) else QImageReader(source, fmt)
        reader.setAutoDetectImageFormat(False)
        size = reader.size()
        if size.isValid() and size.width() * size.height() <= 8192 * 8192:  # (the game's largest texture)
            return reader.read()
    return QImage()


class WheelGuard(QObject):
    """App-wide wheel handling, and plain words in every label (main.py installs it on the QApplication).

    - A label, a message box or a tooltip that does not say it holds markup shows its text as it is. Qt would read any text with a tag in it
      as a web page and open the pictures it names, on whatever computer, and names out of files people share end up in many of them.

    - A number box, drop-down or slider takes the mouse wheel only while it has the keyboard focus (it was clicked into), so
      scrolling a page never changes a setting on the way (it set the game's exposure_ev to +3: user report, 2026-11-23).
    - Everything else scrolls the nearest scroll area under the mouse that can still move that way (an inner list at its end
      hands on to the page around it), smoothly: each notch slides the page with an eased animation and quick notches add up,
      instead of Qt's jump per notch (user, 2026-11-28: "make the scroll use the smooth one not the steppy one"). A touchpad's
      pixel scrolling is followed as it comes.

    The wheel used to be handed from a box to its parent with sendEvent; Qt passes only spontaneous wheel events further up, so
    over a box (most of the Controllers page and the settings rows) the page did not scroll at all (user, 2026-11-28: "youve
    made scroll wheel not do anything")."""

    PIXELS_PER_NOTCH = 55  # at Windows' default of 3 lines a notch (user, 2026-11-28: 110 "wayy to fast ... like half the speed")
    DURATION_MS = 240
    _BOXES = (QAbstractSpinBox, QComboBox, QAbstractSlider)

    def eventFilter(self, obj: QObject, event: QEvent) -> bool:  # noqa: N802 (Qt)
        if event.type() == QEvent.Polish and isinstance(obj, QLabel) and obj.textFormat() == Qt.AutoText:  # (before its text is laid out)
            obj.setTextFormat(Qt.PlainText)
        if event.type() != QEvent.Wheel or not isinstance(obj, QWidget) or event.modifiers() & Qt.ControlModifier:
            return False
        box = self._box_of(obj)
        if box is not None and box.hasFocus():
            return False  # clicked into: the wheel changes it
        pixels = event.pixelDelta()
        angle = event.angleDelta()
        vertical = abs(angle.y()) >= abs(angle.x()) if pixels.isNull() else abs(pixels.y()) >= abs(pixels.x())
        if pixels.isNull():
            notches = (angle.y() if vertical else angle.x()) / 120.0
            distance = -notches * self.PIXELS_PER_NOTCH * max(1, QApplication.wheelScrollLines()) / 3.0
        else:
            distance = -float(pixels.y() if vertical else pixels.x())
        if distance == 0:
            return box is not None
        bar = self._bar_for(obj, vertical, distance)
        if bar is None:
            return box is not None  # no page to scroll: a box under the mouse still does not change
        if pixels.isNull():
            self._slide(bar, distance)
        else:
            self._stop(bar)
            bar.setValue(round(bar.value() + distance))
        return True

    def _box_of(self, widget: QWidget) -> QWidget | None:
        """The number box / drop-down / slider the widget is (or is part of: a spin box's line edit)."""
        for w in (widget, widget.parentWidget()):
            if isinstance(w, self._BOXES):
                return w
        return None

    def _bar_for(self, widget: QWidget, vertical: bool, distance: float) -> QScrollBar | None:
        """The scroll bar to move: the innermost scroll area that can still move that way, else the innermost that scrolls."""
        first = None
        w = widget
        while w is not None:
            if isinstance(w, QAbstractScrollArea):
                if isinstance(w, QAbstractItemView):  # a list scrolled by whole items would still step: by pixels instead
                    if w.verticalScrollMode() != QAbstractItemView.ScrollPerPixel:
                        w.setVerticalScrollMode(QAbstractItemView.ScrollPerPixel)
                    if w.horizontalScrollMode() != QAbstractItemView.ScrollPerPixel:
                        w.setHorizontalScrollMode(QAbstractItemView.ScrollPerPixel)
                bars = (w.verticalScrollBar(), w.horizontalScrollBar()) if vertical else (w.horizontalScrollBar(),)
                for bar in bars:  # a wheel on a list that only scrolls sideways moves it sideways
                    if bar is None or bar.maximum() <= bar.minimum():
                        continue
                    target = self._target(bar)
                    if (distance > 0 and target < bar.maximum()) or (distance < 0 and target > bar.minimum()):
                        return bar
                    first = first or bar
                    break
            if w.isWindow():
                break
            w = w.parentWidget()
        return first

    @staticmethod
    def _animation(bar: QScrollBar) -> QVariantAnimation | None:
        return bar.findChild(QVariantAnimation, "smoothWheel")

    def _target(self, bar: QScrollBar) -> float:
        """Where the bar is going: the running slide's end, unless something else moved the bar since (keys, a drag, code):
        then that slide is dropped and the bar's own place counts."""
        animation = self._animation(bar)
        if animation is None or animation.state() != QVariantAnimation.Running:
            return float(bar.value())
        if abs(bar.value() - round(float(animation.currentValue()))) > 1:
            animation.stop()
            return float(bar.value())
        return float(animation.endValue())

    def _stop(self, bar: QScrollBar) -> None:
        animation = self._animation(bar)
        if animation is not None:
            animation.stop()

    def _slide(self, bar: QScrollBar, distance: float) -> None:
        target = min(float(bar.maximum()), max(float(bar.minimum()), self._target(bar) + distance))
        animation = self._animation(bar)
        if animation is None:
            animation = QVariantAnimation(bar)
            animation.setObjectName("smoothWheel")
            animation.setEasingCurve(QEasingCurve.OutCubic)
            animation.valueChanged.connect(lambda value, bar=bar: bar.setValue(round(value)))
            bar.sliderPressed.connect(animation.stop)  # dragging the bar takes over
        animation.stop()
        animation.setDuration(self.DURATION_MS)
        animation.setStartValue(float(bar.value()))
        animation.setEndValue(target)
        animation.start()


class CoverImageLabel(QLabel):
    """Aspect-fill image label with clipped six-pixel corners."""

    def __init__(self, parent: object = None):
        super().__init__(parent)
        self._source = QPixmap()
        self._focus = (0.5, 0.5)  # which part stays in view when the picture is cut to fit: (0, 0) top left .. (1, 1) bottom right
        self.setAttribute(Qt.WA_OpaquePaintEvent, False)

    def set_source(self, path: str, focus: tuple[float, float] = (0.5, 0.5)) -> None:
        self._source = QPixmap(path)
        self._focus = focus
        self.update()

    def set_picture(self, picture: QPixmap) -> None:
        self._source = QPixmap(picture)
        self.update()

    def paintEvent(self, event: object) -> None:
        if self._source.isNull():
            super().paintEvent(event)
            return
        painter = QPainter(self)
        painter.setRenderHint(QPainter.Antialiasing, True)
        clip = QPainterPath()
        clip.addRoundedRect(QRectF(self.rect()), 6.0, 6.0)
        painter.setClipPath(clip)
        ratio = self.devicePixelRatioF()  # scaled in screen pixels: sharp at 125 % Windows scaling
        scaled = self._source.scaled(self.size() * ratio, Qt.KeepAspectRatioByExpanding, Qt.SmoothTransformation)
        scaled.setDevicePixelRatio(ratio)
        x = round((self.width() - scaled.width() / ratio) * self._focus[0])
        y = round((self.height() - scaled.height() / ratio) * self._focus[1])
        painter.drawPixmap(x, y, scaled)


class PhotoPen(QToolButton):
    """The pen in the top left of the picture it is in (Home's photo): drawn while the mouse is on the picture or the keyboard on it."""

    def __init__(self, picture: QWidget):
        super().__init__(picture)
        self.setObjectName("photoPen"); self.setToolTip("Change this photo"); self.setAccessibleName("Change this photo")
        self.setFixedSize(34, 34); self.setIconSize(QSize(18, 18)); self.move(10, 10)
        self.setCursor(Qt.PointingHandCursor); self.setFocusPolicy(Qt.TabFocus)
        picture.setAttribute(Qt.WA_Hover, True)  # drawn again, the pen with it, as the mouse comes and goes

    def paintEvent(self, event: QPaintEvent) -> None:  # noqa: N802 (Qt)
        if self.parentWidget().underMouse() or self.hasFocus(): super().paintEvent(event)
