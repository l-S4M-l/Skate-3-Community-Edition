"""The start page's skater: the player's own, in the clothes he wears in the game, riding trick lines.

The game makes it, out of sight, in two runs of skate 3.exe:
  1. --saved-skater --script-input line.txt --script-realtime --demo-record line.s3demo   the saved skater skates script(); the run is a demo
  2. --demo-play line.s3demo --render ... --export-blend export         the demo's frames: skater.bin (the mesh and its texture
     coordinates), skater.pc2 (every vertex of every frame, cloth and hair too), textures\\ and scene.json (docs/DEMOS.md "Export a
     demo to Blender"). They are written before Blender is looked for; the run is ended there, so Blender is never needed.
The launcher cuts them into a clip for each line, all starting and ending in one riding pose so any can follow any, draws those on a
clear background (gui/skater_stage.py) and keeps the pictures in data\\skater until the saved skater or the game changes. Both runs work
on copies of the profile and of config.ini. Without a saved skater the game skates its own default one.
"""
from __future__ import annotations

import hashlib
import json
import math
import shutil
import statistics
import struct
from array import array
from dataclasses import dataclass, field
from operator import itemgetter
from pathlib import Path
from typing import Callable, Iterator

from .errors import ValidationError
from .game_folder import gamedata_of
from .game_settings import GameSettings

FPS = 30
TICKS = 60  # the game's ticks a second
TIMEOUT_MS = 420_000
JUMP, FALLEN = 2.0, 0.8        # metres between two frames; metres from his soles to the top of him
TURN = 10                      # frames either side his way is read over
BLEND = 10                     # frames into and out of the pose every clip starts and ends in
ALIKE = 0.02                   # metres that make no difference
UNLIKE = 0.16                  # metres a point of him may be off that pose, on average, for the two to be blended
SPAWN, FACING = "356.46,68.6,-262.30", "102"  # University: 70 m of open, level ground ahead (at 105 a regular skater meets a ledge)

# ---- the lines he skates, in the format of the game's --script-input (tick, command); right stick flicks by the names of the game's own
# patterns (N_: off the nose), and "push back / front" for the button that pushes with that foot. Ticks count from a line's first trick. Made and named with the game's trick display.
Moves = list[tuple[int, str]]


def _pop(at: int, trick: str) -> Moves:
    return [(at - 16, f"right 0 {1 if trick.startswith('N') else -1} 15"), (at, f"flick {trick}")]


def _seatbelts(at: int, *tricks: tuple[str, int, int, int]) -> Moves:
    """Flip, dark catch, dark late heelflip (so long after he left the ground) and a body spin (1 right, -1 left; how long) in one air; each
    lands in a nose manual and pops straight out of it into the next. Three are a chuflanka, four with the spin changing sides a four pop."""
    rows: Moves = []
    for i, (trick, side, late, spin) in enumerate(tricks):
        rows += _pop(at, trick) if i == 0 else [(at, f"flick {trick}")]
        up = at + (16 if i == 0 else 6)  # he leaves the ground
        rows += [(max(at + 1, up - 8), "hold B 20"), (up + late, "flick L_B_Heelflip skater_air.pat"), (up - 6, f"left {side} 0 {spin}")]
        at = up + 48
        if i + 1 < len(tricks): rows.append((up + 30, "right 0 0.6 18"))
    return rows


def _revert(at: int) -> Moves: return [(at, "left 0.851 -0.531 12"), (at + 12, "lflick SlideFs180")]


def _tail_walk(at: int) -> Moves: return [*_pop(at, "Ollie"), (at + 12, "right 0 1 34"), (at + 18, "trigger LT 255 30"), (at + 24, "hold B 16")]


def _grab(at: int, side: str, stick: str = "") -> Moves:
    return [*_pop(at, "Ollie"), *([(at + 12, f"right {stick} 30")] if stick else []), (at + 18, f"trigger {side} 255 24")]


def _cannonball(run: int, call: int) -> Moves:
    """The cannonball speed glitch: off the board, drop it, sprint away from it (at tick `run`), jump, tuck, RB, and call the board back `call`
    ticks after the jump. Called at the last moment (37: a tick more and he lands on his back) he rides away at some 11 m/s; sooner is safe, and slower."""
    jump = run + 66
    return [(0, "hold Y 6"), (24, "drop 10"), (run, "left 0 1 126"), (run, "hold A 66"), (jump, f"hold X {call}"), (jump + 4, f"right 0 1 {call - 2}"),
            (jump + call - 5, "hold RB 24"), (jump + call, "hold Y 6")]


