"""==== crash report ==== What the game left behind when it crashed, made into one report the player can read, keep and send.

The game writes `gamedata\\crash-reports\\crash-<date>_<time>.txt` (what, when, where in the code, stacks, registers, loaded files) and a
copy of its log beside it (tools/deck_viewer/crash_report.cpp). `finish` joins the two into the .txt, without personal details and with what
the player had added to the game, and removes the log's copy. A crash the game could not write down itself (Windows ended it at once) gets a
report from the watcher the game started, or from its exit code here; Windows' own record then says where it was.

A report is a file on this PC and leaves it only by the player's own hand: copied, attached, or on GitHub's own page, which `Report.link` fills
in and the player submits, or not (user, 2026-12-30: "i want to be able to allow the user to decide to send logs dont want it forced").
Nothing here opens a connection. docs/CRASH_REPORTS.md.
"""
from __future__ import annotations

import datetime
import getpass
import html
import itertools
import json
import logging
import os
import re
import shutil
import subprocess
import time
from dataclasses import dataclass, field
from pathlib import Path
from urllib.parse import quote, urlencode

from .game_folder import gamedata_of
from .storage import retry
from .verification import read_build_stamp

log = logging.getLogger("launcher.crash")

FOLDER = "crash-reports"
KEEP = 20  # reports; older ones are deleted when a new one is finished
HEAD, TAIL = 1000, 3000  # lines of a very long log that are kept
_NAME = re.compile(r"crash-\d{4}-\d\d-\d\d_\d\d-\d\d-\d\d\.txt")
_LOG_TITLE = "THE GAME'S LOG"
NEW_ISSUE = "https://github.com/l-S4M-l/Skate-3-Community-Edition/issues/new"
LINK_LIMIT = 2000  # letters: Windows opens no longer link than about this
ISSUE_LIMIT = 60000  # letters of a report that go into an issue (GitHub takes 65,536 in all); most of them for what stands before the log

# How Windows names a crash in an exit code; closing the game's window by force, Ctrl+C and signing out are no crash
NOT_CRASHES = {0xC000013A, 0xC0000142, 0x40010004}
CODES = {0xC0000005: "It used memory that was not there.",
         0xC0000006: "It could not read one of its files. The drive the game or a disc image is on may have been unplugged, or has a fault.",
         0xC00000FD: "It ran out of room for its own bookkeeping (stack overflow).",
         0xC0000374: "Its memory was damaged (heap corruption).",
         0xC0000409: "It found an error it could not go on from, and ended itself.",
         0xC000001D: "It met an instruction this processor does not have.",
         0xC0000135: "A file it needs to start was not found.",
         0xCFFFFFFF: "It stopped answering and was closed."}
DRIVERS = (("ig", "Intel's graphics driver"), ("nv", "NVIDIA's graphics driver"), ("ati", "AMD's graphics driver"), ("amd", "AMD's graphics driver"))
OVERLAYS = {"rtsshooks64.dll": "RivaTuner / MSI Afterburner", "discordhook64.dll": "Discord's overlay", "gameoverlayrenderer64.dll": "Steam's overlay",
            "steamoverlayvulkanlayer64.dll": "Steam's overlay", "graphics-hook64.dll": "OBS", "reshade64.dll": "ReShade"}
_WINDOWS_SAYS = " (from Windows' own record)"
_OUTSIDE = "(seen from outside"  # in the report of the watcher (crash_report.cpp)
_PLUGIN = re.compile(r"(.+)\\plugin\.dll\+0x", re.IGNORECASE)  # (the game puts the pack's folder before the name, which every plugin has)


