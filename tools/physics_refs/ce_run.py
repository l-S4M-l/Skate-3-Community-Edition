"""Hidden scripted runs of the deck viewer and the per-tick record they leave (--tu3-words), for stock_gate.py and measure.py."""
import hashlib, os, shutil, struct, subprocess, sys, time
from pathlib import Path

REPO = Path(__file__).resolve().parents[2]
WORK = REPO / "local/physics-refs"  # ignored by git: exe copies, profiles, traces
BODY, PART = 44, 16
WORD_NAMES = {4: "position", 8: "velocity", 12: "spin", 16: "right", 20: "up", 24: "forward"}


class UserPlaying(Exception):
    pass


def game_processes():
    """(pid, command line) of every running Skate process on this PC."""
    out = subprocess.run(["powershell", "-NoProfile", "-Command",
                          "Get-CimInstance Win32_Process -Filter \"Name like '%skate%.exe'\" | % { \"$($_.ProcessId)`t$($_.CommandLine)\" }"],
                         capture_output=True, text=True, check=True).stdout
    return [tuple(line.split("\t", 1)) for line in out.splitlines() if "\t" in line]


def running_unless_played():
    running = game_processes()
    if any("--hidden" not in line for _, line in running):
        raise UserPlaying("a game without --hidden is running: the user is playing, no test runs now")
    return running


def wait_for_slot(limit=2, patience=900):
    """No test run while the user plays; at most `limit` hidden runs on the whole PC."""
    began = time.time()
    while True:
        running = running_unless_played()
        if len(running) < limit:
            return
        if time.time() - began > patience:
            raise TimeoutError(f"{len(running)} hidden runs have been going for {patience} s: {running}")
        time.sleep(2)


def sha(*parts):
    h = hashlib.sha256()
    for p in parts:
        h.update(p if isinstance(p, bytes) else str(p).encode())
        h.update(b"\0")
    return h.hexdigest()[:12]


def install(exe):
    """A private copy of the exe in its own working folder: its own caches and saves, so two builds never read each other's."""
    exe = Path(exe)
    data = exe.read_bytes()
    home = WORK / ("exe-" + sha(data))
    target = home / "skate3_deck_viewer.exe"
    if not target.exists():
        home.mkdir(parents=True, exist_ok=True)
        part = target.with_suffix(".part")
        part.write_bytes(data)
        part.replace(target)
    return target


def watched(command, seconds, **how):
    """Runs a command of ours; stops it when it takes too long (-1) or when the user starts a game (UserPlaying)."""
    p = subprocess.Popen(command, stdin=subprocess.DEVNULL, stderr=subprocess.STDOUT,
                         creationflags=subprocess.BELOW_NORMAL_PRIORITY_CLASS | subprocess.CREATE_NO_WINDOW, **how)
    began = time.time()
    try:
        while time.time() - began < seconds:
            try:
                return p.wait(5)
            except subprocess.TimeoutExpired:
                running_unless_played()
        return -1
    finally:
        if p.poll() is None:
            p.kill()
            p.wait()


def run(exe, map_name, args, out, seconds=300):
    """One hidden run of an installed exe into folder `out` (words.bin, log.txt). Returns the exit code."""
    out = Path(out)
    shutil.rmtree(out, ignore_errors=True)
    (out / "profile").mkdir(parents=True)
    env = {k: v for k, v in os.environ.items() if not k.startswith("SKATE3_") or k == "SKATE3_FILES"}  # no test hooks from the shell
    command = [str(exe), "retail", map_name, "--physical-skater", "--hidden", "--mute-audio", "--no-controller", "--mods", "off",
               "--physics-mode", "easy", "--profile-dir", str(out / "profile"), "--career-progress-save", str(out / "career.s3host"),
               "--tu3-words", str(out / "words.bin"), "--state-hash", *map(str, args)]
    with open(out / "log.txt", "wb") as log:
        return watched(command, seconds, cwd=Path(exe).parent, env=env, stdout=log)


class Tick:
    """One tick of a --tu3-words file (tools/deck_viewer/tu3_words.hpp)."""
    __slots__ = ("tick", "state", "trucks", "before", "forces", "after", "contacts", "parts")

    def deck(self, word):  # three floats of the deck body after the step
        return struct.unpack_from("<3f", self.after, (6 * BODY + word) * 4)


def ticks(path):
    data = Path(path).read_bytes()
    at, size = 0, len(data)
    bodies, parts = 7 * BODY * 4, 24 * PART * 4
    while at < size:
        t = Tick()
        t.tick, t.state = struct.unpack_from("<2I", data, at)
        t.trucks = data[at + 8:at + 16]
        at += 16
        t.before = data[at:at + bodies]
        at += bodies
        n, = struct.unpack_from("<I", data, at)
        t.forces = data[at + 4:at + 4 + 28 * n]
        at += 4 + 28 * n
        t.after = data[at:at + bodies]
        at += bodies
        n, = struct.unpack_from("<I", data, at)
        t.contacts = data[at + 4:at + 4 + 40 * n]
        at += 4 + 40 * n
        t.parts = data[at:at + parts]
        at += parts
        if at > size:
            raise ValueError(f"{path}: cut short in tick {t.tick}")
        yield t


if __name__ == "__main__":
    print(*game_processes() or ["no Skate process"], sep="\n")
    sys.exit()
