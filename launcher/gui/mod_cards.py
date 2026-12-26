"""The Mods page's cards (user, 2026-11-28: "i think the mod cards do with some work") and the Profiles page's rows.

Each mod is a QListWidgetItem (its id in Qt.UserRole, its on / off in the check state, as before) drawn by ModCardDelegate:
a card with the mod's picture (or a tile with its icon or initials), a type badge, its name, a line under it and an on / off
switch. The grid shows cards that fill the row; the list shows one wide row per mod with a line of its description. A click on
the switch turns the mod on or off without opening it; a click anywhere else opens its details.
"""
from __future__ import annotations

from PyQt5.QtCore import QEvent, QPointF, QRectF, QSize, Qt
from PyQt5.QtGui import QColor, QFont, QFontMetrics, QLinearGradient, QPainter, QPainterPath, QPen, QPixmap
from PyQt5.QtWidgets import QStyle, QStyledItemDelegate, QStyleOptionViewItem

from .icons import pixmap
from .widgets import paint_switch

ROLE_ID = Qt.UserRole            # the mod's id; "builtin:<key>" for the game's own (config.ini [mods])
ROLE_SUBTITLE = Qt.UserRole + 1  # the line under the name
ROLE_BADGE = Qt.UserRole + 2     # BUILT IN / COSMETICS ...
ROLE_SUMMARY = Qt.UserRole + 3   # the description's first line (the list view)
ROLE_PICTURE = Qt.UserRole + 4   # QPixmap: the mod's thumb.png or its tile
ROLE_GROUP = Qt.UserRole + 5     # True: a card that stands for several mods (HUD Options): an arrow, no switch; a click opens it
ROLE_BLOCKED = Qt.UserRole + 6   # True: greyed out as in the game (the subtitle says why), its switch left alone
PROFILE_NAME, PROFILE_DETAIL, PROFILE_ACTIVE = Qt.UserRole + 1, Qt.UserRole + 2, Qt.UserRole + 3  # a Profiles page row

BADGES = {"cosmetics_texture": "COSMETICS", "wasm": "SCRIPT"}
# the game's own mods with a line icon that says what they are; the others show their initials
BUILTIN_GLYPHS = {"custom_logos": "image", "media_controls": "film", "party_play_plus": "controllers",
                  "realistic_mod": "settings", "trick_packs": "skaters", "graphics_overhaul": "sun", "weather": "cloud", "christmas": "tree",
                  "custom_font": "letters", "custom_challenges": "flag", "pb_leaderboard": "trophy", "clean_replays": "reel", "hud_options": "layout"}
CARD_MIN_WIDTH = 250             # the grid fits as many cards of at least this width as the row holds
TEXT_HEIGHT = 62                 # the grid card's part under the picture
LIST_HEIGHT = 86
PROFILE_HEIGHT = 72

_BG, _BG_HOT = QColor("#1f262a"), QColor("#2a3237")
_DIM, _TEXT, _ACCENT, _WARN = QColor("#a6b0b6"), QColor("#f4f5f6"), QColor("#ff7400"), QColor("#f2b24c")
_INK, _WASH = QColor("#160900"), QColor("#452c17")


def badge_for(mod_type: str) -> str:
    return BADGES.get(mod_type, mod_type.replace("_", " ").upper() or "MOD")


def badge_label(badge: str) -> str:
    """The badge as it is read: COSMETICS -> Cosmetics, REPLAY FX -> Replay FX."""
    return badge.capitalize().replace(" fx", " FX").replace("Tas", "TAS").replace("Hd ", "HD ")


def _font(family: str, size: float) -> QFont:
    font = QFont(family)
    font.setPointSizeF(size)
    return font


def _shade(p: QPainter, rect) -> None:
    shade = QLinearGradient(0, 0, rect.width(), rect.height())
    shade.setColorAt(0.0, QColor("#2a3237"))
    shade.setColorAt(1.0, QColor("#20272a"))
    p.fillRect(rect, shade)