@dataclass
class Report:
    path: Path
    text: str
    facts: dict[str, str] = field(default_factory=dict)  # the "Name: value" lines at its top

    @property
    def crashed(self) -> bool: return self.path.name.startswith("crash-")

    @property
    def what(self) -> str:
        """What happened, in words."""
        if not self.crashed: return "The player reported a problem."
        if reason := self.facts.get("Error"): return reason[:1].upper() + reason[1:]
        code = re.match(r"0x[0-9A-Fa-f]{8}", self.facts.get("Exception", ""))
        return in_words(int(code[0], 16)) if code else "The game closed unexpectedly."

    @property
    def where(self) -> str:
        """Which file it happened in, and whose that is. (Where a crash shows is not always what caused it.)"""
        place = self.facts.get("Crashed in", "").removesuffix(_WINDOWS_SAYS)
        file = place.partition("+")[0].lower()
        if not place or place.startswith("0x"): return "Not in any loaded file" if place else "Not known"
        whose = OVERLAYS.get(file) or next((name for start, name in DRIVERS if file.startswith(start)), None)
        if file.startswith("skate"): whose = "the game's own code"
        if _PLUGIN.match(place): whose = "a plugin that was added to the game"
        during = ", while it compiled shaders" if "Shader compile running" in self.facts else ""
        return f"{place} ({whose}){during}" if whose else place + during

    @property
    def graphics(self) -> str:
        cards = re.findall(r'^GPU \d+ "([^"]*)".*? driver="([^"]*)"', self.text, re.MULTILINE)
        if used := re.search(r'\bsystem: cpu "[^"]*" gpu "([^"]*)"', self.text): cards = [c for c in cards if c[0] == used[1]] or cards
        return "; ".join(dict.fromkeys(f"{name}, {driver}".rstrip(", ") for name, driver in cards)) or "Not known (it crashed before it looked)"

    # ---- sending, always the player's own step
    def said(self, note: str) -> str:
        """The report with what the player wrote, under its facts."""
        if not (note := _clean_note(note)): return self.text
        head, gap, rest = self.text.partition("\n\n")
        return f"{head}\n\nWHAT THE PLAYER WROTE\n{note}{gap}{rest}"

    def for_issue(self, note: str) -> str:
        """What fits into an issue: of a long one the log's middle goes, and the end of what stands before it."""
        if len(text := self.said(note)) <= ISSUE_LIMIT: return text
        head, _, run_log = text.partition(_LOG_TITLE); cut = "\n(cut here to fit)\n"
        if len(head) > ISSUE_LIMIT * 2 // 3: head = head[:ISSUE_LIMIT * 2 // 3] + cut
        return head + _LOG_TITLE + cut + run_log[len(head) + len(_LOG_TITLE) + len(cut) - ISSUE_LIMIT:]

    def link(self, note: str) -> str:
        """GitHub's page for a new issue, filled in with as much as a link holds; the player pastes the rest, which is copied for them."""
        note, build = _clean_note(note), self.facts.get("Build", "not known")
        place = self.facts.get("Crashed in", "").removesuffix(_WINDOWS_SAYS)
        title = f"Crash in {place}" if place else self.what.rstrip(".") if self.crashed else (note.splitlines() or ["A problem"])[0]
        facts = [("What", self.what), ("Where", self.where), ("When", self.facts.get("Time", "")), ("Mods", self.facts.get("Mods", "")), ("Graphics card", self.graphics), ("Build", build)]
        for callers, letters in ((8, 500), (8, 200), (4, 80), (0, 0)):
            body = "\n".join([*([note[:letters], ""] if note[:letters] else []), "```", *(f"{name}: {value}"[:120] for name, value in facts if value), *crashed_stack(self.text)[:callers],
                              "```", "", "Full report (already copied: click under this line and press Ctrl+V):", ""])
            link = NEW_ISSUE + "?" + urlencode({"title": f"{title[:90 if letters else 40]}, build {build[:20]}", "body": body}, quote_via=quote)
            if len(link) <= LINK_LIMIT: break
        return link


def is_crash(code: int) -> bool:
    code &= 0xFFFFFFFF
    return code >= 0x80000000 and code not in NOT_CRASHES


def in_words(code: int) -> str:
    return CODES.get(code & 0xFFFFFFFF, f"Windows closed it with code 0x{code & 0xFFFFFFFF:08X}.")


def folder_of(executable: Path) -> Path | None:
    data = gamedata_of(executable.parent)
    return data / FOLDER if data else None


def ours(path: Path, folder: Path | None) -> bool:
    """A report of this game: the name comes from a command line or another program, and `finish` writes to the file."""
    return folder is not None and folder.is_dir() and bool(_NAME.fullmatch(path.name)) and path.is_file() and os.path.samefile(path.parent, folder)


def _read(path: Path) -> str:
    try: return path.read_text(encoding="utf-8", errors="replace")
    except OSError: return ""  # (held for a moment: it is read again when it is shown)


