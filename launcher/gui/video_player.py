"""Plays a video inside the launcher: Qt's player (in the exe) on Windows' own Media Foundation, so there is no codec to install. The frames
are painted into the page: the launcher's window is a see-through one, where a video window of its own stays black."""
from __future__ import annotations

import os
from pathlib import Path

from PyQt5 import sip
from PyQt5.QtCore import QRectF, Qt, QUrl, pyqtSignal
from PyQt5.QtGui import QColor, QDesktopServices, QKeySequence, QMouseEvent, QPainter
from PyQt5.QtMultimedia import QMediaContent, QMediaPlayer
from PyQt5.QtMultimediaWidgets import QGraphicsVideoItem
from PyQt5.QtWidgets import QApplication, QGraphicsScene, QGraphicsView, QHBoxLayout, QLabel, QPushButton, QShortcut, QSizePolicy, QSlider, QStyle, QStyleOptionGraphicsItem, QVBoxLayout, QWidget

# read by Qt when the first player is made; its other one, DirectShow, reads no .mp4
os.environ.setdefault("QT_MULTIMEDIA_PREFERRED_PLUGINS", "windowsmediafoundation")


class _Picture(QGraphicsView):
    """The video, as large as it fits, over a text that shows while there is none. Qt draws the frames: Python code called from the player's
    own threads can hang the launcher."""
    def __init__(self) -> None:
        super().__init__()
        self.setScene(QGraphicsScene(self)); self.setFrameShape(QGraphicsView.NoFrame); self.setStyleSheet("border: 0; background: #000000;")
        self.setHorizontalScrollBarPolicy(Qt.ScrollBarAlwaysOff); self.setVerticalScrollBarPolicy(Qt.ScrollBarAlwaysOff)
        self.setFocusPolicy(Qt.NoFocus); self.setMinimumSize(160, 90); self.setRenderHint(QPainter.SmoothPixmapTransform)
        self.setViewportUpdateMode(QGraphicsView.FullViewportUpdate)
        self.text = self.scene().addSimpleText(""); self.text.setBrush(QColor(166, 176, 182))
        self.video = QGraphicsVideoItem(); self.scene().addItem(self.video)

    def say(self, text: str) -> None:
        self.text.setFont(self.font()); self.text.setText(text); self._place()

    def resizeEvent(self, event) -> None:  # noqa: N802 (Qt)
        super().resizeEvent(event); self._place()

    def _place(self) -> None:
        area = QRectF(self.viewport().rect()); self.setSceneRect(area); self.video.setSize(area.size())
        words = self.text.boundingRect(); self.text.setPos(area.center() - words.center())

    def drawForeground(self, painter: QPainter, _rect: QRectF) -> None:  # noqa: N802 (Qt)
        """Media Foundation hands the frames out in video range, 16 for black to 235 for white: washed out as they are. Each becomes
        (it - 19) + it x 36 / 219: within a level or two of the video's own, in modes Qt is quick at."""
        if self.video.nativeSize().isEmpty(): return
        shown = self.video.boundingRect()
        for mode, level in ((QPainter.RasterOp_NotDestination, 255), (QPainter.CompositionMode_Plus, 19), (QPainter.RasterOp_NotDestination, 255)):
            painter.setCompositionMode(mode); painter.fillRect(shown, QColor(level, level, level))  # (inverted, + 19, inverted back: - 19)
        painter.setCompositionMode(QPainter.CompositionMode_Plus); painter.setOpacity(36 / 219)
        self.video.paint(painter, QStyleOptionGraphicsItem(), None)


class _Bar(QSlider):
    """A slider that goes where it is clicked."""
    def mousePressEvent(self, event: QMouseEvent) -> None:  # noqa: N802 (Qt)
        self.setValue(QStyle.sliderValueFromPosition(self.minimum(), self.maximum(), event.x(), self.width()))
        super().mousePressEvent(event)  # (the handle is under the mouse now: held)


def clock(ms: int) -> str:
    return f"{ms // 60000}:{ms // 1000 % 60:02}"


