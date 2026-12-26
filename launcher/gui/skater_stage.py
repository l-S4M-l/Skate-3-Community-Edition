"""The start page's stage: the player's own skater, riding (backend/skater_clip.py films him with the game, out of sight). He stays in his
place and the ground rolls by under him as fast as he went. Nobody stands on it until he has been filmed once."""
from __future__ import annotations

import logging
import math
import queue
import random
import shutil
import subprocess
import threading
import time
from pathlib import Path
from typing import Callable

from PyQt5.QtCore import QEvent, QLineF, QPointF, QProcess, QRect, QRectF, QRunnable, QSize, Qt, QThreadPool, QTimer, pyqtSignal
from PyQt5.QtGui import (QColor, QImage, QImageWriter, QMatrix4x4, QOffscreenSurface, QOpenGLBuffer, QOpenGLContext, QOpenGLFramebufferObject,
                         QOpenGLFramebufferObjectFormat, QOpenGLShader, QOpenGLShaderProgram, QOpenGLTexture, QOpenGLVersionProfile, QPainter,
                         QPainterPath, QPen, QPixmap, QSurfaceFormat)
from PyQt5.QtWidgets import QWidget

from backend import skater_clip as clip
from backend.errors import LauncherError

log = logging.getLogger("launcher.skater")
PICTURE = QSize(2000, 500)     # one frame: 5 metres on either side of him, for the board he drops (each is cut to what is in it)
HIGH, LOW = 2.55, -0.15        # what it shows, in metres over the ground
VERTEX = """#version 120
attribute vec3 position; attribute vec2 uv;
uniform mat4 view; uniform float above; varying vec3 at; varying vec2 t;
void main() {
  at = position; t = uv; vec3 p = position;
  p.y += above * p.z * clamp((abs(p.x) - 0.4) * 2.0, 0.0, 1.0);  // the board he left behind lies farther off than he runs: on the ground's line all the same
  gl_Position = view * vec4(p, 1.0);
}"""
# The game's character light as its Blender export rebuilds it (tools/blender/demo_blend/assemble_demo.py): a sun and the sky's
# ambient on the clothes' colour, through the game's tone curve. The sun stands on the viewer's side here.
FRAGMENT = """#version 120
uniform sampler2D picture; uniform float cutoff; varying vec3 at; varying vec2 t;
void main() {
  vec4 c = texture2D(picture, t);
  if (c.a < cutoff) discard;
  vec3 m = normalize(cross(dFdx(at), dFdy(at)));  // each triangle's own: they are 2 or 3 pixels big
  float sun = max(dot(m, normalize(vec3(0.45, 0.62, 0.64))), 0.0);
  vec3 light = sun * vec3(1.0, 0.95, 0.9) + vec3(0.34 + 0.20 * m.y + 0.12 * m.z);
  vec3 lit = min(pow(c.rgb, vec3(2.2)) * light * 3.0, 1.0);
  gl_FragColor = vec4(sqrt(2.0 * lit - lit * lit), 1.0);
}"""