def latest(folder: Path, since: float, hidden: bool = False) -> Path | None:
    """The newest report written after `since` (time.time()), of the game on the screen or of a `--hidden` run."""
    found = [p for p in folder.glob("crash-*.txt") if _NAME.fullmatch(p.name) and p.stat().st_mtime >= since
             and ("Hidden run" in _facts(_read(p))) == hidden]
    return max(found, key=lambda p: p.stat().st_mtime, default=None)


def drop_second(path: Path, made: Path | None) -> bool:
    """The watcher's report of the crash that `made` (from_exit_code) tells of already, come too late: it goes, one crash is one report."""
    if made is None or not made.is_file() or not ours(path, made.parent) or os.path.samefile(path, made) or abs(path.stat().st_mtime - made.stat().st_mtime) > 30: return False
    if _OUTSIDE not in _read(path) or "(seen by the launcher" not in _read(made): return False  # (the game's own report is another crash's)
    _remove(path); _remove(path.with_suffix(".log"))
    return True


def of_run(executable: Path, code: int, since: float, hidden: bool = False) -> Path:
    """The report of the run that started at `since` and ended with `code`: the game's (or its watcher's), else one from the exit code."""
    folder = folder_of(executable)
    return (folder and latest(folder, since, hidden)) or from_exit_code(executable, code, since, hidden)


def from_exit_code(executable: Path, code: int, since: float = 0.0, hidden: bool = False) -> Path:
    """A report for a crash the game had no chance to write down."""
    return _start(executable, "crash", f"Exception: 0x{code & 0xFFFFFFFF:08X} (seen by the launcher: Windows ended the game before it could write more)\n" + "Hidden run: yes\n" * hidden,
                  since, not hidden)


def of_problem(executable: Path) -> Report:
    """Report a problem (low fps, a bug): the last run's log as a report. The last run crashed: its crash report."""
    if (folder := folder_of(executable)) and (run_log := folder.parent / "last_run.log").is_file() and (crash := latest(folder, run_log.stat().st_mtime - 5)): return finish(crash)
    path = _start(executable, "problem", ""); text = _join(path)
    for old in sorted(path.parent.glob("problem-*.txt"))[:-KEEP]: _remove(old)
    return Report(path, text, _facts(text))


def _start(executable: Path, kind: str, facts: str, since: float = 0.0, with_log: bool = True) -> Path:
    folder = folder_of(executable)
    if folder is None: raise FileNotFoundError(executable.parent / "gamedata")
    folder.mkdir(exist_ok=True)
    now = datetime.datetime.now().astimezone()
    path = folder / f"{kind}-{now:%Y-%m-%d_%H-%M-%S}.txt"
    stamp = read_build_stamp(executable) or {}
    path.write_text(f"SKATE 3 COMMUNITY EDITION {kind.upper()} REPORT\n"
                    f"Build: {stamp.get('build_id') or 'not known'}\n"
                    f"Time: {now:%Y-%m-%d %H:%M:%S} (UTC {now.astimezone(datetime.timezone.utc):%Y-%m-%d %H:%M:%S})\n" + facts, encoding="utf-8")
    run_log = folder.parent / "last_run.log"  # (a hidden run has none; one from before this run is the last session's)
    if with_log and run_log.is_file() and run_log.stat().st_mtime >= since: shutil.copyfile(run_log, path.with_suffix(".log"))
    return path


def finish(path: Path) -> Report:
    """The game's two files as one, without personal details; one that is finished already is only read."""
    text = _join(path)
    for other in path.parent.glob("crash-*.log"):  # left by a crash whose window never came up
        try:
            if _NAME.fullmatch(other.with_suffix(".txt").name) and other.with_suffix(".txt").is_file(): _join(other.with_suffix(".txt"))
        except OSError as exc: log.warning("Could not finish %s: %s", other.name, exc)  # (never in the way of the new one)
    for old in sorted(p for p in path.parent.glob("crash-*.txt") if _NAME.fullmatch(p.name))[:-KEEP]: _remove(old)
    return Report(path, text, _facts(text))


def _facts(text: str) -> dict[str, str]:
    return dict(line.split(": ", 1) for line in itertools.takewhile(lambda line: ": " in line, text.splitlines()[1:]))