class VideoPlayer(QWidget):
    """Back, the video, and Pause / its bar / the volume under it. `closed` when the player goes back."""
    closed = pyqtSignal()

    def __init__(self) -> None:
        super().__init__()
        self.player: QMediaPlayer | None = None; self.path = Path()
        layout = QVBoxLayout(self); layout.setContentsMargins(30, 26, 30, 26); layout.setSpacing(12)
        self.back_button = QPushButton("Back"); self.back_button.clicked.connect(self.close_video)
        self.name = QLabel(); self.name.setSizePolicy(QSizePolicy.Ignored, QSizePolicy.Preferred); self.name.setStyleSheet("font-size: 16px; font-weight: 700;")
        self.outside_button = QPushButton("Open in Player"); self.outside_button.setToolTip("Plays it in your PC's own video player.")
        self.outside_button.clicked.connect(self.open_outside)
        top = QHBoxLayout(); top.setSpacing(12); top.addWidget(self.back_button); top.addWidget(self.name, 1); top.addWidget(self.outside_button)
        self.picture = _Picture()
        self.pause_button = QPushButton("Pause"); self.pause_button.setMinimumWidth(80); self.pause_button.clicked.connect(self.play_or_pause)
        self.bar = _Bar(Qt.Horizontal); self.bar.setAccessibleName("Position"); self.bar.setSingleStep(5000); self.bar.setPageStep(10000)
        self.bar.valueChanged.connect(lambda ms: self.player is not None and self.player.setPosition(ms))
        self.time = QLabel(); self.time.setObjectName("settingDescription")
        self.volume = _Bar(Qt.Horizontal); self.volume.setAccessibleName("Volume"); self.volume.setToolTip("Volume"); self.volume.setRange(0, 100)
        self.volume.setValue(100); self.volume.setFixedWidth(90)
        self.volume.valueChanged.connect(lambda percent: self.player is not None and self.player.setVolume(percent))
        controls = QHBoxLayout(); controls.setSpacing(12)
        controls.addWidget(self.pause_button); controls.addWidget(self.bar, 1); controls.addWidget(self.time)
        controls.addWidget(QLabel("Volume")); controls.addWidget(self.volume)
        layout.addLayout(top); layout.addWidget(self.picture, 1); layout.addLayout(controls)
        for key, does in ((Qt.Key_Escape, self.close_video), (Qt.Key_Space, self.play_or_pause)):
            QShortcut(QKeySequence(key), self, does, context=Qt.WidgetWithChildrenShortcut)
        QApplication.instance().aboutToQuit.connect(self._let_go)  # (a player still open while Python shuts down can crash)

    def open(self, path: Path, name: str) -> None:
        self._let_go()
        self.path = path; self.name.setText(name); self.name.setToolTip(str(path)); self.picture.say("Loading…")
        self.player = player = QMediaPlayer(self); player.setVideoOutput(self.picture.video); player.setVolume(self.volume.value())
        player.positionChanged.connect(self._moved); player.durationChanged.connect(self._moved)
        player.stateChanged.connect(lambda state: self.pause_button.setText("Pause" if state == QMediaPlayer.PlayingState else "Play"))
        player.error.connect(lambda _: self.picture.say("The launcher cannot play this video. Open in Player tries your PC's own video player."))
        self._moved(); self.pause_button.setFocus()
        player.setMedia(QMediaContent(QUrl.fromLocalFile(str(path)))); player.play()

    def play_or_pause(self) -> None:
        if self.player is None: return
        if self.player.state() == QMediaPlayer.PlayingState: self.player.pause()
        else: self.player.play()

    def _moved(self, _ms: int = 0) -> None:
        """The bar and the time follow the video."""
        length = max(0, self.player.duration()); at = min(max(0, self.player.position()), length)  # (any number until the video is loaded)
        self.time.setText(f"{clock(at)} / {clock(length)}")
        if self.bar.isSliderDown(): return
        self.bar.blockSignals(True); self.bar.setRange(0, length); self.bar.setValue(at); self.bar.blockSignals(False)

    def open_outside(self) -> None:
        if self.player is not None: self.player.pause()
        if not QDesktopServices.openUrl(QUrl.fromLocalFile(str(self.path))): self.picture.say(f"Windows could not open {self.path}.")

    def close_video(self) -> None:
        self._let_go(); self.picture.say(""); self.closed.emit()

    def _let_go(self) -> None:
        """Deletes the player at once: only that frees the file, to be renamed or deleted."""
        if self.player is None: return
        player, self.player = self.player, None
        player.disconnect(); player.stop(); sip.delete(player)

    def hideEvent(self, event) -> None:  # noqa: N802 (Qt)
        """Another page, or the game started: no sound from a video nobody sees."""
        if self.player is not None: self.player.pause()
        super().hideEvent(event)
