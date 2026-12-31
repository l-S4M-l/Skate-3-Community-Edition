"""The Reel page (user 2026-12-19: "show all replays in the launcher under a seperate tab, that also lets you export demo, delete rename or
render from the launcher").

The same list as the game's Create > skate.Reel > My Replays (replay/studio/reel.hpp): the demos (gamedata\\demos\\*.s3demo and its
subfolders, e.g. PBs) and the Replay Editor's saved replays (gamedata\\replay-edits\\*.s3replay), newest first; and, only here, the videos
exported from them (gamedata\\videos\\*.mp4).
- A demo is text up to its ticks: "S3DEMO n", then "key value" lines ("map University.skate", "clip FROM TO": the ticks it shows, 60 a
  second; "thumb HEX": a 320 x 180 JPEG of it, since 2026-12-19) until "ticks" / "data" (replay/demo/include/skate3/replay/demo_file.hpp).
- A saved replay is "S3REPLAY 1", "manifest N" and N bytes of JSON (format, name, map, seconds, edit, thumb), then its files, each "file NAME N"
  and N bytes: clip.s3demo (the ride), take.txt (the normal editor's take), fx/... (replay/studio/include/skate3/replay/studio/bundle.hpp).
Render starts the game hidden on the existing render path, as the Replay Editor's Render Video starts its headless copy (--demo-child:
progress lines on its output, "cancel" on its input stops it, nothing kept); the video goes to gamedata\\videos."""
from __future__ import annotations

import filecmp
import json
import re
import shutil
import struct
import uuid
from dataclasses import dataclass
from pathlib import Path
from typing import BinaryIO

from backend.errors import ValidationError
from backend.game_folder import game_file

DEMO, REPLAY, VIDEO = ".s3demo", ".s3replay", ".mp4"
PBS = "PBs"  # the demos subfolder the game saves personal bests in
RENDER_SIZE, RENDER_FPS = "1920x1080", 60  # Render Video's defaults
_BAD = set('\\/:*?"<>|')
_DEVICE = re.compile(r"(CON|PRN|AUX|NUL|COM[1-9]|LPT[1-9])", re.IGNORECASE)


@dataclass
class ReelItem:
    demo: bool
    path: Path
    name: str            # the file's name without .s3demo / .s3replay / .mp4
    map: str             # "University", "" when the file does not say
    seconds: float | None
    written: float       # the file's modification time
    folder: str = ""     # a demos subfolder ("PBs"), "" for the demos folder itself
    thumb: bytes = b""   # a JPEG of it (the game grabs one when it saves), b"" for none
    challenge: str = ""  # the challenge it was skated in ("Megapark"), "" for none
    video: bool = False  # an exported video

    @property
    def kind(self) -> str:
        return "video" if self.video else "demo" if self.demo else "saved replay"


def folders(executable: Path) -> tuple[Path, Path, Path]:
    """(demos, replays, videos) of the game folder: gamedata\\demos, gamedata\\replay-edits, gamedata\\videos."""
    root = Path(executable).parent
    return game_file(root, "demos"), game_file(root, "replay-edits"), game_file(root, "videos")


def demo_header(path: Path) -> dict[str, str]:
    """A demo's header lines as {key: value} (the first of each key; a "set name value" line as {"set name": value}). Raises ValidationError
    for a file that is not a demo."""
    header: dict[str, str] = {}
    with open(path, "rb") as f:
        first = f.readline(64).decode("ascii", "replace").strip()
        if not first.startswith("S3DEMO "):
            raise ValidationError(f"{path.name} is not a demo file.")
        for raw in f:
            line = raw.decode("utf-8", "replace").rstrip("\r\n")
            key, _, value = line.partition(" ")
            if key in ("ticks", "data"):
                return header
            if key == "profile":  # n lines of the skater's profile follow
                try: lines = int(value or 0)
                except ValueError as exc: raise ValidationError(f"{path.name} is damaged.") from exc
                for _ in range(lines):
                    if not f.readline(): break  # (the file is over, whatever number it gave)
                continue
            if key == "set":
                name, _, value = value.partition(" ")
                key = f"set {name}"
            header.setdefault(key, value)
    raise ValidationError(f"{path.name} is cut short.")


def thumb_of(text: object) -> bytes:
    """A "thumb" hex text as the JPEG's bytes (b"" when missing or not hex)."""
    try:
        return bytes.fromhex(text) if isinstance(text, str) else b""
    except ValueError:
        return b""


def challenge_of(header: dict[str, str]) -> str:
    """The challenge a demo was skated in: "set spot online|ots_univ_10_ol|Session Spot|Megapark|" (its mode, id, game and name)."""
    parts = header.get("set spot", "").split("|")
    return parts[3] if len(parts) > 3 else ""