class Studio:
    """Draws the exported skater, frame by frame, on a clear background (OpenGL 2.1, off the screen). On the GUI thread."""

    def __init__(self, skater: clip.Skater):
        form = QSurfaceFormat(); form.setVersion(2, 1); form.setDepthBufferSize(24)
        self.surface = QOffscreenSurface(); self.surface.setFormat(form); self.surface.create()
        self.context = QOpenGLContext(); self.context.setFormat(form)
        if not self.context.create() or not self.context.makeCurrent(self.surface):
            raise LauncherError("no OpenGL here")
        profile = QOpenGLVersionProfile(); profile.setVersion(2, 1)
        self.gl = self.context.versionFunctions(profile)
        if self.gl is None or not self.gl.initializeOpenGLFunctions():
            raise LauncherError("no OpenGL 2.1 here")
        self.program = QOpenGLShaderProgram()
        for kind, text in ((QOpenGLShader.Vertex, VERTEX), (QOpenGLShader.Fragment, FRAGMENT)):
            if not self.program.addShaderFromSourceCode(kind, text): raise LauncherError(self.program.log())
        for place, name in enumerate(("position", "uv")): self.program.bindAttributeLocation(name, place)
        if not self.program.link(): raise LauncherError(self.program.log())
        target = QOpenGLFramebufferObjectFormat(); target.setSamples(8); target.setAttachment(QOpenGLFramebufferObject.CombinedDepthStencil)
        self.target = QOpenGLFramebufferObject(PICTURE, target)
        self.positions, self.uvs = (self._buffer(QOpenGLBuffer.VertexBuffer) for _ in range(2))
        self.uvs.bind(); self.uvs.allocate(skater.uvs.tobytes(), len(skater.uvs) * 4)
        self.parts = []
        for part in skater.parts:
            corners = self._buffer(QOpenGLBuffer.IndexBuffer); corners.bind(); corners.allocate(part.corners.tobytes(), len(part.corners) * 4)
            image = QImage(str(part.texture)) if part.texture else QImage()
            if image.isNull(): image = QImage(4, 4, QImage.Format_RGBA8888); image.fill(QColor(150, 146, 140))
            texture = QOpenGLTexture(image.convertToFormat(QImage.Format_RGBA8888).mirrored())
            texture.setMinMagFilters(QOpenGLTexture.LinearMipMapLinear, QOpenGLTexture.Linear); texture.setWrapMode(QOpenGLTexture.Repeat)
            self.parts.append((corners, texture, part.cutoff, len(part.corners)))

    @staticmethod
    def _buffer(kind: int) -> QOpenGLBuffer:
        buffer = QOpenGLBuffer(kind); buffer.create(); return buffer

    @staticmethod
    def box(positions) -> QRect:
        """The part of the picture he is in, from his points (a tenth more: what is nearer is drawn bigger)."""
        metre, across, up = PICTURE.height() / (HIGH - LOW) * 1.1, positions[0::3], positions[1::3]; x, y, middle = PICTURE.width() / 2, PICTURE.height() / 2, (HIGH + LOW) / 2
        spot = QRectF(QPointF(x + min(across) * metre, y - (max(up) - middle) * metre), QPointF(x + max(across) * metre, y - (min(up) - middle) * metre))
        return spot.toAlignedRect().adjusted(-3, -3, 3, 3).intersected(QRect(0, 0, PICTURE.width(), PICTURE.height()))

    def draw(self, positions) -> QImage:
        gl = self.gl
        self.context.makeCurrent(self.surface); self.target.bind()
        gl.glViewport(0, 0, PICTURE.width(), PICTURE.height())
        gl.glClearColor(0.0, 0.0, 0.0, 0.0); gl.glClear(gl.GL_COLOR_BUFFER_BIT | gl.GL_DEPTH_BUFFER_BIT)
        gl.glEnable(gl.GL_DEPTH_TEST); gl.glDisable(gl.GL_CULL_FACE); gl.glDisable(gl.GL_BLEND)
        # a long lens from the side: a little depth, straight ground
        view = QMatrix4x4(); middle, away = (HIGH + LOW) / 2, 9.0
        view.perspective(2 * 57.29578 * math.atan((HIGH - LOW) / 2 / away), PICTURE.width() / PICTURE.height(), 1.0, 30.0)
        view.translate(0.0, -middle, -away)
        self.program.bind(); self.program.setUniformValue("view", view); self.program.setUniformValue("above", float(middle / away)); self.program.setUniformValue("picture", 0)
        for place, buffer, data, size in ((0, self.positions, positions, 3), (1, self.uvs, None, 2)):
            buffer.bind()
            if data is not None: buffer.allocate(data.tobytes(), len(data) * 4)
            self.program.enableAttributeArray(place); self.program.setAttributeBuffer(place, gl.GL_FLOAT, 0, size)
        for corners, texture, cutoff, count in self.parts:
            texture.bind(0); corners.bind(); self.program.setUniformValue("cutoff", float(cutoff))
            gl.glDrawElements(gl.GL_TRIANGLES, count, gl.GL_UNSIGNED_INT, None)
        self.program.release(); self.target.release()
        return self.target.toImage()

    def close(self) -> None:
        self.context.makeCurrent(self.surface)
        for corners, texture, _, _ in self.parts: texture.destroy(); corners.destroy()
        self.parts = []; self.target = None
        self.context.doneCurrent()


class _Write(QRunnable):
    """One picture to its file, off the GUI thread (30 ms each); one that fails is named in `failed`."""

    def __init__(self, picture: QImage, path: Path, failed: list[str]):
        super().__init__(); self.picture, self.path, self.failed = picture, path, failed

    def run(self) -> None:
        writer = QImageWriter(str(self.path)); writer.setQuality(86)
        if not writer.write(self.picture): self.failed.append(self.path.name)