def _join(path: Path) -> str:
    text, run_log = path.read_text(encoding="utf-8", errors="replace"), path.with_suffix(".log")
    if _LOG_TITLE not in text:
        written = path.stat().st_mtime
        raw, names = [], set()
        try:
            raw = retry(run_log.read_bytes).decode("utf-8", "replace").splitlines()  # (a virus scanner may hold it for a moment)
            lines = clean_log(raw, names) or "(it was empty)"
        except FileNotFoundError: lines = "(there was none)"
        text = f"{_with_mods(path, _without_folders(text), raw, names).rstrip()}\n\n{_LOG_TITLE}\n{lines}\n"
        part = path.with_suffix(".part")
        try: part.write_text(text, encoding="utf-8"); os.utime(part, (written, written)); retry(os.replace, part, path)  # (the crash's time: `latest` goes by it)
        except OSError as exc: log.warning("Could not write %s: %s", path.name, exc); return text  # (a full disk: the window still shows it)
    _remove(run_log)
    return text


def _remove(file: Path) -> None:
    try: retry(lambda: file.unlink(missing_ok=True))
    except OSError as exc: log.warning("Could not remove %s: %s", file.name, exc)  # (tried again with the next report)


# ---- what the player added to the game, from the packs in its folders (there before the game writes any line about them) and from its log (what
# was in use). The folders: backend/runtime.py's sync_* and the packs' readers in tools/deck_viewer.
PACKS = {"plugins": "plugin", "cosmetics": "models", "tricks": "trick pack", "challenges": "challenges", "hd_textures": "HD textures", "replay_fx": "replay effects",
         "weather": "weather pack", "clouds": "clouds pack", "plants": "plants pack", "christmas": "Christmas pack", "tas": "TAS"}
_FONTS = (".ttf", ".otf", ".ttc", ".otc", ".woff", ".woff2")
_SHOWN = 12
_MOD = re.compile(r"MOD (?P<mod>[\w.-]+) (?P<did>\S+ loaded|is switched off|switched on|switched off)( \(the launcher's setting\))?")
_USED = re.compile(rf"{_MOD.pattern}$|CONFIG mod (?P<key>\w+) (?P<set>on|off)$|PLUGIN \".*\" \S* ?\((?P<plugin>[^()]+)\) from |"
                   r"PLAYTEST arguments: .*\"--map\" \"(?P<given>[^\"]+)\"|LAST_POSITION start map (?P<last>.+) \(last skated there\)|"
                   r"TRAVEL next map=(?P<next>[^ ].*?) id=.* scene=0 |CUSTOM_MAP (?P<map>.+?) '.*': sky |(?P<world>WORLD \S+ stream=)|HOST_SKY loaded sky (?P<sky>.+)|"
                   r"CUSTOM_COSMETICS \".*\": its (?:own|wear style's) mesh (?P<mesh>.+?), \d+ vertices|"
                   r"ONLINE custom item:? (?P<item>[0-9a-f]{8})(?: from this| received|: .* is 0x)")


def _packs(data: Path) -> list[tuple[str, str]]:
    """(kind, id and version) of every pack in the game's folders; a damaged one by its folder's name."""
    found = []
    for folder, kind in PACKS.items():
        root = data / folder
        try: packs = [p for p in (root, *sorted(root.iterdir())) if (p / "info.json").is_file() or p != root and (p / "mod").is_dir()]
        except FileNotFoundError: continue
        except OSError: found.append((kind, "(the folder could not be read)")); continue
        for pack in packs:
            try:
                with open(pack / "info.json", "rb") as f: info = json.loads(f.read(8 << 20))
                name, version = (value if isinstance(value := info.get(key), (str, int, float)) else "" for key in ("id", "version"))
                found.append((kind, f"{name or pack.name} {version}"))
            except (OSError, ValueError, AttributeError, RecursionError): found.append((kind, f"{pack.name} (info.json cannot be read)"))
    try: found += [("font", f.name) for f in sorted((data / "fonts").iterdir()) if f.suffix.lower() in _FONTS]
    except OSError: pass
    return found