# pushes before it, its moves, its ticks from the first trick to riding again. Each has to leave him and his board the way round they came:
# half turns (a varial, a hardflip, a revert, a body varial) come in pairs.
LINES: tuple[tuple[int, Moves, int], ...] = (
    (2, [(45, "push back 30")], 200),  # a push
    (1, _cannonball(44, 37), 260),
    (1, _cannonball(32, 26), 240),  # the same, for a skater who falls in the first
    (2, [*_seatbelts(0, ("360Hardflip", 1, 16, 46), ("N_360Hardflip", 1, 16, 42), ("N_360Flip", -1, 16, 20)), *_pop(194, "PopShuvit")], 307),  # chuflanka
    (2, [*_revert(0), *_pop(50, "360Flip"), (56, "left 1 0 18"), *_tail_walk(135)], 250),
    (4, [(-18, "push front 7"), (0, "flick Ollie"), (10, "trigger LT 255 52"), (16, "lflick FrontFlip skaterls.pat 1 16")], 130),  # no comply (never sooner
    # after a push: an ollie then), front flip
    (2, [*_seatbelts(0, ("360Hardflip", 1, 16, 46), ("N_360Hardflip", -1, 17, 46), ("N_VarialKickflip", 1, 19, 40), ("N_Kickflip", -1, 15, 18)),
         (262, "push back 30")], 415),  # four pop, and a push: it leaves him slow
    (2, [(-20, "right 0 0.6 80"), *_revert(28), (75, "flick N_360PopShuvit"), (75, "left 1 0 8"), *_tail_walk(150)], 265),  # nose manual first
    (2, [*_grab(0, "RT", "0 1"), *_pop(85, "Laserflip")], 200),  # seatbelt grab
    (2, [*_revert(0), *_pop(50, "Kickflip"), (66, "left -1 0 14"), *_tail_walk(135)], 250),
    (2, [*_pop(0, "360Flip"), *_pop(80, "N_Heelflip")], 190),
    (2, [*_pop(0, "VarialKickflip"), (70, "right 0 -0.6 60"), *_pop(150, "VarialHeelflip")], 265),
    (2, [*_pop(0, "Kickflip"), *_pop(80, "360PopShuvit")], 195),
    (2, [*_pop(0, "360InwardHeelflip"), *_grab(80, "LT")], 195),
    (2, [*_pop(0, "InwardHeelflip"), *_pop(80, "N_Hardflip")], 190),
    (2, [*_seatbelts(0, ("360Hardflip", 1, 16, 46), ("N_360Hardflip", 1, 16, 42), ("N_360Flip", -1, 16, 20)), *_pop(202, "PopShuvit")], 315),  # the chuflanka again
)
PUSHING, GLITCHES = 0, (1, 2)  # their places in LINES: what he does between two of the others
SPARES = {2: 1, 15: 3}         # a second take of the lines he may fall in, left out when he landed the first
PUSH = 80                      # ticks from one push to the next
SETTLE = 145                   # from the last push to the first trick: he rides at ease again


def _starts() -> list[tuple[int, int, int]]:
    """Of each line: the tick it goes back to the marker, of its first trick, and its end."""
    out, at = [], 60
    for pushes, _, ticks in LINES:
        first = at + 45 + (pushes - 1) * PUSH + SETTLE
        out.append((at, first, first + ticks)); at = first + ticks
    return out


# left and right of a skater who stands the other way round: the flick of the one's kickflip is the other's heelflip
_MIRROR = {a: b for pair in (("Kickflip", "Heelflip"), ("Hardflip", "InwardHeelflip"), ("360Hardflip", "360InwardHeelflip"), ("360Flip", "Laserflip"),
                             ("VarialKickflip", "VarialHeelflip"), ("PopShuvit", "FSPopShuvit"), ("360PopShuvit", "FS360PopShuvit"), ("L_B_Kickflip", "L_B_Heelflip"),
                             ("SlideBs180", "SlideFs180"), ("LT", "RT")) for a, b in (pair, pair[::-1])}


