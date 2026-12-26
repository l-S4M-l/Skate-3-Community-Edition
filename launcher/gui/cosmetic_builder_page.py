"""The Cosmetic Builder page: a cosmetics pack from your images and a form, checked as
the launcher checks any pack, exported as an .sce or installed here, and previewed by the game itself (backend/cosmetic_builder.py)."""
from __future__ import annotations

import logging
import shutil
import tempfile
from pathlib import Path
from typing import Callable

from PyQt5.QtCore import QEvent, QProcess, QRect, QSize, Qt, QTimer, pyqtSignal
from PyQt5.QtGui import QPixmap
from PyQt5.QtWidgets import (QBoxLayout, QComboBox, QFileDialog, QFrame, QGridLayout, QHBoxLayout, QLabel, QLineEdit, QListView,
                             QListWidget, QListWidgetItem, QMenu, QMessageBox, QPlainTextEdit, QPushButton, QScrollArea, QSizePolicy,
                             QSlider, QStyledItemDelegate, QTabWidget, QVBoxLayout, QWidget)

from backend import cosmetic_builder as cb
from backend.cosmetics import IMAGE_SUFFIXES
from backend.errors import LauncherError
from .icons import icon, pixmap
from .reel_page import NO_GAME, chosen
from .widgets import GutterScrollArea, StatusLine, scroll_area, start_hidden_game

IMAGE_FILTER = "Images (*.png *.jpg *.jpeg)"
log = logging.getLogger(__name__)


def _restyle(widget: QWidget, name: str, value: object) -> None:
    """A property the qss rules read."""
    widget.setProperty(name, value); widget.style().unpolish(widget); widget.style().polish(widget)


def _label(text: str, name: str, wrap: bool = False) -> QLabel:
    label = QLabel(text); label.setObjectName(name); label.setWordWrap(wrap)
    return label


def _fitted(picture: QPixmap, size: QSize, ratio: float) -> QPixmap:
    """`picture` within `size`, scaled in screen pixels: sharp at 125 % Windows scaling."""
    made = picture.scaled(size * ratio, Qt.KeepAspectRatio, Qt.SmoothTransformation); made.setDevicePixelRatio(ratio)
    return made


def _field(text: str, widget: QWidget, *under: QWidget) -> QWidget:
    """A name above its box, and any line that explains it below."""
    box = QWidget(); layout = QVBoxLayout(box); layout.setContentsMargins(0, 0, 0, 0); layout.setSpacing(4)
    name = _label(text, "fieldLabel"); name.setBuddy(widget)
    for w in (name, widget, *under): layout.addWidget(w)
    return box


class ImageSlot(QFrame):
    """One picture of the pack: drop a file on it or click it to pick one; right click (or the x) clears it."""
    changed = pyqtSignal(str)
    HEIGHT = 110  # the pack's names beside it: two labels and two fields
    PICTURE = QSize(72, 42)

    def __init__(self, label: str, hint: str = "", png_only: bool = False):
        super().__init__()
        self.path = ""; self.png_only = png_only; self.setObjectName("imageSlot"); self.setAcceptDrops(True)
        self.setCursor(Qt.PointingHandCursor); self.setToolTip(hint or f"Drop an image here or click to pick one: {label}.")
        self.setFocusPolicy(Qt.StrongFocus); self.setAccessibleName(label)
        self.setSizePolicy(QSizePolicy.Ignored, QSizePolicy.Fixed); self.setMinimumWidth(60); self.setFixedHeight(self.HEIGHT)
        layout = QVBoxLayout(self); layout.setContentsMargins(6, 6, 6, 6); layout.setSpacing(0)
        title = _label(label, "slotTitle", wrap=True); title.setFixedHeight(36); title.setAlignment(Qt.AlignLeft | Qt.AlignTop)
        self.picture = _label("", "slotPicture", wrap=True); self.picture.setAlignment(Qt.AlignCenter)
        self.name = _label("", "slotFile"); self.name.setAlignment(Qt.AlignCenter)
        for widget, height in ((self.picture, self.PICTURE.height()), (self.name, 18)):
            widget.setFixedHeight(height); widget.setSizePolicy(QSizePolicy.Ignored, QSizePolicy.Fixed)
        for widget in (title, self.picture, self.name): layout.addWidget(widget)
        self.clear_button = QPushButton(self); self.clear_button.setObjectName("slotClear"); self.clear_button.setToolTip("Clear")
        self.clear_button.setAccessibleName("Clear"); self.clear_button.setIcon(icon("close", size=10)); self.clear_button.setIconSize(QSize(10, 10))
        self.clear_button.setFixedSize(22, 22); self.clear_button.setCursor(Qt.ArrowCursor)
        self.clear_button.clicked.connect(lambda: self.set_path("", emit=True))
        self.set_path("")

    def set_path(self, path: str, emit: bool = False) -> None:
        self.path = path
        _restyle(self, "filled", bool(path))
        self.clear_button.setVisible(bool(path))
        if path and (image := QPixmap(path)) and not image.isNull():
            self.picture.setPixmap(_fitted(image, self.PICTURE, self.devicePixelRatioF()))
            self.name.setToolTip(path)
        else:
            self.picture.setPixmap(QPixmap()); self.picture.setText("Drop or click" if not path else "Unreadable")
            self.name.setToolTip("")
        self._show_name()
        if emit: self.changed.emit(path)

    def _show_name(self) -> None:
        name = Path(self.path).name if self.name.toolTip() else ""
        self.name.setText(self.name.fontMetrics().elidedText(name, Qt.ElideMiddle, max(0, self.width() - 14)))

    def resizeEvent(self, event) -> None:
        super().resizeEvent(event)
        self.clear_button.move(self.width() - 26, 36); self.clear_button.raise_()
        self._show_name()

    def _accepts(self, path: str) -> bool:
        suffix = Path(path).suffix.casefold()
        return suffix == ".png" if self.png_only else suffix in IMAGE_SUFFIXES

    def pick(self) -> None:
        path, _ = QFileDialog.getOpenFileName(self, "Pick an image", str(Path(self.path).parent) if self.path else "",
                                              "PNG (*.png)" if self.png_only else IMAGE_FILTER)
        if path: self.set_path(path, emit=True)

    def mousePressEvent(self, event) -> None:
        if event.button() == Qt.RightButton:
            self.set_path("", emit=True); return
        self.pick()

    def keyPressEvent(self, event) -> None:
        if event.key() in (Qt.Key_Return, Qt.Key_Enter, Qt.Key_Space): self.pick()
        elif event.key() in (Qt.Key_Delete, Qt.Key_Backspace): self.set_path("", emit=True)
        else: super().keyPressEvent(event)

    def dragEnterEvent(self, event) -> None:
        urls = event.mimeData().urls()
        if urls and urls[0].isLocalFile() and self._accepts(urls[0].toLocalFile()):
            _restyle(self, "drag", True); event.acceptProposedAction()
        else: event.ignore()

    def dragLeaveEvent(self, event) -> None:
        _restyle(self, "drag", False)

    def dropEvent(self, event) -> None:
        _restyle(self, "drag", False)
        self.set_path(event.mimeData().urls()[0].toLocalFile(), emit=True); event.acceptProposedAction()