def _with_mods(path: Path, text: str, run_log: list[str], names: set[str]) -> str:
    """The report with its last facts: what was added, what of it is in the crashed stack, the game's own mods, the tools that sat in it."""
    def clean(name: str) -> str:
        line = " ".join("".join(c if c.isprintable() else " " for c in name).split())
        return _without_names(_without_folders(line), names)[:80]

    def custom(at: str) -> str:
        file = re.split(r"[\\/]", at)[-1]
        return "" if file.lower().endswith((".skate", ".big", ".s3cm", ".s3demo")) else re.sub(r"\.(blend|s3map)$", "", file, flags=re.IGNORECASE)
    data, facts, new = path.parent.parent, _facts(text), []
    if "Exception" in facts and "Crashed in" not in facts and (place := _logged_place(run_log) or _windows_place(path, facts)):
        facts["Crashed in"] = place; new.append(f"Crashed in: {place}")
    in_play, sky, switched, chosen, plugins, meshes, items = "", "", {}, {}, set(), {}, set()
    for line in run_log:
        if not (m := _USED.match(line)): continue
        if m["mod"]: switched[m["mod"]] = m["did"].endswith((" loaded", " on"))
        elif m["key"]: chosen[m["key"].replace("_", "-")] = m["set"] == "on"
        elif m["plugin"]: plugins.add(m["plugin"])
        elif at := m["given"] or m["last"] or m["next"]: in_play = custom(at)
        elif m["map"]: in_play = m["map"]
        elif m["world"]: in_play = ""
        elif m["sky"]: sky = re.split(r"[\\/]", m["sky"])[-1]
        elif m["mesh"]: meshes[m["mesh"]] = None
        elif m["item"]: items.add(m["item"])
    switched = switched or chosen  # (config.ini's word, until the game has started its mods; one without its pack is never started)
    packs = _packs(data)
    plugins |= {name.partition(" ")[0] for kind, name in packs if kind == "plugin"}
    added = [(kind, clean(name) + (" (switched off)" if kind == "plugin" and switched.get(name.partition(" ")[0]) is False else "")) for kind, name in packs]
    if in_play: added.insert(sum(kind == "plugin" for kind, _ in added), ("custom map", clean(in_play)))
    if sky and not (data / "cache/files/modding/data/graphics-overhaul/skies" / sky).is_file(): added.append(("custom sky", clean(sky)))  # (not one that ships with the game)
    added += [("model files in use", clean(mesh)) for mesh in meshes if mesh not in ("mesh.glb", "skin.glb")]  # (what another player's is called)
    if items: added.append(("other players' custom items", f"({len(items)})"))
    shown = "; ".join(f"{kind} {', '.join(name for _, name in group)}" for kind, group in itertools.groupby(added[:_SHOWN], key=lambda one: one[0]))
    if len(added) > _SHOWN: shown += f"; and {len(added) - _SHOWN} more (all under MODS)"
    late = "" if time.time() - path.stat().st_mtime < 600 else f" (as found on {datetime.date.today()}, not at the crash)"
    new.append(f"Mods: {(shown or 'none') + late if added or run_log else 'not known'}")
    through = dict.fromkeys(clean(m[1]) for at in (facts.get("Crashed in", ""), *crashed_stack(text)) if (m := _PLUGIN.match(at)))
    if through: new.append(f"Crash went through: plugin {', '.join(through)}")
    if switched: new.append(f"Built-in mods on: {', '.join(sorted(mod for mod, on in switched.items() if on and mod not in plugins)) or 'none'}")
    loaded = text.partition("\nLOADED FILES")[2].lower()
    if tools := dict.fromkeys(name for file, name in OVERLAYS.items() if f"\n  {file} " in loaded): new.append(f"Also loaded: {', '.join(tools)}")
    lines = text.rstrip().splitlines(); at = 1 + len(_facts(text)); lines[at:at] = new
    if len(added) > _SHOWN: lines += ["", "MODS", *(f"  {kind} {name}" for kind, name in added)]
    return "\n".join(lines)


def crashed_stack(text: str) -> list[str]:
    """`file+0x...` of the crashed thread, the newest first; of the game's main one when it stopped answering."""
    stack = re.search(r"^STACK OF THE CRASHED THREAD.*\n((?: +\d+  .*\n?)+)", text, re.MULTILINE) or \
        re.search(r"^ +thread \d+ \(the game's main thread\)\n((?: +\d+  .*\n?)+)", text, re.MULTILINE)
    return re.findall(r"^ +\d+  (.+)$", stack[1] if stack else "", re.MULTILINE)