def _pressed(what: str, goofy: bool) -> str:
    """A move as the script has it, for a skater who stands so (the lines were made goofy)."""
    verb, name, *rest = what.split(" ")
    if verb == "drop": verb, name, rest = "trigger", "LT", ["255", name]  # (the board, on foot: LT however he stands)
    elif verb == "push": verb, name = "hold", "X" if (name == "back") == goofy else "A"
    elif goofy: pass
    elif verb in ("left", "right"): name = f"{0 - float(name):g}"
    else: nose = "N_" * name.startswith("N_"); name = nose + _MIRROR.get(name.removeprefix("N_"), name.removeprefix("N_"))
    return " ".join([verb, name, *rest])


def script(goofy: bool = True) -> str:
    """The whole --script-input: a session marker, then for each line back to it, some pushes and the line."""
    rows = ["40 hold LB 3", "40 hold DD 3"]
    for (pushes, moves, _), (at, first, _end) in zip(LINES, _starts()):
        rows += [f"{at} hold LB 20", f"{at} hold DU 20", *(f"{at + 45 + i * PUSH} push back 30" for i in range(pushes)), *(f"{first + t} {what}" for t, what in moves)]
    rows = [f"{tick} {_pressed(what, goofy)}" for tick, what in (row.split(" ", 1) for row in rows)]
    return "\n".join([*rows, f"{end_tick()} end"]) + "\n"


def end_tick() -> int: return _starts()[-1][2]


FILM_SETTINGS = {"instant_marker_teleport": "on", "realistic_mod": "off", "trick_packs": "off", "v10_bounce_pop": "off", "no_board_magnetism": "off",
                 "graphics_overhaul": "off", "performance_mode": "on", "weather": "off", "christmas": "off", "fullscreen": "off",
                 "startup_sequence": "off", "safe_mode": "off", "debug_camera": "off", "input_delay_ms": "0"}
FORMAT = 6  # of the kept pictures: another number films again


@dataclass
class FilmRun:
    command: list[str]
    cwd: Path
    work: Path


def profile_file(executable: Path) -> Path:
    data = gamedata_of(executable.parent) or executable.parent
    return data / "profile" / "SKATER.P"


def _skaters_of(save: bytes) -> bytes:
    """The saved skaters alone (the save's CAC group, research/SAVE_PROFILE_AND_CONTAINER.md 2.2): career progress and settings change with
    every session, he does not."""
    at = (0x1C if save[:4] == b"MC02" else 0) + 0x24
    while at + 16 <= len(save):
        tag, _, size = struct.unpack_from(">3I", save, at)
        if tag == 0x9946: return save[at:at + 16 + size]
        if not tag: break
        at += 16 + (size + 3 & ~3)
    return save


def look_key(executable: Path) -> str:
    """Changes when the saved skater or the game does: the pictures belong to one key."""
    digest = hashlib.sha256(f"{FORMAT}|{SPAWN}|{FACING}|{script()}".encode())
    try:
        digest.update(_skaters_of(profile_file(executable).read_bytes()))
    except OSError:
        digest.update(b"no saved skater")
    try:
        stat = executable.stat()
        digest.update(f"{stat.st_size}|{stat.st_mtime_ns}".encode())
    except OSError:
        pass
    return digest.hexdigest()


def _run(executable: Path, work: Path, *arguments: str) -> FilmRun:
    """A hidden run on its own copy of the profile and of config.ini: the game writes to both as it runs, and mods that change how he
    skates are off (the line is made for the game as it is)."""
    if not executable.is_file():
        raise ValidationError("Set the game (skate 3.exe) on the Settings page first.")
    profile = work / "profile"
    if not profile.is_dir():
        profile.mkdir(parents=True)
        if profile_file(executable).is_file(): shutil.copy2(profile_file(executable), profile)
    config = work / "config.ini"
    if not config.is_file():
        own = profile_file(executable).parent.parent / "config.ini"
        if own.is_file(): shutil.copy2(own, config)
        else: config.write_text("", encoding="utf-8")
        settings = GameSettings(config).load()
        for key, value in FILM_SETTINGS.items():
            for section in settings.sections: settings.set(section.name, key, value)
        settings.save()
    return FilmRun([str(executable), "--hidden", "--no-controller", "--no-discord", "--no-online", "--config", str(config), "--profile-dir", str(profile),
                    "--career-progress-save", str(profile / "career-progress.s3host"), *arguments], executable.parent, work)