class Film(QWidget):
    """Films the skater again when his look changed: the game's two hidden runs, then a picture of every frame. Never while the game runs."""
    ready = pyqtSignal(); note = pyqtSignal(str); _worked = pyqtSignal(object)

    def __init__(self, parent: QWidget, executable: Callable[[], str], folder: Path, busy: Callable[[], bool]):
        super().__init__(parent); self.hide()
        self.executable, self.folder, self.busy = executable, folder, busy
        self.process: QProcess | None = None; self.step = ""; self.key = ""; self.failed = ""; self.output = b""
        self.studio: Studio | None = None; self.waiting: queue.Queue = queue.Queue(24); self.writers = QThreadPool(self); self.writers.setMaxThreadCount(3); self.unwritten: list[str] = []; self.goofy = True; self.stopping = threading.Event()
        self.lines: list[int] = []; self.travel: list[list[float]] = []; self.places: list[list[list[int]]] = []
        self.timeout = QTimer(self); self.timeout.setSingleShot(True); self.timeout.timeout.connect(lambda: self._fail("the game took too long"))
        self.draw_timer = QTimer(self); self.draw_timer.setInterval(5); self.draw_timer.timeout.connect(self._draw_next)
        self._worked.connect(self._read)

    @property
    def work(self) -> Path: return self.folder / "work"

    @property
    def new(self) -> Path: return self.folder / "new"  # the pictures being made: the last ones play until they are all there

    def check(self) -> None:
        """Films when the kept pictures are not of the skater as he is now; one that failed is not tried again until something changes."""
        executable = self.executable()
        if self.step or self.busy() or not executable or not Path(executable).is_file(): return
        key = clip.look_key(Path(executable)); last = clip.kept(self.folder)
        if key == self.failed or (last and last.key == key): return
        self.key = key; self.stopping = threading.Event()
        shutil.rmtree(self.work, ignore_errors=True)
        self.note.emit("Filming your skater"); self._run("record", clip.record_run(Path(executable), self.work, self.goofy))

    def stop(self) -> None:
        """The game is about to start, or the launcher closes: the hidden run ends at once and is made again another time."""
        self.stopping.set(); self.timeout.stop(); self.draw_timer.stop(); self.writers.waitForDone()
        if self.process is not None: self._kill()
        if self.studio is not None: self.studio.close(); self.studio = None
        self.step = ""; self.note.emit("")

    def _run(self, step: str, run: clip.FilmRun) -> None:
        self.step = step; self.output = b""
        process = self.process = QProcess(self); process.setProcessChannelMode(QProcess.MergedChannels); process.setWorkingDirectory(str(run.cwd))
        process.readyReadStandardOutput.connect(self._heard)
        process.finished.connect(lambda code, _status, p=process: self._ended(p, code))
        process.errorOccurred.connect(lambda error, p=process: self._fail("skate 3.exe could not be started") if error == QProcess.FailedToStart and p is self.process else None)
        self.timeout.start(clip.TIMEOUT_MS); process.start(run.command[0], run.command[1:])

    def _kill(self) -> None:
        process, self.process = self.process, None
        if process is None or process.state() == QProcess.NotRunning: return
        # with what it started (the recording's second process, Blender)
        subprocess.run(["taskkill", "/PID", str(process.processId()), "/T", "/F"], capture_output=True, creationflags=getattr(subprocess, "CREATE_NO_WINDOW", 0))
        process.waitForFinished(2000)

    def _heard(self) -> None:
        if self.process is None: return
        self.output += bytes(self.process.readAllStandardOutput())
        *lines, self.output = self.output.split(b"\n")
        for line in (x.decode("utf-8", "replace").strip() for x in lines):
            if (stands := clip.goofy(line)) is not None and stands != self.goofy:
                self.goofy = stands
                if self.step == "record":  # his lines the other way round, from the start
                    self._kill(); self._run("record", clip.record_run(Path(self.executable()), self.work, stands)); return
            if self.step == "export" and clip.export_written(line): self._kill(); self._load(); return

    def _ended(self, process: QProcess, code: int) -> None:
        if process is not self.process: return
        self._heard()
        if self.process is None: return
        self.process = None
        if self.step == "record" and (self.work / "line.s3demo").is_file(): self._run("export", clip.export_run(Path(self.executable()), self.work))
        elif self.step == "export" and (self.work / "export" / "scene.json").is_file(): self._load()
        else: self._fail(f"the game ended with code {code} ({self.step})")

    def _load(self) -> None:
        self.timeout.stop(); self.step = "draw"; stopping, export = self.stopping, self.work / "export"
        waiting = self.waiting = queue.Queue(24); goofy = self.goofy  # seen from the side he faces
        def work() -> None:
            try:
                skater = clip.read_export(export)
                self._worked.emit((stopping, skater, None))
                for made in clip.clips(skater.frames, goofy):
                    for i, frame in enumerate(made.frames):
                        while True:  # the GUI thread draws them (_draw_next); a few wait at most
                            if stopping.is_set(): return
                            try: waiting.put((made, i, frame), timeout=.5); break
                            except queue.Full: pass
                waiting.put(None)
            except Exception as error:  # noqa: BLE001 (a broken export only means no skater)
                self._worked.emit((stopping, None, error))
        threading.Thread(target=work, name="skater-frames", daemon=True).start()

    def _read(self, result: tuple) -> None:
        stopping, skater, error = result
        if stopping is not self.stopping or stopping.is_set(): return
        if error is not None: self._fail(str(error)); return
        try: self.studio = Studio(skater)
        except LauncherError as problem: self._fail(str(problem)); return
        self.lines, self.travel, self.places, self.unwritten = [], [], [], []
        shutil.rmtree(self.new, ignore_errors=True); self.new.mkdir(parents=True)
        self.draw_timer.start()

    def _draw_next(self) -> None:
        if self.studio is None or self.writers.activeThreadCount() == self.writers.maxThreadCount(): return  # (the writers catch up)
        try: made = self.waiting.get_nowait()
        except queue.Empty: return
        if made is not None:
            seen, i, frame = made
            if i == 0: self.lines.append(seen.line); self.travel.append(seen.travel); self.places.append([])
            box = Studio.box(frame); self.places[-1].append([box.x(), box.y()])
            self.writers.start(_Write(self.studio.draw(frame).copy(box), clip.picture(self.new, len(self.lines) - 1, i), self.unwritten))
            return
        self.writers.waitForDone()
        if self.unwritten: self._fail(f"{self.unwritten[0]} could not be written"); return
        if not any(line != clip.PUSHING for line in self.lines): self._fail("no trick was landed"); return
        self.draw_timer.stop(); self.studio.close(); self.studio = None
        clip.keep(self.new, clip.Reel(self.key, self.goofy, self.lines, self.travel, self.places))
        for old in [*self.folder.glob("*.png"), *self.folder.glob("*.webp"), *self.folder.glob("clip.json")]: old.unlink(missing_ok=True)
        for made in sorted(self.new.iterdir(), reverse=True): made.replace(self.folder / made.name)  # (clip.json last)
        shutil.rmtree(self.new, ignore_errors=True); shutil.rmtree(self.work, ignore_errors=True)
        self.step = ""; self.note.emit(""); log.info("The start page's skater: %d lines, %d pictures", len(self.lines), sum(map(len, self.travel))); self.ready.emit()

    def _fail(self, why: str) -> None:
        log.warning("The start page's skater was not filmed: %s", why)
        self.failed = self.key; self.stop()