def clip_ticks(header: dict[str, str]) -> tuple[int, int] | None:
    try:
        start, end = (int(v) for v in header.get("clip", "").split())
    except ValueError:
        return None
    return (start, end) if end > start else None


def _safe_name(name: str) -> bool:
    """The game's rule for a file name inside a saved replay (safe_bundle_name, replay/studio bundle.cpp): it stays in the folder the replay
    is unpacked into."""
    return (0 < len(name.encode("utf-8")) <= 240 and not any(c in "\\:" or ord(c) < 0x20 for c in name)
            and all(part not in ("", ".", "..") and part[0] != " " for part in name.split("/")))


def read_bundle(path: Path, manifest_only: bool = False) -> tuple[dict, dict[str, bytes]]:
    """A saved replay's manifest and files. Raises ValidationError for a file that is not one, is cut short or names a file outside itself."""
    with open(path, "rb") as f:
        def line() -> str:
            raw = f.readline(512)
            if not raw.endswith(b"\n"):
                raise ValidationError(f"{path.name} is cut short.")
            return raw[:-1].decode("utf-8", "replace")

        def block(n: int) -> bytes:
            data = f.read(n)
            if len(data) != n or f.read(1) != b"\n":
                raise ValidationError(f"{path.name} is cut short or damaged.")
            return data

        if f.read(11) != b"S3REPLAY 1\n":
            raise ValidationError(f"{path.name} is not a saved replay.")
        manifest, files = None, {}
        while True:
            text = line()
            if text == "end":
                break
            kind, _, rest = text.partition(" ")
            if kind == "manifest" and rest.isdigit():
                try:
                    manifest = json.loads(block(int(rest)))
                except ValueError as exc:
                    raise ValidationError(f"{path.name}: its manifest is damaged ({exc}).") from exc
                if manifest_only:
                    break
            elif kind == "file" and rest.rpartition(" ")[2].isdigit():
                name, _, size = rest.rpartition(" ")
                if not _safe_name(name):
                    raise ValidationError(f"{path.name} holds a file with a name that is not allowed.")
                files[name] = block(int(size))
            else:
                raise ValidationError(f"{path.name}: an unknown line (made by a newer game?).")
    if not isinstance(manifest, dict) or manifest.get("format") != "skate3-replay-project":
        raise ValidationError(f"{path.name} is not a saved replay.")
    return manifest, files


def _demos(folder: Path, sub: str) -> list[ReelItem]:
    out = []
    for path in folder.glob(f"*{DEMO}"):
        if not path.is_file():
            continue
        try:
            header = demo_header(path)
        except (OSError, ValidationError, ValueError):
            continue  # not a demo this launcher reads
        clip = clip_ticks(header)
        out.append(ReelItem(True, path, path.stem, Path(header.get("map", "")).stem, (clip[1] - clip[0]) / 60 if clip else None,
                            path.stat().st_mtime, sub, thumb_of(header.get("thumb")), challenge_of(header)))
    return out


def _boxes(f: BinaryIO, at: int, end: int) -> dict[bytes, tuple[int, int]]:
    """The boxes an .mp4 is made of, from `at` to `end`: {type: (where its contents start, where it ends)}."""
    boxes = {}
    while at < end:
        f.seek(at); head = f.read(16).ljust(16, b"\0")
        size, start = int.from_bytes(head[:4], "big"), at + 8
        if size == 1: size, start = int.from_bytes(head[8:], "big"), at + 16
        elif size == 0: size = end - at  # (to the end)
        if not start <= at + size <= end:
            raise ValidationError("The video is cut short or damaged.")
        boxes[head[4:8]] = (start, at + size)
        at += size
    return boxes


def video_seconds(path: Path) -> float | None:
    """An .mp4's length. Raises ValidationError for a file that is not a whole one: its header ("moov") is written last, so a video a
    render is still writing, or never finished, has none."""
    with open(path, "rb") as f:
        boxes = _boxes(f, 0, f.seek(0, 2))
        if b"moov" not in boxes:
            raise ValidationError(f"{path.name} is not a finished video.")
        start, end = _boxes(f, *boxes[b"moov"]).get(b"mvhd", (0, 0))
        f.seek(start); header = f.read(min(end - start, 32)).ljust(32, b"\0")
    scale, ticks = struct.unpack_from(">IQ", header, 20) if header[0] == 1 else struct.unpack_from(">II", header, 12)
    return ticks / scale if scale and ticks else None