class _Tiles(QWidget):
    """The picture slots as one even grid: four across when there is room, else three."""

    def __init__(self, slots: list[ImageSlot]):
        super().__init__()
        self.slots, self.columns = slots, 0
        self.grid = QGridLayout(self); self.grid.setContentsMargins(0, 0, 0, 0); self.grid.setSpacing(8)
        self._arrange(3)

    def _arrange(self, columns: int) -> None:
        if columns == self.columns: return
        self.columns = columns
        for i, slot in enumerate(self.slots): self.grid.addWidget(slot, i // columns, i % columns)
        for c in range(4): self.grid.setColumnStretch(c, 1 if c < columns else 0)

    def resizeEvent(self, event) -> None:
        super().resizeEvent(event)
        self._arrange(4 if self.width() >= 440 else 3)


class _Pair(QWidget):
    """Two short fields side by side, one under the other when their words would be cut."""

    def __init__(self, first: QWidget, second: QWidget):
        super().__init__()
        self.row = QBoxLayout(QBoxLayout.TopToBottom, self); self.row.setContentsMargins(0, 0, 0, 0); self.row.setSpacing(8)
        self.row.addWidget(first, 1); self.row.addWidget(second, 1)

    def resizeEvent(self, event) -> None:
        super().resizeEvent(event)
        self.row.setDirection(QBoxLayout.LeftToRight if self.width() >= 320 else QBoxLayout.TopToBottom)


class _Note(QScrollArea):
    """The check's answer: as tall as its words, scrolling only past a few lines (a pack of many items)."""
    MOST = 68

    def __init__(self, label: QLabel):
        super().__init__()
        self.setObjectName("builderScroll"); self.setFrameShape(QFrame.NoFrame); self.setWidgetResizable(True)
        self.setHorizontalScrollBarPolicy(Qt.ScrollBarAlwaysOff); self.setWidget(label); label.setObjectName("builderNoteText")

    def fit(self) -> None:
        label = self.widget()
        self.setFixedHeight(max(20, min(label.heightForWidth(self.viewport().width()), self.MOST)))

    def resizeEvent(self, event) -> None:
        super().resizeEvent(event)
        self.fit()


class _ModelNames(QStyledItemDelegate):
    """The Model box's list says what each alias is; the box itself holds the alias alone, so it is never cut off (the line
    under it says what it is)."""

    def initStyleOption(self, option, index) -> None:  # noqa: N802 (Qt)
        super().initStyleOption(option, index)
        option.text = index.data(Qt.UserRole + 1) or option.text


class CosmeticBuilderPage(QWidget):
    """`executable` gives the game the launcher is set to; `install` installs a pack folder and enables it (the Mods page's way)."""

    def __init__(self, executable: Callable[[], str], install: Callable[[Path], str], work_root: Path):
        super().__init__()
        self.executable, self.install_folder, self.work_root = executable, install, work_root
        self.pack = cb.BuilderPack(name="My Cosmetics", items=[cb.BuilderItem(name="My Shirt")])
        self.current = 0; self.loading = False; self.project_path: Path | None = None
        self.process: QProcess | None = None; self.preview_item = -1
        self.preview_pixmaps: list[QPixmap] = []
        self._build()
        self.check_timer = QTimer(self); self.check_timer.setSingleShot(True); self.check_timer.setInterval(300)
        self.check_timer.timeout.connect(self.run_check)
        self.load_pack_into_form()

    # ---------------------------------------------------------------- layout
    # The page fits the launcher's window at full size (user, 2026-11-29: "cosmetic tools is completly broken with the smaller
    # UI", once only the Controllers page scaled itself): three cards (the pack, the item, the preview) whose insides scroll
    # instead of squashing, and the preview is a third card only when there is room for it; else the item editor and the
    # preview are two tabs, Item and Preview (user: "make the render preview a tab when scaled small").
    LEFT_WIDTH, EDITOR_MIN, PREVIEW_MIN, GAP = 284, 334, 280, 14
    EDITOR_MAX = 600  # a wider window gives the rest to the preview

    def _scroll(self, content: QWidget) -> QScrollArea:
        content.setObjectName("builderScrollBody")
        # sized to the least it needs, so the item list shrinks before anything scrolls; the bar's room is kept either way
        scroll = scroll_area(content, GutterScrollArea)
        scroll.setObjectName("builderScroll"); scroll.setHorizontalScrollBarPolicy(Qt.ScrollBarAlwaysOff)
        scroll.setFocusPolicy(Qt.NoFocus)  # no Tab stop without a ring: the fields in it scroll it
        return scroll

    def _card(self) -> tuple[QFrame, QVBoxLayout]:
        card = QFrame(); card.setObjectName("builderCard")
        layout = QVBoxLayout(card); layout.setContentsMargins(1, 1, 1, 1); layout.setSpacing(0)
        return card, layout

    def _build(self) -> None:
        self.setObjectName("cosmeticBuilderPage")
        outer = QVBoxLayout(self); outer.setContentsMargins(30, 26, 30, 26); outer.setSpacing(self.GAP)
        head = QHBoxLayout(); head.setSpacing(8)
        title = QLabel("COSMETIC BUILDER"); title.setObjectName("builderTitle")
        head.addWidget(title); head.addStretch(1)
        self.file_button = QPushButton("File"); self.file_button.setObjectName("builderFileButton")
        menu = QMenu(self.file_button)
        for text, slot in (("New", self.new_pack), ("Open pack…", self.open_pack), ("Open project…", self.open_project),
                           ("Save project…", self.save_project)):
            menu.addAction(text, slot)
        self.file_button.setMenu(menu); head.addWidget(self.file_button)
        for text, slot in (("Export .sce…", self.export_sce), ("Install && enable", self.install)):
            button = QPushButton(text); button.clicked.connect(slot); head.addWidget(button)
            if text.startswith("Install"): button.setObjectName("primaryButton")
        outer.addLayout(head)
        self.body = QHBoxLayout(); self.body.setSpacing(self.GAP); outer.addLayout(self.body, 1)

        # left: the pack and its items
        left_host = QWidget(); left = QVBoxLayout(left_host); left.setSpacing(8); left.setContentsMargins(13, 11, 3, 13)
        left.addWidget(_label("Pack", "cardHeading"))
        self.pack_name = QLineEdit(); self.pack_id = QLineEdit(); self.pack_id.setPlaceholderText("Made from the name")
        self.pack_version = QLineEdit(); self.pack_author = QLineEdit(); self.pack_tags = QLineEdit(); self.pack_tags.setPlaceholderText("Cosmetics, Shirts")
        self.pack_description = QPlainTextEdit(); self.pack_description.setFixedHeight(54); self.pack_description.setTabChangesFocus(True)
        self.pack_thumb = ImageSlot("Pack picture", "The launcher's picture of the pack (thumb.png), and a one-item pack's in Edit Skater.", png_only=True)
        self.pack_thumb.setSizePolicy(QSizePolicy.Fixed, QSizePolicy.Fixed); self.pack_thumb.setFixedWidth(94)
        names = QVBoxLayout(); names.setSpacing(8)
        names.addWidget(_field("Pack name", self.pack_name)); names.addWidget(_field("Pack ID", self.pack_id))
        top = QHBoxLayout(); top.setSpacing(8); top.addWidget(self.pack_thumb, 0, Qt.AlignBottom); top.addLayout(names, 1); left.addLayout(top)
        who = QHBoxLayout(); who.setSpacing(8)
        who.addWidget(_field("Version", self.pack_version), 2); who.addWidget(_field("Author", self.pack_author), 3); left.addLayout(who)
        left.addWidget(_field("Tags", self.pack_tags)); left.addWidget(_field("Description", self.pack_description))
        left.addWidget(_label("Items", "cardHeading"))
        items = QFrame(); items.setObjectName("builderItemsBox")
        box = QVBoxLayout(items); box.setContentsMargins(1, 1, 1, 1); box.setSpacing(0)
        self.item_list = QListWidget(); self.item_list.setObjectName("builderItems"); self.item_list.setMinimumHeight(76)
        self.item_list.setHorizontalScrollBarPolicy(Qt.ScrollBarAlwaysOff); self.item_list.setResizeMode(QListView.Adjust)
        self.item_list.setUniformItemSizes(True); self.item_list.setTextElideMode(Qt.ElideRight); box.addWidget(self.item_list, 1)
        divider = QFrame(); divider.setObjectName("builderDivider"); divider.setFixedHeight(1); box.addWidget(divider)
        item_buttons = QHBoxLayout(); item_buttons.setSpacing(2); item_buttons.setContentsMargins(3, 3, 3, 3)
        for text, slot in (("Add", self.add_item), ("Duplicate", self.duplicate_item), ("Remove", self.remove_item)):
            button = QPushButton(text); button.setObjectName("builderItemButton"); button.clicked.connect(slot); button.setMinimumWidth(1); item_buttons.addWidget(button, 1)
        button.setProperty("danger", True); self.remove_button = button
        box.addLayout(item_buttons); left.addWidget(items, 1)
        left_card, card = self._card(); left_card.setFixedWidth(self.LEFT_WIDTH)
        self.left_scroll = self._scroll(left_host); card.addWidget(self.left_scroll); self.body.addWidget(left_card)

        # middle: the selected item
        middle_host = QWidget(); middle = QVBoxLayout(middle_host); middle.setSpacing(8); middle.setContentsMargins(13, 11, 3, 13)
        self.item_heading = _label("Item", "cardHeading"); middle.addWidget(self.item_heading)
        self.item_name = QLineEdit()
        self.item_model = QComboBox(); self.item_model.setEditable(True); self.item_model.setInsertPolicy(QComboBox.NoInsert)
        self.model_names = dict(cb.model_choices())
        for alias, text in self.model_names.items():
            self.item_model.addItem(alias, alias)
            for role in (Qt.UserRole + 1, Qt.ToolTipRole):  # the tooltip: the few entries longer than the list is wide
                self.item_model.setItemData(self.item_model.count() - 1, f"{alias}  —  {text}", role)
        self.item_model.setItemDelegate(_ModelNames(self.item_model))
        self.item_model.view().setTextElideMode(Qt.ElideRight); self.item_model.view().setHorizontalScrollBarPolicy(Qt.ScrollBarAlwaysOff)
        self.item_model.view().setMinimumWidth(min(620, self.item_model.view().sizeHintForColumn(0) + 30))
        self.item_model.setToolTip("An alias, the game's model name or its 0x ID (skate3_cosmetics_tool list), or an item's code "
                                   "copied in Edit Skater (Ctrl+C on the item; fills Variant too).")
        self.model_hint = _label("", "fieldHint", wrap=True)
        self.item_category = QComboBox(); self.item_category.setEditable(True)
        self.item_category.setItemDelegate(QStyledItemDelegate(self.item_category))  # main.qss's row height (a box typed in skips it)
        for c in ("", "skateboard", "wheels", "trucks", "shirt", "buttonshirt", "hoodie", "jacket", "sweater", "pants", "shorts", "hat", "shoes", "socks"):
            self.item_category.addItem(c or "(from the model)", c)
        self.item_key = QLineEdit(); self.item_material = QLineEdit()
        self.item_shading = QComboBox()
        for text, value in (("Auto (PBR when it has a map)", ""), ("PBR", "pbr"), ("Game's own shader", "game")): self.item_shading.addItem(text, value)
        self.item_normal = QComboBox(); self.item_normal.addItem("DirectX (green down)", "directx"); self.item_normal.addItem("OpenGL (green up)", "opengl")
        for combo in (self.item_model, self.item_category, self.item_shading, self.item_normal):  # long entries never widen the page
            combo.setSizeAdjustPolicy(QComboBox.AdjustToMinimumContentsLengthWithIcon); combo.setMinimumContentsLength(8)
        middle.addWidget(_field("Name", self.item_name)); middle.addWidget(_field("Model", self.item_model, self.model_hint))
        self.slots: dict[str, ImageSlot] = {}
        for kind in cb.IMAGE_KINDS:
            slot = ImageSlot(cb.IMAGE_LABELS[kind]); slot.changed.connect(lambda path, k=kind: self.image_changed(k, path))
            self.slots[kind] = slot
        self.slots["image"].setProperty("main", True)  # the one picture an item cannot do without
        middle.addWidget(_Tiles(list(self.slots.values())))
        middle.addWidget(_Pair(_field("Category", self.item_category), _field("Normal map", self.item_normal)))
        middle.addWidget(_field("Shading", self.item_shading))
        middle.addWidget(_field("Item ID", self.item_key, _label("Optional: keeps a saved skater's item when you rename it.", "fieldHint", wrap=True)))
        middle.addWidget(_field("Variant", self.item_material, _label("Optional: a 0x variant ID.", "fieldHint", wrap=True)))
        middle.addStretch(1)
        self.editor_card, card = self._card(); self.editor_card.setMinimumWidth(self.EDITOR_MIN)
        self.editor_scroll = self._scroll(middle_host); card.addWidget(self.editor_scroll, 1)
        # the check's answer stays in view under the item, whatever is scrolled
        self.note = QFrame(); self.note.setObjectName("builderNote"); self.note.hide()
        line = QHBoxLayout(self.note); line.setContentsMargins(10, 8, 8, 8); line.setSpacing(8)
        self.check_icon = QLabel(); self.check_icon.setFixedSize(16, 18)
        self.check_label = QLabel(""); self.check_label.setWordWrap(True); self.check_label.setTextFormat(Qt.PlainText)
        self.check_label.setAlignment(Qt.AlignLeft | Qt.AlignTop); self.check_scroll = _Note(self.check_label)
        line.addWidget(self.check_icon, 0, Qt.AlignTop); line.addWidget(self.check_scroll, 1)
        under = QVBoxLayout(); under.setContentsMargins(13, 6, 13, 13); under.addWidget(self.note); card.addLayout(under)
        self.tabs = QTabWidget(); self.tabs.setObjectName("builderTabs"); self.tabs.tabBar().setDrawBase(False); self.tabs.hide()
        self.body.addWidget(self.tabs, 1)  # a narrow page: Item / Preview tabs (_place_preview)
        self.body.addWidget(self.editor_card, 5)

        # right: the game's preview
        self.preview_host, card = self._card(); self.preview_host.setMinimumWidth(self.PREVIEW_MIN)
        right = QVBoxLayout(); right.setSpacing(8); right.setContentsMargins(13, 11, 13, 13); card.addLayout(right)
        self.preview_heading = _label("Preview (rendered by the game)", "cardHeading", wrap=True); right.addWidget(self.preview_heading)
        self.preview = _label("Render a preview to see the item\non the game's skater.", "builderStage", wrap=True)
        self.preview.setAlignment(Qt.AlignCenter); self.preview.setMinimumSize(200, 180)
        self.preview.setSizePolicy(QSizePolicy.Ignored, QSizePolicy.Ignored); self.preview.installEventFilter(self)
        right.addWidget(self.preview, 1)
        self.turn = QSlider(Qt.Horizontal); self.turn.setRange(0, cb.PREVIEW_ANGLES - 1); self.turn.setEnabled(False)
        self.turn.valueChanged.connect(self.show_angle); right.addWidget(self.turn)
        self.render_button = QPushButton("Render preview"); self.render_button.clicked.connect(self.render_preview)
        self.thumbnail_button = QPushButton("Make Edit Skater picture"); self.thumbnail_button.clicked.connect(self.make_thumbnail)
        self.thumbnail_button.setToolTip("The game renders the item worn and cut out on a transparent background, as its own Edit "
                                         "Skater pictures are, into the item's Edit Skater picture slot.")
        right.addWidget(self.render_button); right.addWidget(self.thumbnail_button)
        self.preview_status = StatusLine(); self.preview_status.setObjectName("fieldHint"); right.addWidget(self.preview_status)
        self.preview_beside = None  # where the preview is: None until the first resize, then beside (True) or in a tab (False)
        self._place_preview(True)

        for widget in (self.pack_name, self.pack_id, self.pack_version, self.pack_author, self.pack_tags, self.item_name, self.item_key, self.item_material):
            widget.textEdited.connect(self.form_changed)
        self.pack_description.textChanged.connect(self.form_changed)
        self.item_model.currentTextChanged.connect(self.form_changed)
        self.item_model.currentTextChanged.connect(self.show_model_hint)
        for combo in (self.item_category, self.item_shading, self.item_normal):
            combo.currentIndexChanged.connect(self.form_changed)
        self.item_category.currentTextChanged.connect(self.form_changed)
        self.pack_thumb.changed.connect(self.pack_thumb_changed)
        self.item_list.currentRowChanged.connect(self.select_item)
        self.show_model_hint()

    def show_model_hint(self, *_args) -> None:
        text = self.model_names.get(self._combo_value(self.item_model).casefold(), "")
        self.model_hint.setText(f"{text[:1].upper()}{text[1:]}." if text else ""); self.model_hint.setVisible(bool(text))

    # ---------------------------------------------------------------- form <-> pack
    def _combo_value(self, combo: QComboBox) -> str:
        text = combo.currentText().strip()
        index = combo.findText(text)
        if index >= 0 and combo.itemData(index) is not None: return str(combo.itemData(index))
        return text.split()[0] if text else ""

    def load_pack_into_form(self) -> None:
        self.loading = True
        p = self.pack
        self.pack_name.setText(p.name); self.pack_id.setText(p.id); self.pack_version.setText(p.version); self.pack_author.setText(p.author)
        self.pack_tags.setText(", ".join(p.tags)); self.pack_description.setPlainText(p.description); self.pack_thumb.set_path(p.thumb)
        for field in (self.pack_name, self.pack_id, self.pack_author, self.pack_tags): field.setCursorPosition(0)  # long text from its start
        self.item_list.clear()
        for item in p.items:
            row = QListWidgetItem(item.name or "(unnamed)"); row.setToolTip(row.text()); self.item_list.addItem(row)
        self.loading = False
        self.remove_button.setEnabled(len(p.items) > 1)  # a pack keeps one item
        self.clear_preview()  # it showed an item of the pack before
        self.current = min(self.current, len(p.items) - 1)
        self.item_list.setCurrentRow(max(self.current, 0)); self.select_item(self.item_list.currentRow())
        self.check_timer.start()

    def select_item(self, row: int) -> None:
        if row < 0 or row >= len(self.pack.items): return
        self.current = row; item = self.pack.items[row]; self.loading = True
        self.item_name.setText(item.name)
        index = self.item_model.findData(item.model)
        if index >= 0: self.item_model.setCurrentIndex(index)
        else: self.item_model.setEditText(item.model)
        index = self.item_category.findData(item.category)
        if index >= 0: self.item_category.setCurrentIndex(index)
        else: self.item_category.setEditText(item.category)
        self.item_key.setText(item.key); self.item_material.setText(item.material)
        for field in (self.item_model.lineEdit(), self.item_category.lineEdit(), self.item_name, self.item_key, self.item_material):
            field.setCursorPosition(0)  # a long entry shows from its start in a narrow box
        self.item_shading.setCurrentIndex(max(0, self.item_shading.findData(item.shading)))
        self.item_normal.setCurrentIndex(max(0, self.item_normal.findData(item.normal_format)))
        for kind, slot in self.slots.items(): slot.set_path(item.images.get(kind, ""))
        self.loading = False
        if self.preview_item != row: self.clear_preview()

    def form_changed(self, *_args) -> None:
        if self.loading: return
        p = self.pack
        p.name = self.pack_name.text(); p.id = self.pack_id.text().strip(); p.version = self.pack_version.text()
        p.author = self.pack_author.text(); p.description = self.pack_description.toPlainText()
        p.tags = [t.strip() for t in self.pack_tags.text().split(",") if t.strip()]
        self.pack_id.setPlaceholderText(p.pack_id)
        if 0 <= self.current < len(p.items):
            item = p.items[self.current]
            # an item code pasted from Edit Skater (Ctrl+C, developer mode): "0x<model>:0x<variant>" fills Model and Variant
            if (code := cb.split_item_code(self.item_model.currentText())) is not None:
                self.loading = True
                self.item_model.setEditText(code[0]); self.item_material.setText(code[1])
                self.loading = False
            item.name = self.item_name.text(); item.model = self._combo_value(self.item_model).casefold()
            item.category = self._combo_value(self.item_category); item.key = self.item_key.text().strip()
            item.material = self.item_material.text().strip()
            item.shading = str(self.item_shading.currentData() or ""); item.normal_format = str(self.item_normal.currentData() or "directx")
            if (row := self.item_list.item(self.current)) is not None: row.setText(item.name or "(unnamed)"); row.setToolTip(row.text())
        self.check_timer.start()

    def image_changed(self, kind: str, path: str) -> None:
        if self.loading or not 0 <= self.current < len(self.pack.items): return
        images = self.pack.items[self.current].images
        if path: images[kind] = path
        else: images.pop(kind, None)
        if kind == "image" and path and not self.item_name.text().strip():  # a name from the first image
            self.item_name.setText(Path(path).stem.replace("_", " ").title()); self.form_changed()
        self.check_timer.start()

    def pack_thumb_changed(self, path: str) -> None:
        if not self.loading: self.pack.thumb = path; self.check_timer.start()

    def show_check(self, state: str, text: str) -> None:
        """The note under the item: "ok", "warning" or "error"."""
        name, colour = {"ok": ("check", "#7ccf8b"), "warning": ("warn", "#f2b24c"), "error": ("warn", "#f8837d")}[state]
        self.check_icon.setPixmap(pixmap(name, colour, 16)); _restyle(self.note, "state", state)
        self.check_label.setText(text); self.note.show(); self.check_scroll.fit(); self.check_scroll.verticalScrollBar().setValue(0)

    def run_check(self) -> None:
        try:
            result, notes = cb.check(self.pack)
            # the warnings before the items: a pack of many items must not push them out of sight
            lines = [f"Ready: {len(result.items)} item(s)", *notes, "; ".join(f"{i.name}: {i.shading_label}" for i in result.items)]
            self.show_check("warning" if notes else "ok", "\n".join(lines))
            return True
        except LauncherError as exc:
            self.show_check("error", str(exc))
            return False
        # Anything else (an image that cannot be copied: OneDrive's online-only files, one another program holds, a full or
        # locked temp folder): said on the check line. Before 2026-12-08 it left this timer's slot and PyQt ended the launcher
        # (user: "when selecting the model the launcher always crashes for certain people").
        except Exception as exc:  # noqa: BLE001
            log.exception("Cosmetic Builder: the check could not run")
            self.show_check("error", f"The check could not run: {exc}")
            return False

    # ---------------------------------------------------------------- items
    def add_item(self) -> None:
        self.pack.items.append(cb.BuilderItem(name=f"Item {len(self.pack.items) + 1}")); self.current = len(self.pack.items) - 1
        self.load_pack_into_form()

    def duplicate_item(self) -> None:
        if not 0 <= self.current < len(self.pack.items): return
        source = self.pack.items[self.current]
        copy = cb.BuilderItem(**{**source.__dict__, "images": dict(source.images), "name": f"{source.name} copy", "key": ""})
        self.pack.items.insert(self.current + 1, copy); self.current += 1; self.load_pack_into_form()

    def remove_item(self) -> None:
        if len(self.pack.items) <= 1 or not 0 <= self.current < len(self.pack.items): return
        del self.pack.items[self.current]; self.current = max(0, self.current - 1); self.load_pack_into_form()

    # ---------------------------------------------------------------- files
    def new_pack(self) -> None:
        self.pack = cb.BuilderPack(name="My Cosmetics", items=[cb.BuilderItem(name="My Shirt")]); self.current = 0; self.project_path = None
        self.load_pack_into_form()

    def open_pack(self) -> None:
        path, _ = QFileDialog.getOpenFileName(self, "Open a cosmetics pack", "", "Cosmetics packs (*.sce *.zip info.json)")
        if not path: return
        source = Path(path).parent if Path(path).name.casefold() == "info.json" else Path(path)
        try: self.pack = cb.open_pack(source, self.work_root / "opened")
        except (LauncherError, OSError, ValueError) as exc: QMessageBox.warning(self, "Open pack", str(exc)); return
        self.current = 0; self.project_path = None; self.load_pack_into_form()

    def open_project(self) -> None:
        path, _ = QFileDialog.getOpenFileName(self, "Open a builder project", "", f"Cosmetic Builder projects (*{cb.PROJECT_SUFFIX})")
        if not path: return
        try: self.pack = cb.load_project(Path(path))
        except (OSError, ValueError, TypeError) as exc: QMessageBox.warning(self, "Open project", str(exc)); return
        self.current = 0; self.project_path = Path(path); self.load_pack_into_form()

    def save_project(self) -> None:
        start = str(self.project_path or Path.home() / f"{self.pack.pack_id}{cb.PROJECT_SUFFIX}")
        path, _ = QFileDialog.getSaveFileName(self, "Save the builder project", start, f"Cosmetic Builder projects (*{cb.PROJECT_SUFFIX})")
        if not path: return
        if not path.endswith(cb.PROJECT_SUFFIX): path += cb.PROJECT_SUFFIX
        try: cb.save_project(self.pack, Path(path)); self.project_path = Path(path)
        except OSError as exc: QMessageBox.warning(self, "Save project", str(exc))

    def export_sce(self) -> None:
        if not self.run_check(): QMessageBox.warning(self, "Export .sce", self.check_label.text()); return
        path, _ = QFileDialog.getSaveFileName(self, "Export the pack", str(Path.home() / f"{self.pack.pack_id}.sce"), "SCE packs (*.sce)")
        if not path: return
        try: cb.export_sce(self.pack, Path(path)); self.preview_status.setText(f"Exported {Path(path).name}."); self.show_preview_tab()
        except (LauncherError, OSError) as exc: QMessageBox.warning(self, "Export .sce", str(exc))

    def install(self) -> None:
        if not self.run_check(): QMessageBox.warning(self, "Install", self.check_label.text()); return
        scratch: Path | None = None
        try:
            self.work_root.mkdir(parents=True, exist_ok=True)
            scratch = Path(tempfile.mkdtemp(prefix="sce-builder-", dir=self.work_root))
            folder = cb.stage(self.pack, scratch / self.pack.pack_id)
            message = self.install_folder(folder)
            self.preview_status.setText(message); self.show_preview_tab()
        except (LauncherError, OSError) as exc: QMessageBox.warning(self, "Install", str(exc))
        except Exception as exc:  # noqa: BLE001 (the mods page's refresh after the install, say)
            log.exception("Cosmetic Builder: install"); QMessageBox.warning(self, "Install", f"The pack could not be installed: {exc}")
        finally:
            if scratch is not None: shutil.rmtree(scratch, ignore_errors=True)

    # ---------------------------------------------------------------- preview
    def clear_preview(self) -> None:
        if self.preview_pixmaps and self.process is None: self.preview_status.setText("")  # "8 views…" goes with its pictures
        self.preview_pixmaps = []; self.preview_item = -1; self.turn.setEnabled(False)
        self.preview.setPixmap(QPixmap()); self.preview.setText("Render a preview to see the item\non the game's skater.")

    def _run_game(self, make: Callable[..., cb.PreviewRun], message: str, finished: Callable[[cb.PreviewRun, int, int], None]) -> None:
        """One hidden game run at a time (the preview or the picture) for the selected item; `finished(run, item, exit code)`."""
        if self.process is not None: return
        if not self.run_check(): self.preview_status.setText(self.check_label.text()); return
        if not chosen(self.executable()): self.preview_status.setText(NO_GAME); return
        try: run = make(self.pack, Path(self.executable() or ""), self.current, self.work_root)
        except (LauncherError, OSError) as exc: self.preview_status.setText(str(exc)); return
        item = self.current
        self.process = QProcess(self)
        for button in (self.render_button, self.thumbnail_button): button.setEnabled(False)
        self.preview_status.setText(message)
        start_hidden_game(self.process, run, lambda code: self._game_finished(run, item, code, finished), self.preview_status)

    def _game_finished(self, run: cb.PreviewRun, item: int, code: int, finished: Callable[[cb.PreviewRun, int, int], None]) -> None:
        self.process = None
        for button in (self.render_button, self.thumbnail_button): button.setEnabled(True)
        try: finished(run, item, code)
        finally: shutil.rmtree(run.work / "cosmetics", ignore_errors=True); shutil.rmtree(run.work / "profile", ignore_errors=True)

    @staticmethod
    def _run_failure(run: cb.PreviewRun, code: int) -> str:
        log = run.out / "preview.log"
        return log.read_text(encoding="utf-8", errors="replace").strip()[-400:] if log.is_file() else f"the game exited with code {code}"

    def render_preview(self) -> None:
        self._run_game(cb.preview_run, "The game is rendering the preview (it runs hidden)…", self._preview_finished)

    def make_thumbnail(self) -> None:
        """The game makes the item's Edit Skater picture (the item worn, cut out on a transparent background, as the game's own
        pictures are): it fills the item's Edit Skater picture slot (and the pack picture when that is empty)."""
        self._run_game(cb.thumbnail_run, "The game is making the Edit Skater picture (it runs hidden)…", self._thumbnail_finished)

    def _thumbnail_finished(self, run: cb.PreviewRun, item: int, code: int) -> None:
        made = cb.thumbnail_image(run)
        if made is None or not 0 <= item < len(self.pack.items):
            self.preview_status.setText(f"No picture: {self._run_failure(run, code)}"); return
        keep = self.work_root / "thumbnails" / f"{self.pack.pack_id}-{self.pack.items[item].stem(item)}-{run.work.name[-6:]}.png"
        try: keep.parent.mkdir(parents=True, exist_ok=True); shutil.copy2(made, keep)
        except OSError as exc: self.preview_status.setText(f"The picture could not be kept: {exc}"); return
        self.pack.items[item].images["thumbnail"] = str(keep)
        filled_pack = not self.pack.thumb
        if filled_pack: self.pack.thumb = str(keep)
        if item == self.current: self.slots["thumbnail"].set_path(str(keep))
        if filled_pack: self.pack_thumb.set_path(str(keep))
        self.check_timer.start()
        self.preview_status.setText("Edit Skater picture made by the game" + (" (also the pack picture)." if filled_pack else "."))

    def _preview_finished(self, run: cb.PreviewRun, item: int, code: int) -> None:
        self.preview_item = item
        images = cb.preview_images(run)
        # Edit Skater frames the skater right of the middle (its menus are on the left): that part of the frame
        self.preview_pixmaps = [self._framed(QPixmap(str(p))) for p in images]
        if self.preview_pixmaps:
            self.turn.setRange(0, len(self.preview_pixmaps) - 1); self.turn.setEnabled(True); self.turn.setValue(0)
            self.show_preview_tab(); self.show_angle(0)
            self.preview_status.setText(f"{len(images)} views from the game. Drag the slider to turn the skater.")
        else:
            self.preview_status.setText(f"No preview: {self._run_failure(run, code)}")

    @staticmethod
    def _framed(pixmap: QPixmap) -> QPixmap:
        w, h = pixmap.width(), pixmap.height()
        return pixmap.copy(QRect(int(w * .25), 0, int(w * .70), h)) if w > h else pixmap

    def show_angle(self, index: int) -> None:
        if 0 <= index < len(self.preview_pixmaps):
            self.preview.setPixmap(_fitted(self.preview_pixmaps[index], self.preview.contentsRect().size(), self.devicePixelRatioF()))

    def _place_preview(self, beside: bool) -> None:
        """The item editor and the preview side by side (a wide page), or as the Item and Preview tabs (a narrow one)."""
        if beside == self.preview_beside: return
        self.preview_beside = beside
        self.item_heading.setVisible(beside); self.preview_heading.setVisible(beside)  # the tabs already say Item and Preview
        self.editor_card.setMaximumWidth(self.EDITOR_MAX if beside else 16777215)
        if beside:
            while self.tabs.count(): self.tabs.removeTab(0)  # the pages stay; they go back into the row
            self.tabs.hide()
            self.body.addWidget(self.editor_card, 5); self.body.addWidget(self.preview_host, 4)
            self.editor_card.show(); self.preview_host.show()
        else:
            self.body.removeWidget(self.editor_card); self.body.removeWidget(self.preview_host)
            self.tabs.addTab(self.editor_card, "Item"); self.tabs.addTab(self.preview_host, "Preview")
            self.tabs.show()

    def show_preview_tab(self) -> None:
        """A narrow page: bring the Preview tab to the front (a render, an export or an install said something there)."""
        if not self.preview_beside: self.tabs.setCurrentWidget(self.preview_host)

    def resizeEvent(self, event) -> None:
        super().resizeEvent(event)
        m = self.layout().contentsMargins()
        room = self.width() - m.left() - m.right()
        self._place_preview(room >= self.LEFT_WIDTH + self.EDITOR_MIN + self.PREVIEW_MIN + 2 * self.GAP)

    def eventFilter(self, watched, event) -> bool:  # noqa: N802 (Qt): the preview follows its stage's size
        if watched is self.preview and event.type() == QEvent.Resize: self.show_angle(self.turn.value())
        return super().eventFilter(watched, event)