def record_run(executable: Path, work: Path, goofy: bool = True) -> FilmRun:
    work.mkdir(parents=True, exist_ok=True)
    (work / "line.txt").write_text(script(goofy), encoding="ascii")
    # a hidden run draws 30 frames a second, two ticks each; the demo is written when the run ends
    return _run(executable, work, "--mute-audio", "--no-living-world", "--no-world-dmos", "--saved-skater",
                "--spawn", SPAWN, "--spawn-yaw", FACING, "--script-input", str(work / "line.txt"),
                "--script-realtime", "--frames", str(end_tick() // 2 + 60), "--demo-record", str(work / "line.s3demo"))


def export_run(executable: Path, work: Path) -> FilmRun:
    return _run(executable, work, "--audio-out", "null", "--demo-child", "--demo-play", str(work / "line.s3demo"), "--render", "320x180",
                "--fps", str(FPS), "--no-hud", "--no-sound", "--output", str(work / "line.mp4"), "--export-blend", str(work / "export"))


def export_written(line: str) -> bool:
    """A line of the second run's output after which its files are all there (Blender is only looked for now)."""
    return line.startswith(("BLEND_EXPORT assembling", "BLEND_EXPORT done", "BLEND_EXPORT failed: Blender was not found"))


class Frames:
    """x, y, z of every vertex (metres; z up), a frame at a time from the .pc2 (a whole line is a few hundred MB)."""

    def __init__(self, cache: Path, points: int, count: int):
        self.cache, self.size, self.count = cache, points * 12, count

    def __len__(self) -> int: return self.count

    def __getitem__(self, i: int) -> array:
        with self.cache.open("rb") as f:
            f.seek(32 + i * self.size); return array("f", f.read(self.size))


@dataclass
class Skater:
    """The exported skater: its frames, and per material its texture and its triangles' corners."""
    uvs: array
    frames: Frames
    parts: list["Part"]


def goofy(line: str) -> bool | None:
    """The second run says how the demo's skater stands; None: this line is about something else."""
    return " stance goofy" in line if line.startswith("CAS_RECORD player equipment") and " stance " in line else None


@dataclass
class Part:
    texture: Path | None
    cutoff: float                 # below this alpha nothing is drawn (0: opaque)
    corners: array = field(default_factory=lambda: array("I"))


def read_export(folder: Path) -> Skater:
    try:
        scene = json.loads((folder / "scene.json").read_text(encoding="utf-8"))
        info = scene["skater"]
        mesh, cache = (folder / info["file"]).read_bytes(), folder / info["cache"]
        with cache.open("rb") as f: head = f.read(32)
        if mesh[:8] != b"S3BXMSH1" or head[:11] != b"POINTCACHE2":
            raise ValueError("not a skater export")
        points, triangles = struct.unpack_from("<2I", mesh, 8)
        count, frame_count = struct.unpack_from("<i", head, 16)[0], struct.unpack_from("<i", head, 28)[0]
        if count != points or frame_count < 2 or cache.stat().st_size < 32 + frame_count * points * 12:
            raise ValueError("the skater's frames are cut short")
        at = 16 + points * 12
        uvs = array("f", mesh[at:at + points * 8]); at += points * 16
        corners = array("I", mesh[at:at + triangles * 12]); at += triangles * 12
        materials = array("I", mesh[at:at + triangles * 4])
        if len(materials) != triangles or (corners and max(corners) >= points):
            raise ValueError("the skater's mesh is cut short")
        parts: dict[int, Part] = {}
        for t, m in enumerate(materials):
            if m not in parts:
                entry = scene["materials"][m]
                albedo = entry.get("albedo")
                parts[m] = Part(folder / albedo if albedo else None, float(entry.get("alpha_cutoff") or 0.0) if entry.get("alpha_mode") else 0.0)
            parts[m].corners.extend(corners[3 * t:3 * t + 3])
        return Skater(uvs, Frames(cache, points, frame_count), list(parts.values()))
    except (OSError, ValueError, KeyError, IndexError, TypeError, struct.error) as error:
        raise ValidationError(f"The game's skater export could not be read: {error}") from None


@dataclass
class Clip:
    line: int                     # its place in LINES
    frames: list[array]           # seen from the side (side_on)
    travel: list[float]           # metres he rolled up to each frame


def clips(frames, from_his_left: bool = False) -> Iterator[Clip]:
    """A clip for each line, cut where he goes back to the marker. Every one starts and ends in the same riding pose (the first line's, before
    its first trick), blended over a few frames, so any can follow any. Without the ones he falls in or does not ride away from as he came."""
    him = _without_the_board(frames); spots = [_spot(frames[i], him) for i in range(len(frames))]
    jumps = [i for i in range(1, len(spots)) if math.dist(spots[i][:2], spots[i - 1][:2]) > JUMP]
    pose, made = None, set()
    for line, ((at, first, end), start, stop) in enumerate(zip(_starts(), [0, *jumps], [*jumps, len(spots)])):
        if SPARES.get(line) in made: continue
        # the demo's ticks are the script's plus a few: measured from this line's end, where he goes back
        last = stop - 2 if stop < len(spots) else min(len(spots) - 1, start + (end - at) * FPS // TICKS)
        trick = last - (end - first) * FPS // TICKS
        moves = trick + LINES[line][1][0][0] * FPS // TICKS  # his first move, a crouch or so
        opening, closing = range(max(start, moves - 9), moves - 1), range(max(trick + 20, last - 34), last + 1)
        seen, travel = side_on([frames[i] for i in range(opening[0], last + 1)], from_his_left, him)
        if pose is None: pose = seen[opening[-1] - opening[0]]
        # as late as he is still in the pose, and as soon as he is in it again: no longer roll than it takes
        near = [{i - opening[0]: _unlike(seen[i - opening[0]], pose) for i in part} for part in (opening, closing)]
        if max(min(part.values()) for part in near) > UNLIKE: continue
        begin, finish = (pick(i for i, off in part.items() if off <= min(part.values()) + ALIKE) for pick, part in zip((max, min), near))
        seen, travel = seen[begin:finish + 1], [x - travel[begin] for x in travel[begin:finish + 1]]
        if min(max(frame[1::3]) - min(frame[1::3]) for frame in seen) < FALLEN: continue
        for i in range(BLEND):
            share = .5 + .5 * math.cos(math.pi * i / BLEND)
            for k in (i, len(seen) - 1 - i): seen[k] = array("f", [x + (y - x) * share for x, y in zip(seen[k], pose)])
        made.add(line); yield Clip(line, seen, travel)


def _unlike(a: array, b: array) -> float:
    """How far apart two poses are: metres a point, on average (every seventh point)."""
    total = sum(math.sqrt((a[i] - b[i]) ** 2 + (a[i + 1] - b[i + 1]) ** 2 + (a[i + 2] - b[i + 2]) ** 2) for i in range(0, len(a) - 2, 21))
    return total / max(1, len(range(0, len(a) - 2, 21)))


def _without_the_board(frames) -> Callable[[array], tuple] | None:
    """Picks his own points out of all of them: the others are ever 2 metres from him, when he dropped it. None: he never did."""
    board: set[int] = set()
    for i in range(0, len(frames), 5):
        xs, ys = (frames[i][k::3] for k in (0, 1))
        if max(max(xs) - min(xs), max(ys) - min(ys)) < 2.5: continue
        x0, y0 = statistics.median(xs), statistics.median(ys); board.update(n for n, (x, y) in enumerate(zip(xs, ys)) if math.hypot(x - x0, y - y0) > 2)
    return itemgetter(*(n for n in range(len(frames[0]) // 3) if n not in board)) if board else None


def _spot(frame: array, him: Callable[[array], tuple] | None = None) -> tuple[float, float, float]:
    xs, ys, zs = (him(frame[k::3]) if him else frame[k::3] for k in range(3))
    return sum(xs) / len(xs), sum(ys) / len(ys), min(zs)


def side_on(frames: list[array], from_his_left: bool = False, him: Callable[[array], tuple] | None = None) -> tuple[list[array], list[float]]:
    """The frames as seen from beside him, the viewer going along and turning as his way does: x forward (0 = the skater, his travel taken
    out), y up (0 = the ground under him), z toward the viewer; and how far he had rolled at each. From his left (a goofy skater's front)
    he rides to the left: forward is -x. The ground is the lower edge of his lowest points along the way, so a slope is taken out (also under
    the board he left behind) and the air is not."""
    path = [_spot(frame, him) for frame in frames]; last = len(path) - 1
    xs, ys, ground = _smooth([x for x, _, _ in path]), _smooth([y for _, y, _ in path]), _lower_edge([z for _, _, z in path])
    ways = [(xs[min(last, i + TURN)] - xs[max(0, i - TURN)], ys[min(last, i + TURN)] - ys[max(0, i - TURN)]) for i in range(last + 1)]
    wx, wy = _smooth([x for x, _ in ways], TURN), _smooth([y for _, y in ways], TURN)
    out, travel = [], [0.0]
    for i in range(1, last + 1): travel.append(travel[-1] + math.dist((xs[i], ys[i]), (xs[i - 1], ys[i - 1])))
    for i, frame in enumerate(frames):
        a, b = max(0, i - TURN), min(last, i + TURN); rise = (ground[b] - ground[a]) / max(travel[b] - travel[a], .1) * (-1 if from_his_left else 1)
        length = (math.hypot(wx[i], wy[i]) or 1.0) * (-1 if from_his_left else 1)
        fx, fy = wx[i] / length, wy[i] / length  # to the right in the picture; toward the viewer is (fy, -fx)
        x0, side0, up0 = xs[i] * fx + ys[i] * fy, xs[i] * fy - ys[i] * fx, ground[i]
        turned = array("f", bytes(4 * len(frame)))
        across, along, up = frame[0::3], frame[1::3], frame[2::3]
        turned[0::3] = array("f", [x * fx + y * fy - x0 for x, y in zip(across, along)])
        turned[1::3] = array("f", [z - up0 - x * rise for x, z in zip(turned[0::3], up)])
        turned[2::3] = array("f", [x * fy - y * fx - side0 for x, y in zip(across, along)])
        out.append(turned)
    return out, travel


def _smooth(values: list[float], reach: int = 4) -> list[float]:
    """Each value with its neighbours, as many on either side (one-sided at the ends he would drift off his spot there)."""
    out = []
    for i in range(len(values)):
        r = min(reach, i, len(values) - 1 - i); near = values[i - r:i + r + 1]; out.append(sum(near) / len(near))
    return out


def _lower_edge(heights: list[float]) -> list[float]:
    """The lower convex hull of the heights over time, read at every frame."""
    hull: list[tuple[int, float]] = []
    for point in enumerate(heights):
        while len(hull) > 1 and (hull[-1][0] - hull[-2][0]) * (point[1] - hull[-2][1]) <= (hull[-1][1] - hull[-2][1]) * (point[0] - hull[-2][0]):
            hull.pop()
        hull.append(point)
    out = []
    for (a, low), (b, high) in zip(hull, hull[1:]):
        out += [low + (high - low) * (i - a) / (b - a) for i in range(a, b)]
    return out + [hull[-1][1]]


# ---- the kept pictures
@dataclass
class Reel:
    """A filmed skater on disk: a list of pictures for each clip, with its place in LINES and how far he had rolled at each picture."""
    key: str
    left: bool                    # he rides to the left in them
    lines: list[int]
    travel: list[list[float]]
    places: list[list[list[int]]] # where each picture goes in the whole one (they are cut to him): x, y
    pictures: list[list[Path]] = field(default_factory=list)

    def pace(self, clip: int, at: int) -> float:
        """How fast he goes at that picture of a clip (-1: at its end), metres a second."""
        travel = self.travel[clip]; at = min(at % len(travel), len(travel) - 2)
        return (travel[at + 1] - travel[at]) * FPS if at >= 0 else 0.0


def picture(folder: Path, clip: int, frame: int) -> Path:
    return folder / f"{clip:02d}-{frame:03d}.webp"


def kept(folder: Path) -> Reel | None:
    """The last film, whoever's look it is of (Reel.key says); None without a whole one."""
    try:
        info = json.loads((folder / "clip.json").read_text(encoding="utf-8"))
        if info["format"] != FORMAT: return None
        reel = Reel(str(info["key"]), bool(info["left"]), [int(c["line"]) for c in info["clips"]], [[float(x) for x in c["travel"]] for c in info["clips"]],
                    [[[int(x), int(y)] for x, y in c["places"]] for c in info["clips"]])
    except (OSError, ValueError, KeyError, TypeError):
        return None
    reel.pictures = [[picture(folder, c, f) for f in range(len(travel))] for c, travel in enumerate(reel.travel)]
    return reel if reel.pictures and all(len(a) == len(b) for a, b in zip(reel.travel, reel.places)) and all(p.is_file() for c in reel.pictures for p in c) else None


def keep(folder: Path, reel: Reel) -> None:
    clips = [{"line": line, "travel": [round(x, 3) for x in travel], "places": places} for line, travel, places in zip(reel.lines, reel.travel, reel.places)]
    (folder / "clip.json").write_text(json.dumps({"format": FORMAT, "key": reel.key, "left": reel.left, "clips": clips}), encoding="utf-8")