def list_items(demos: Path, replays: Path, videos: Path | None = None) -> list[ReelItem]:
    """Every readable demo and saved replay, newest first (as the game's My Replays), and the finished videos in `videos`."""
    items = _demos(demos, "") if demos.is_dir() else []
    if demos.is_dir():
        for sub in sorted(p for p in demos.iterdir() if p.is_dir() and p.suffix.lower() != DEMO):
            items += _demos(sub, sub.name)
    for path in (replays.glob(f"*{REPLAY}") if replays.is_dir() else []):
        try:
            manifest, _ = read_bundle(path, manifest_only=True)
        except (OSError, ValidationError):
            continue
        seconds = manifest.get("seconds")
        items.append(ReelItem(False, path, path.stem, Path(str(manifest.get("map", ""))).stem,
                              float(seconds) if isinstance(seconds, (int, float)) and seconds >= 0 else None, path.stat().st_mtime,
                              thumb=thumb_of(manifest.get("thumb"))))
    for path in (videos.glob(f"*{VIDEO}") if videos is not None and videos.is_dir() else []):
        try:
            items.append(ReelItem(False, path, path.stem, "", video_seconds(path), path.stat().st_mtime, video=True))
        except (OSError, ValidationError):
            continue
    return sorted(items, key=lambda item: item.written, reverse=True)


def length_text(seconds: float | None) -> str:
    """The game's wording: "1 min 23 s", "45 s"; "" when not known."""
    if seconds is None:
        return ""
    whole = int(round(seconds * 60)) // 60
    return f"{whole // 60} min {whole % 60} s" if whole >= 60 else f"{whole} s"


def clean_name(typed: str) -> str:
    """A typed name as a file name, by the game's Rename Demo rule (replay::demo::History::clean_name): spaces and dots trimmed from both
    ends; refused (ValidationError) when empty, holding \\ / : * ? " < > | or a control character, or a name Windows keeps (CON, COM1 ...)."""
    name = typed.strip(" .")
    if not name:
        raise ValidationError("The name is empty.")
    bad = next((c for c in name if c in _BAD or ord(c) < 0x20), None)
    if bad is not None:
        raise ValidationError(f"A file name cannot hold {bad!r}.")
    if _DEVICE.fullmatch(name.split(".")[0]):
        raise ValidationError(f"{name} is a name Windows keeps for itself.")
    return name


def rename(item: ReelItem, typed: str) -> Path:
    """Renames the file (in its folder, its extension kept). Raises ValidationError for a bad name or one another file there has."""
    name = clean_name(typed)
    target = item.path.with_name(name + item.path.suffix)
    if target.exists() and target.resolve() != item.path.resolve():
        raise ValidationError(f"Another {item.kind} is already called {name}.")
    item.path.rename(target)
    return target


def demo_bytes(item: ReelItem) -> bytes:
    """The demo of an item: the file itself, or a saved replay's ride (its clip.s3demo)."""
    if item.demo:
        return item.path.read_bytes()
    clip = read_bundle(item.path)[1].get("clip.s3demo")
    if not clip:
        raise ValidationError(f"{item.name} holds no demo (a replay saved without its ride).")
    return clip


def export(item: ReelItem, out: Path) -> Path:
    """Writes the item's demo, or a copy of the video, as `out` (.s3demo / .mp4 added when missing), through a temporary file beside it."""
    suffix = VIDEO if item.video else DEMO
    if out.suffix.lower() != suffix:
        out = out.with_name(out.name + suffix)
    data = b"" if item.video else demo_bytes(item)
    temp = out.with_name(f".{out.name}.{uuid.uuid4().hex[:8]}.tmp")
    try:
        if item.video: shutil.copyfile(item.path, temp)  # (a big file: never whole in memory)
        else: temp.write_bytes(data)
        temp.replace(out)
    finally:
        temp.unlink(missing_ok=True)
    return out


def add(source: Path, executable: Path) -> tuple[Path, bool]:
    """Copies a demo or saved replay (a friend's, from anywhere) into the game's folder for it, under a free name: (the copy, True). When the
    same one is there already, under any name, or `source` is the game's own: (that one, False). Raises ValidationError for any other file."""
    demos, replays, _ = folders(executable)
    if source.suffix.lower() == REPLAY:
        read_bundle(source); folder, suffix, places = replays, REPLAY, ("*",)
    else:
        demo_header(source); folder, suffix, places = demos, DEMO, ("*", "*/*")
        with open(source, "rb") as f:  # its last lines, "end <ticks>" and maybe "seal <64 digits>": a download cut short has none
            f.seek(max(0, f.seek(0, 2) - 200))
            if b"\nend " not in f.read(): raise ValidationError(f"{source.name} is cut short.")
    there = [p for place in places for p in folder.glob(place + suffix) if p.is_file() and filecmp.cmp(source, p, shallow=False)]
    if there: return source if source in there else there[0], False
    folder.mkdir(parents=True, exist_ok=True)
    target = free_path(folder, source.stem, suffix)
    temp = target.with_name(f".{target.name}.{uuid.uuid4().hex[:8]}.tmp")
    try:
        shutil.copyfile(source, temp)  # not its date: the newest is listed first
        temp.rename(target)  # (not replace(): Windows refuses should the name be taken by now)
    finally:
        temp.unlink(missing_ok=True)
    return target, True