# The game writes this line before its report, which it may not get to with its memory damaged. (A plugin's pack is not in it: Windows' record.)
_LOGGED = re.compile(r"CRASH code=0x[0-9A-Fa-f]+ in (?![?]|plugin\.dll)(.+\+0x[0-9A-Fa-f]+) thread=\d+", re.IGNORECASE)


def _logged_place(run_log: list[str]) -> str:
    return next((m[1] for line in run_log if (m := _LOGGED.match(line))), "")


# ---- Windows' own record of a crash it ended at once: "Application Error" in the event log Application, written a moment after it
def _windows_events(crash: datetime.datetime) -> list[list[str]]:
    """The values of each such event within a minute of `crash` (UTC), the newest first, in the order Windows gives them (it named them only
    later): 0 the program, 3 the file, 6 the code, 7 the place in it, 10 and 11 the paths of both."""
    first, last = (f"{crash + datetime.timedelta(minutes=m):%Y-%m-%dT%H:%M:%S}.000Z" for m in (-1, 1))
    query = f"*[System[Provider[@Name='Application Error'] and (EventID=1000) and TimeCreated[@SystemTime>='{first}' and @SystemTime<='{last}']]]"
    try: got = subprocess.run([Path(os.environ.get("SystemRoot", r"C:\Windows"), "System32", "wevtutil.exe"), "qe", "Application", f"/q:{query}", "/rd:true", "/c:20", "/f:xml", "/uni:true"],
                              stdin=subprocess.DEVNULL, capture_output=True, timeout=2, creationflags=getattr(subprocess, "CREATE_NO_WINDOW", 0)).stdout
    except (OSError, subprocess.SubprocessError) as exc: log.warning("Windows' own record could not be read: %s", exc); return []
    return [[html.unescape(value) for value in re.findall(r"<Data\b[^>]*?(?:/>|>([^<]*)</Data>)", event)] for event in got.decode("utf-16", "replace").split("</Event>")[:-1]]


def _windows_place(path: Path, facts: dict[str, str]) -> str:
    code, when = re.match(r"0x([0-9A-Fa-f]{8})", facts["Exception"]), re.search(r"\(UTC (\d{4}-\d\d-\d\d \d\d:\d\d:\d\d)\)", facts.get("Time", ""))
    if not code or not when: return ""
    crash = datetime.datetime.fromisoformat(when[1] + "+00:00")
    for _ in range(4):
        for event in _windows_events(crash):
            try:
                if not event[0].lower().startswith("skate") or int(event[6], 16) != int(code[1], 16) or not os.path.samefile(os.path.dirname(event[10]), path.parents[2]): continue
                file, offset = Path(event[11]), int(event[7], 16)
            except (IndexError, ValueError, OSError): continue  # (another copy's, one that is gone, or not as expected)
            if event[3].lower() == "unknown": return f"0x{offset:016X} (in no loaded file){_WINDOWS_SAYS}"
            name = f"{file.parents[1].name}\\{file.name}" if file.name.lower() == "plugin.dll" and len(file.parents) > 2 else event[3]
            return f"{name}+0x{offset:X}{_WINDOWS_SAYS}"
        if time.time() > crash.timestamp() + 4: break  # (it would be there by now)
        time.sleep(0.4)
    return ""