class SkaterStage(QWidget):
    """The whole of its parent, behind what else is on it: the skater in his place and the ground rolling by. Every clip begins and ends in
    one riding pose, so any follows any (_next). While another window is in front he finishes his line and waits."""
    PLACE = .74                 # where he is across the stage
    GROUND = 26                 # the ground's height
    JOINT = 1.6                 # metres between two joints in it
    ROLL_OUT = 1.5              # seconds in which most of the speed he has over the next clip's is gone
    FAST, APART = 6.5, 3        # metres a second he goes on with; lines at least from one speed glitch to the next

    def __init__(self, parent: QWidget | None = None):
        super().__init__(parent)
        self.setObjectName("skaterStage"); self.setAttribute(Qt.WA_TransparentForMouseEvents, True)
        if parent: parent.installEventFilter(self)
        self.reel: clip.Reel | None = None; self.to_come: list[int] = []; self.now = -1; self.at = 0; self.picture = QPixmap(); self.caption = ""
        self.speed = 0.0; self.over = 0.0; self.rolled = 0.0; self.began = self.drawn = 0.0; self.last = -1; self.since = 0
        self.timer = QTimer(self); self.timer.setTimerType(Qt.PreciseTimer); self.timer.setInterval(16); self.timer.timeout.connect(self._step)

    def eventFilter(self, obj, event) -> bool:  # noqa: N802 (Qt)
        if event.type() == QEvent.Resize: self.setGeometry(obj.rect())
        return False

    def set_reel(self, reel: clip.Reel | None) -> None:
        self.reel = reel; self.to_come = []; self.now = -1; self.picture = QPixmap()
        if reel: self._next(); self.speed = reel.pace(self.now, 0); self.over = 0.0; self._load()
        self._play(); self.update()

    def _next(self) -> None:
        """What he does next. After a line, while he has the speed, the next one comes at once, or he pushes first; when he is slow he pushes,
        and now and then he gets off instead and does the speed glitch. Every line comes once, shuffled, before any comes again."""
        lines, came = self.reel.lines, self.now; self.at = 0; self.began = time.perf_counter()
        between = (clip.PUSHING, *clip.GLITCHES)
        if came >= 0 and lines[came] not in between:
            self.since += 1; slow = self.reel.pace(came, -1) < self.FAST
            glitches = [i for i, line in enumerate(lines) if line in clip.GLITCHES]  # (one: the spare is only kept without the first)
            if slow and glitches and self.since >= self.APART and random.random() < .6: self.now = glitches[0]; self.since = 0; return
            if clip.PUSHING in lines and (slow or random.random() < .3): self.now = lines.index(clip.PUSHING); return
        if not self.to_come:
            self.to_come = [i for i, line in enumerate(lines) if line not in between]; random.shuffle(self.to_come)
            if len(self.to_come) > 1 and self.to_come[-1] == self.last: self.to_come.reverse()  # not the one just seen
        self.now = self.last = self.to_come.pop()

    def set_caption(self, text: str) -> None:
        self.caption = text; self.update()

    def _load(self) -> None:
        self.picture.load(str(self.reel.pictures[self.now][self.at]))

    def _step(self) -> None:
        now = time.perf_counter(); passed = min(now - self.drawn, .1); self.drawn = now
        last = len(self.reel.pictures[self.now]) - 1; at = int((now - self.began) * clip.FPS)
        if at > last + 12: self.began = now - self.at / clip.FPS; at = self.at + 1  # (the launcher was busy: he goes on from where he was)
        if at > last:
            if not self.window().isActiveWindow() or self.window().isMinimized(): return  # at rest until the launcher is in front again
            self._next(); at = 0; self.over = max(0.0, self.speed - self.reel.pace(self.now, 0))
            self._load()
        elif at != self.at: self.at = at; self._load()
        # one clip does not begin as fast as the last one ended: he rolls out what he had over it (the speed glitch's most of all)
        self.over *= math.exp(-passed / self.ROLL_OUT); self.speed += (self.reel.pace(self.now, self.at) + self.over - self.speed) * min(1.0, passed * 5)
        self.rolled += self.speed * passed
        self.update()

    def _play(self) -> None:
        if self.reel and self.isVisible(): self.drawn = time.perf_counter(); self.began = self.drawn - self.at / clip.FPS; self.timer.start()
        else: self.timer.stop()

    def showEvent(self, event) -> None:  # noqa: N802 (Qt)
        super().showEvent(event); self._play()

    def hideEvent(self, event) -> None:  # noqa: N802 (Qt)
        super().hideEvent(event); self.timer.stop()

    def paintEvent(self, _event) -> None:  # noqa: N802 (Qt)
        p = QPainter(self); p.setRenderHints(QPainter.Antialiasing | QPainter.SmoothPixmapTransform)
        w, h = self.width(), self.height(); ground = h - self.GROUND; metre = ground / HIGH
        card = QPainterPath(); card.addRoundedRect(QRectF(0, 0, w, h), 10, 10); strip = QPainterPath(); strip.addRect(QRectF(0, ground, w, self.GROUND))
        p.fillPath(card.intersected(strip), QColor("#2a3237"))
        joint = self.JOINT * metre; x = (self.rolled * metre) % joint * (1 if not self.reel or self.reel.left else -1)
        p.setPen(QPen(QColor("#1b2124"), 2))
        while x < w + 20:  # a joint leans as it would seen from up here
            if x > 14: p.drawLine(QLineF(x, ground + 4, x - 12, h - 1))
            x += joint
        p.fillRect(QRectF(0, ground, w, 3), QColor(255, 116, 0))
        if self.reel and not self.picture.isNull():
            size = metre * (HIGH - LOW) / PICTURE.height(); x, y = self.reel.places[self.now][self.at]
            p.drawPixmap(QRectF(w * self.PLACE + (x - PICTURE.width() / 2) * size, y * size, self.picture.width() * size, self.picture.height() * size), self.picture, QRectF(self.picture.rect()))
        if self.caption:
            p.setPen(QColor("#d8dde0")); p.drawText(QRectF(0, ground + 3, w - 14, self.GROUND - 3), Qt.AlignRight | Qt.AlignVCenter, self.caption)
        p.end()