def free_path(folder: Path, name: str, suffix: str) -> Path:
    """`<name><suffix>` in the folder, `<name> (2)<suffix>` ... when taken (the game's video_path)."""
    base = "".join(c for c in name if c not in _BAD and ord(c) >= 0x20).strip(" .") or "demo"
    path, n = folder / f"{base}{suffix}", 2
    while path.exists() and n < 1000:
        path, n = folder / f"{base} ({n}){suffix}", n + 1
    return path


def _hex_double(text: str) -> float:
    return struct.unpack("<d", int(text, 16).to_bytes(8, "little"))[0]


def _edit_used(edit: object) -> bool:
    """An Advanced Editor edit with anything in it (cameras, shake, speed, look keys or FX clips)."""
    return isinstance(edit, dict) and any(edit.get(k) for k in ("camera", "shake", "speed", "look", "fx"))


@dataclass
class RenderRun:
    command: list[str]
    cwd: Path
    video: Path
    work: Path | None  # a saved replay's unpacked ride (removed after the run)


def render_run(executable: Path, item: ReelItem, work_root: Path) -> RenderRun:
    """The game's command that renders the item into gamedata\\videos, hidden. A saved replay renders its ride through its edit (the
    Advanced Editor's, when it has one, with its trim) or the normal editor's take (its cameras and trim), as Render Video does."""
    executable = Path(executable)
    if not executable.is_file():
        raise ValidationError("Set the game (skate 3.exe) on the Settings page first.")
    videos = folders(executable)[2]
    videos.mkdir(parents=True, exist_ok=True)
    video = free_path(videos, item.name, VIDEO)
    extra: list[str] = []
    work = None
    clip = item.path
    if not item.demo:
        manifest, files = read_bundle(item.path)
        if not files.get("clip.s3demo"):
            raise ValidationError(f"{item.name} holds no ride to render (a replay saved without it).")
        work = work_root / f"render-{uuid.uuid4().hex[:10]}"
        work.mkdir(parents=True, exist_ok=True)
        clip = work / "clip.s3demo"
        clip.write_bytes(files["clip.s3demo"])
        ticks = clip_ticks(demo_header(clip)) or (0, 0)
        first, last = ticks
        span = last - first
        trim = None
        edit = manifest.get("edit")
        if _edit_used(edit):
            (work / "edit.json").write_text(json.dumps(edit), encoding="utf-8")
            extra += ["--render-edit", str(work / "edit.json")]
            for name, data in files.items():  # the FX packs it carries, as the game unpacks them (<edits>\.open\<name>\fx)
                if name.startswith("fx/"):
                    (work / name).parent.mkdir(parents=True, exist_ok=True)
                    (work / name).write_bytes(data)
            if any(name.startswith("fx/") for name in files):
                extra += ["--render-fx-dir", str(work / "fx")]
            length = float(edit.get("length", span / 60) or 0)
            start = min(max(float(edit.get("in", 0) or 0), 0.0), length)
            end = float(edit.get("out", 0) or 0)
            end = min(end, length) if end > start else length
            trim = (first + round(start * 60), first + round(end * 60))
        elif files.get("take.txt"):
            (work / "take.txt").write_bytes(files["take.txt"])
            extra += ["--render-take", str(work / "take.txt")]
            words = files["take.txt"].split(b"\n", 1)[0].decode("ascii", "replace").split()
            if len(words) == 5 and words[0] == "take":
                trim = (first + round(_hex_double(words[3]) * span), first + round(_hex_double(words[4]) * span))
        if trim and span > 0:
            trim = (min(max(trim[0], first), last), min(max(trim[1], first), last))
            if trim[1] > trim[0] + 1:
                extra[:0] = ["--render-trim", f"{trim[0]},{trim[1]}"]
    command = [str(executable), "--hidden", "--audio-out", "null", "--demo-child", "--demo-play", str(clip),
               "--render", RENDER_SIZE, "--fps", str(RENDER_FPS), "--output", str(video), *extra]
    return RenderRun(command, executable.parent, video, work)


_PROGRESS = re.compile(r"DEMO rendering (\d+) %")


def progress(line: str) -> int | None:
    """The percentage of a render's progress line ("DEMO rendering 42 % (frame ...)"), else None."""
    match = _PROGRESS.search(line)
    return int(match.group(1)) if match else None


def finish(run: RenderRun) -> None:
    """Removes a saved replay's unpacked ride."""
    if run.work is not None:
        shutil.rmtree(run.work, ignore_errors=True)