# ---- personal details: no player's name, chat, lobby code or server, no folder of this PC, not its Windows user's name, and nothing a player
# typed. (The names of what was added to the game stay: they say what to look at.) The game writes one line at a time, each with its kind in
# capitals first. Only the kinds in _TECHNICAL, which tell of the PC, the renderer, loading, the simulation and what was added, keep their
# words; of the others at most the kind stays. So a line a later version adds is left out until somebody has looked at it, and so is the rest
# of one that two threads wrote at once.
_OUT = "(left out)"
_TECHNICAL = re.compile(r"(GPU\w*|VULKAN|SHADER_\w+|SEALED_SHADERS|TEXTURE_LIMITS|PIPELINE_LIBRARIES|RAY_TRACING|ROBUST_BUFFERS|FULLSCREEN_EXCLUSIVE|PRESENT_MODE|"
                        r"RENDER\w*|FRAME_\w+|LOADING|LOAD_\w+|LIVE_UPLOAD|LIVE_SWAP|MAP_(VARIANT|CULL|BEND|TEX|RESIDENCY|ISLANDS)|STREAM_\w+|NATIVE_\w+|RETAIL_\w+|"
                        r"SKATE(1|2|_IT)_\w+|WORLD\w*|WATER_\w+|PROGRAM_CENSUS|PROXY_\w+|REFLECTION_PROBES|LAMP_\w+|HDR|HOST_SKY|WEATHER|CLOUDS|PLANTS|CHRISTMAS|"
                        r"POST_EFFECTS|PICTURE_BLOOM|AMBIENT_OCCLUSION|UI_TEXTURES|AUDIO_ENGINE|AUDIO_REGIONS|AEMS_\w+|COLLISION_AUDIO|MISSION_(ENTRY|HULLS|NPCS|CATALOG)|"
                        r"LIVING_WORLD\w*|DMO_\w+|DROPPER|CAS_(SOURCES|PARTS|SET|LIST)|MARQUEE_\w+|FOREIGN_\w+|CUSTOM_COSMETICS|CUSTOM_MAP|HD_TEXTURES|TRICK_PACK|CHARACTER_TEXTURES|PLUGIN|PROFILE_SAVE|"
                        r"LAST_POSITION|SPEED|STATE|STATE_SEQUENCE|RESPAWN|CONTACTS_ENGINE|SURFACES?|SCORE|VIEWER|CONFIG|PLAYTEST|TRAVEL|SHUTDOWN|CRASH|ERROR|WARNING)(?=[ :]|$)|"
                        r"FE (class|map|Screen|Game)|Skate 3 Native |Camera: |Camera shake: |Dynamic bodies=|device=|$")
_KINDS = "PARTY_PLAY|PARK|DEMO|DEMO_EDITOR|REPLAY|REPLAY_EDITOR|PB_GHOST|PB_LEADERBOARD|SKATER_SETUPS|MAGAZINE|MOD|TAS|MUSIC|CHALLENGE_MAKER|DISCORD"
_PRIVATE = re.compile(rf"ONLINE\w*|(?<![A-Z_])({_KINDS})\b")  # (anywhere in a line: the kind alone still says what went on)
_TYPED = r"online_\w+|controller_profile|ps3_files|blender|skaterxl_maps"  # settings with a typed name or a folder
_ONLINE_KEPT = re.compile(r"ONLINE (disconnected \(kind \d+, code \d+\)|matchmaking result \d+|physics: .*|tournaments: .*|custom items: .*|custom item: [0-9a-f]{8} (from this game's cache|received and checked)|custom item [0-9a-f]{8}|sign-in cancelled.*|"
                          r"\d+ other game\(s\) to join.*|asking the server to start.*|joining by lobby code|the player (signed out|quit).*|the session is .*|"
                          r"challenge option \d+ = \d+|a player waits to join.*|sent the challenge's state.*|chat prompt \w+)")
_ONLINE_NAMED = [(re.compile(pattern), told) for pattern, told in (
    (r"ONLINE signed in as (?P<name>.+)", "ONLINE signed in"),
    (r"ONLINE connecting to \S+ as (?P<name>.+) \(build .*", "ONLINE connecting"),
    (r"ONLINE chat \[(?P<name>.*?)\]: .*", "ONLINE a chat line came"),
    (r"ONLINE chat (sent|line not sent): .*", "ONLINE a chat line was sent"),
    (r"ONLINE look of (?P<name>.+?): .*", "ONLINE a player's look"),
    (r"ONLINE custom items of (?P<name>.+): \d+", "ONLINE a player's custom items"),
    (r"ONLINE (?P<name>.+) has joined.*", "ONLINE a player has joined"),
    (r"ONLINE (?P<name>.+) (has left|was kicked|lost connection).*", "ONLINE a player has left"),
    (r"ONLINE joined game \d+ .*", "ONLINE joined a game"),
)]
# a path from its drive or its \\server on, up to a quote, a colon, the line's end or the next path
_PATH = re.compile(r'(?:[A-Za-z]:[\\/]|\\\\[^\\/\s"]+[\\/])(?:(?![A-Za-z]:[\\/])[^"<>|*?:\r\n])*')
_PLAYERS_FILE = re.compile(r".*(\.(?:s3demo|s3tas|s3replay|sceskater|mp4|png|jpe?g|webp|gif))\b", re.IGNORECASE)  # (named by the player)