def picture_for(path: str, name: str) -> QPixmap:
    """An installed mod's thumb.png as its card shows it: a see-through picture (a cut-out item) whole over the dark shade, and a
    missing or placeholder one (1 x 1, as the examples ship) as the initials tile."""
    picture = QPixmap(path) if path else QPixmap()
    if picture.isNull() or min(picture.width(), picture.height()) < 16:
        return tile(name)
    if not picture.hasAlphaChannel():
        return picture
    shown = QPixmap(480, 270)
    p = QPainter(shown)
    _shade(p, shown.rect())
    fitted = picture.scaled(shown.size(), Qt.KeepAspectRatio, Qt.SmoothTransformation)
    p.drawPixmap((shown.width() - fitted.width()) // 2, (shown.height() - fitted.height()) // 2, fitted)
    p.end()
    return shown


def tile(name: str, glyph: str = "", size: QSize = QSize(480, 270)) -> QPixmap:
    """The picture of a mod without one: a dark tile with its line icon (gui/icons.py) or the name's initials."""
    picture = QPixmap(size)
    picture.fill(Qt.transparent)
    p = QPainter(picture)
    p.setRenderHint(QPainter.Antialiasing, True)
    p.setRenderHint(QPainter.TextAntialiasing, True)
    _shade(p, picture.rect())
    if glyph:
        side = round(size.height() * 0.34)
        p.drawPixmap((size.width() - side) // 2, (size.height() - side) // 2, pixmap(glyph, _DIM.name(), side, 1.0))
    else:
        words = [w for w in name.replace("+", " ").replace("-", " ").split() if w[:1].isalnum()]
        font = QFont("Segoe UI Semibold")
        font.setPixelSize(round(size.height() * 0.30))
        p.setFont(font)
        p.setPen(_DIM)
        p.drawText(picture.rect(), Qt.AlignCenter, "".join(w[0] for w in words[:2]).upper() or "?")
    p.end()
    return picture


def _frame(p: QPainter, shape_rect: QRectF, radius: float, colour: QColor, width: float) -> None:
    """The card's outline, kept inside the card whatever its width."""
    p.setBrush(Qt.NoBrush)
    p.setPen(QPen(colour, width))
    p.drawRoundedRect(shape_rect.adjusted(width / 2, width / 2, -width / 2, -width / 2), radius, radius)


def _keyboard_focus(option: QStyleOptionViewItem) -> bool:
    return bool(option.state & QStyle.State_HasFocus and option.state & QStyle.State_KeyboardFocusChange)


def _line(p: QPainter, font: QFont, colour: QColor, text: str, left: float, top: float, width: float) -> None:
    """One line of text, cut with an ellipsis."""
    fm = QFontMetrics(font)
    width = max(10, int(width))
    p.setFont(font)
    p.setPen(colour)
    p.drawText(QRectF(left, top, width, fm.height()), Qt.AlignLeft | Qt.AlignVCenter, fm.elidedText(text, Qt.ElideRight, width))


class ModCardDelegate(QStyledItemDelegate):
    def __init__(self, view):
        super().__init__(view)
        self.view = view
        self.mode = "grid"
        self.cell = QSize(CARD_MIN_WIDTH, 200)
        self._scaled: dict = {}
        self._on_switch = False                    # the button went down on a switch
        self.before: dict[str, QRectF] = {}        # while the cards glide to a new layout: where each was (the view's coordinates) ...
        self.way = 1.0                             # ... and how far they have come

    # ------------------------------------------------------------------------------------------------ geometry
    def set_layout(self, mode: str, cell: QSize) -> bool:
        """Grid or list, and the size of one cell; True when that changed."""
        if mode == self.mode and cell == self.cell:
            return False
        self.mode, self.cell = mode, cell
        self._scaled.clear()
        return True

    def sizeHint(self, option: QStyleOptionViewItem, index) -> QSize:  # noqa: N802 (Qt)
        return self.cell

    def card(self, rect) -> QRectF:
        """The card in an item's rectangle (a list's row is as wide as the view, scroll bar and all: no wider than its cell)."""
        place = QRectF(rect)
        place.setWidth(min(place.width(), self.cell.width()))
        return place.adjusted(6, 6, -6, -6)

    def _picture_rect(self, card: QRectF) -> QRectF:
        if self.mode == "grid":
            return QRectF(card.left(), card.top(), card.width(), card.height() - TEXT_HEIGHT)
        h = card.height() - 16
        # a narrow list (the details open in a small window): a square picture leaves room for the name
        return QRectF(card.left() + 8, card.top() + 8, h if card.width() < 420 else round(h * 16 / 9), h)

    def switch_rect(self, card: QRectF) -> QRectF:
        if self.mode == "grid":
            top = card.bottom() - TEXT_HEIGHT
            return QRectF(card.right() - 12 - 42, top + (TEXT_HEIGHT - 22) / 2, 42, 22)
        return QRectF(card.right() - 14 - 42, card.center().y() - 11, 42, 22)

    # ------------------------------------------------------------------------------------------------ drawing
    def _fill(self, picture: QPixmap, size: QSize) -> QPixmap:
        """The picture cropped to fill `size`, sharp at the screen's scale (cached: the grid draws many of the same size)."""
        dpr = self.view.devicePixelRatioF()
        key = (picture.cacheKey(), size.width(), size.height(), dpr)
        found = self._scaled.get(key)
        if found is None:
            wanted = QSize(round(size.width() * dpr), round(size.height() * dpr))
            scaled = picture.scaled(wanted, Qt.KeepAspectRatioByExpanding, Qt.SmoothTransformation)
            x, y = (scaled.width() - wanted.width()) // 2, (scaled.height() - wanted.height()) // 2
            found = scaled.copy(x, y, wanted.width(), wanted.height())
            found.setDevicePixelRatio(dpr)
            if len(self._scaled) > 256:
                self._scaled.clear()
            self._scaled[key] = found
        return found

    def paint(self, p: QPainter, option: QStyleOptionViewItem, index) -> None:
        p.save()
        p.setRenderHint(QPainter.Antialiasing, True)
        p.setRenderHint(QPainter.SmoothPixmapTransform, True)
        grid = self.mode == "grid"
        card = there = self.card(option.rect)
        was = self.before.get(index.data(ROLE_ID)) if self.way < 1 else None
        if was is not None:
            a, b = was.getCoords(), there.getCoords()
            card = QRectF(); card.setCoords(*(x + (y - x) * self.way for x, y in zip(a, b)))
        selected = bool(option.state & QStyle.State_Selected)
        hot = bool(option.state & QStyle.State_MouseOver)
        on = index.data(Qt.CheckStateRole) == Qt.Checked
        blocked = bool(index.data(ROLE_BLOCKED))
        shape = QPainterPath()
        shape.addRoundedRect(card, 10, 10)
        p.fillPath(shape, _BG_HOT if hot or selected else _BG)

        # the picture: rounded with the card (grid) or on its own (list); dimmed while the mod is off or blocked
        frame = self._picture_rect(card)
        if grid:
            square = QPainterPath()
            square.addRect(frame)
            clip = shape.intersected(square)
        else:
            clip = QPainterPath()
            clip.addRoundedRect(frame, 6, 6)
        picture = index.data(ROLE_PICTURE)
        p.save()
        p.setClipPath(clip)
        if isinstance(picture, QPixmap) and not picture.isNull():
            shown = self._fill(picture, self._picture_rect(there).size().toSize())  # (one size a layout: stretched a little while it glides)
            p.drawPixmap(frame, shown, QRectF(shown.rect()))
        if blocked or not on:
            p.fillRect(frame, QColor(18, 22, 24, 140))
        p.restore()

        switch = self.switch_rect(card)
        title_font = _font("Segoe UI Semibold", 10.5)
        sub_font = _font("Segoe UI", 9.5)
        tfm, sfm = QFontMetrics(title_font), QFontMetrics(sub_font)

        # the badge
        badge = badge_label(index.data(ROLE_BADGE) or "")
        badge_left = switch.left()
        if badge and (grid or card.width() >= 420):
            small = _font("Segoe UI Semibold", 9.5)
            fm = QFontMetrics(small)
            w, h = fm.horizontalAdvance(badge) + 16, fm.height() + 4
            if grid:
                chip = QRectF(frame.left() + 12, frame.top() + 12, w, h)
            else:
                chip = QRectF(switch.left() - 16 - w, card.center().y() - h / 2, w, h)
                badge_left = chip.left()
            p.setPen(Qt.NoPen)
            p.setBrush(QColor(18, 22, 24, 215) if grid else _BG if hot or selected else _BG_HOT)
            p.drawRoundedRect(chip, 5, 5)
            p.setFont(small)
            p.setPen(QColor("#d8dde0"))
            p.drawText(chip, Qt.AlignCenter, badge)

        # the words
        title = index.data(Qt.DisplayRole) or ""
        subtitle = index.data(ROLE_SUBTITLE) or ""
        summary = "" if grid else index.data(ROLE_SUMMARY) or ""
        block = tfm.height() + 2 + sfm.height() + (2 + sfm.height() if summary else 0)
        if grid:
            left, right = card.left() + 12, (switch.center().x() - 3 if index.data(ROLE_GROUP) else switch.left()) - 12  # (its arrow is narrower)
            top = card.bottom() - TEXT_HEIGHT + (TEXT_HEIGHT - block) / 2
        else:
            left, right = frame.right() + 12, badge_left - 14
            top = card.center().y() - block / 2
        _line(p, title_font, _TEXT, title, left, top, right - left)
        under = top + tfm.height() + 2
        if blocked:
            p.drawPixmap(QPointF(left, under + (sfm.height() - 13) / 2), pixmap("warn", _WARN.name(), 13))
            _line(p, sub_font, _WARN, subtitle, left + 18, under, right - left - 18)
        else:
            _line(p, sub_font, _DIM, subtitle, left, under, right - left)
        if summary:
            _line(p, sub_font, _DIM, summary, left, under + sfm.height() + 2, right - left)

        if index.data(ROLE_GROUP):  # a group card: an arrow where the switch goes (its mods' switches are in its details)
            p.setPen(QPen(_TEXT if hot or selected else _DIM, 2, Qt.SolidLine, Qt.RoundCap, Qt.RoundJoin))
            c = switch.center()
            p.drawPolyline(QPointF(c.x() - 3, c.y() - 6), QPointF(c.x() + 3, c.y()), QPointF(c.x() - 3, c.y() + 6))
        else:
            paint_switch(p, switch, on, not blocked, hot)

        if selected:
            _frame(p, card, 10, _ACCENT, 2)
        elif _keyboard_focus(option):
            _frame(p, card, 10, _TEXT, 2)
        p.restore()

    # ------------------------------------------------------------------------------------------------ the switch
    def editorEvent(self, event: QEvent, model, option: QStyleOptionViewItem, index) -> bool:  # noqa: N802 (Qt)
        if index.data(ROLE_GROUP) or index.data(ROLE_BLOCKED):
            return False  # no switch to flip: a click anywhere opens the card
        kind = event.type()
        if kind in (QEvent.MouseButtonPress, QEvent.MouseButtonRelease, QEvent.MouseButtonDblClick):
            over = self.switch_rect(self.card(option.rect)).adjusted(-6, -6, 6, 6).contains(QPointF(event.pos()))
            if kind != QEvent.MouseButtonRelease:
                self._on_switch = over
                return over  # a press on the switch neither selects the card nor opens it
            pressed, self._on_switch = self._on_switch, False
            if pressed and over and event.button() == Qt.LeftButton:
                self._flip(model, index)
            return pressed
        if kind == QEvent.MouseMove:
            return self._on_switch  # nor does the hand moving a little before it lets go
        if kind == QEvent.KeyPress and event.key() in (Qt.Key_Space, Qt.Key_Select):
            self._flip(model, index)
            return True
        return False

    @staticmethod
    def _flip(model, index) -> None:
        on = index.data(Qt.CheckStateRole) == Qt.Checked
        model.setData(index, Qt.Unchecked if on else Qt.Checked, Qt.CheckStateRole)


class ProfileDelegate(QStyledItemDelegate):
    """A profile's row: its name, a line on it and, for the active one, an orange outline and an Active tag."""

    def __init__(self, view):
        super().__init__(view)
        self.view = view

    def sizeHint(self, option: QStyleOptionViewItem, index) -> QSize:  # noqa: N802 (Qt)
        return QSize(100, PROFILE_HEIGHT)

    def paint(self, p: QPainter, option: QStyleOptionViewItem, index) -> None:
        p.save()
        p.setRenderHint(QPainter.Antialiasing, True)
        card = QRectF(option.rect).adjusted(0, 0, 0, -8)
        card.setWidth(self.view.width() - 14)  # the scroll bar's place, kept whether it shows or not, so rows never shift
        selected = bool(option.state & QStyle.State_Selected)
        hot = bool(option.state & QStyle.State_MouseOver)
        active = bool(index.data(PROFILE_ACTIVE))
        p.setPen(Qt.NoPen)
        p.setBrush(_WASH if selected else _BG_HOT if hot else _BG)
        p.drawRoundedRect(card, 10, 10)
        p.drawPixmap(QPointF(card.left() + 18, card.center().y() - 11), pixmap("profiles", (_ACCENT if active else _DIM).name(), 22))

        right = card.right() - 16
        if active:
            small = _font("Segoe UI Semibold", 9.5)
            fm = QFontMetrics(small)
            w, h = fm.horizontalAdvance("Active") + 38, fm.height() + 8
            chip = QRectF(right - w, card.center().y() - h / 2, w, h)
            p.setPen(Qt.NoPen)
            p.setBrush(_ACCENT)
            p.drawRoundedRect(chip, 6, 6)
            p.drawPixmap(QPointF(chip.left() + 10, chip.center().y() - 7), pixmap("check", _INK.name(), 14))
            p.setFont(small)
            p.setPen(_INK)
            p.drawText(chip.adjusted(28, 0, -10, 0), Qt.AlignCenter, "Active")
            right = chip.left() - 16

        name_font, sub_font = _font("Segoe UI Semibold", 10.5), _font("Segoe UI", 9.5)
        nfm, sfm = QFontMetrics(name_font), QFontMetrics(sub_font)
        left = card.left() + 56
        top = card.center().y() - (nfm.height() + 2 + sfm.height()) / 2
        _line(p, name_font, _TEXT, index.data(PROFILE_NAME) or "", left, top, right - left)
        _line(p, sub_font, _DIM, index.data(PROFILE_DETAIL) or "", left, top + nfm.height() + 2, right - left)

        if _keyboard_focus(option):
            _frame(p, card, 10, _TEXT, 2)
        elif active:
            _frame(p, card, 10, _ACCENT, 2)
        p.restore()