def _without_folders(text: str) -> str:
    def last(path: re.Match) -> str:
        parts = re.split(r"[\\/]+", path[0].rstrip("\\/"))
        if len(parts) < 2 or parts[-2].lower() == "users": return "(folder)"
        return "(folder)\\" + _PLAYERS_FILE.sub(r"(file)\1", parts[-1])
    return _PATH.sub(last, text)


def _without_names(text: str, names: set[str]) -> str:
    # (a name of one or two letters stays where a line shows it without saying so: it would take half the words with it)
    for name in sorted((n for n in names if len(n) > 2 and n != "(unset)"), key=len, reverse=True): text = re.sub(rf"(?<!\w){re.escape(name)}(?!\w)", "(player)", text)
    if len(user := getpass.getuser()) > 2: text = re.sub(rf"(?<!\w){re.escape(user)}(?!\w)", "(user)", text, flags=re.IGNORECASE)
    return text


def _clean_note(note: str) -> str: return _without_names(_without_folders(note.strip()), set())


def _clean_line(line: str, names: set[str]) -> str:
    if _MOD.fullmatch(line): return line
    if private := _PRIVATE.search(line):
        rest, told = line[private.start():], f"{private[0]} {_OUT}"
        if private[0].startswith("ONLINE"):
            for pattern, words in _ONLINE_NAMED:
                if match := pattern.fullmatch(rest): names.add(match.groupdict().get("name") or ""); told = words; break
            else:
                if kept := _ONLINE_KEPT.match(rest): told = kept[0]
        return _clean_line(line[:private.start()], names) + told if private.start() else told
    if not _TECHNICAL.match(line): return _OUT if line else line
    if settings := re.search(r"\bonline_name (.+?), online_server ", line):
        names.add(settings[1])
        line = re.sub(r"\bonline_name .+?, online_server .+?, online_challenge .+?(?=, pad_poll_hz |$)", f"online_name {_OUT}, online_server {_OUT}, online_challenge {_OUT}", line)
    if line.startswith("CONFIG "):  # (up to the setting that follows it in the game's line, playtest_config.hpp: the value can hold a comma)
        line = re.sub(r", (controller_profile|ps3_files) (?!\(unset\)(?:,|$)).*?(?=, (?:pad_trace|v10_bounce_pop) |$)", rf", \1 {_OUT}", line)
    if saved := re.search(rf"\b({_TYPED}) = (.*) saved$", line):
        if saved[1] == "online_name": names.add(saved[2])
        line = f"{line[:saved.start()]}{saved[1]} = {_OUT} saved"
    if line.startswith("PLAYTEST arguments:"):
        return _without_folders(re.sub(r'("--(?:online-[a-z-]+|discord-join|controller-profile)") "(?!--)[^"]*"', rf'\1 "{_OUT}"', line))
    if not line.startswith(("GPU", "SHADER_", "SCORE")):  # what stands in quotes was typed (a card's, a shader's or a trick's name was not)
        line = re.sub(r"""(?<!\w)'.+'(?!\w)|".+\"""", "(text)", line)
    return _without_folders(line)


def clean_log(lines: list[str], names: set[str] | None = None) -> str:
    """The log without personal details; `names` takes the players' names that stood in it."""
    names = set() if names is None else names
    lines = [_clean_line(line, names) for line in lines]  # (all of them, before the middle goes: a name may stand there alone)
    kept: list[str] = []
    for line, run in itertools.groupby(lines):  # the same line over and over (most often: left out): once, with its count
        n = len(list(run)); kept.append(line if n == 1 or not line else f"{line} x{n}")
    lines = kept
    if len(lines) > HEAD + TAIL: lines[HEAD:-TAIL] = ["", f"... {len(lines) - HEAD - TAIL} lines left out here ...", ""]
    return _without_names("\n".join(lines), names)
