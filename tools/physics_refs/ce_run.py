"""Hidden scripted runs of the deck viewer and the per-tick record they leave (--tu3-words), for stock_gate.py and measure.py."""
import ctypes, glob, hashlib, os, re, shutil, struct, subprocess, sys, threading, time
from ctypes import wintypes
from pathlib import Path

REPO = Path(__file__).resolve().parents[2]
WORK = REPO / "local/physics-refs"  # ignored by git: exe copies, profiles, traces
BODY, PART = 44, 16
WORD_NAMES = {4: "position", 8: "velocity", 12: "spin", 16: "right", 20: "up", 24: "forward"}


PLAYED = ("skate 3.exe", "skate.3.exe", "skate3_deck_viewer.exe")  # started without --hidden, one of these is the user's game ("skate.3.exe": the release as GitHub names it)
TESTS = ("skate3_pop_lab.exe", "skate3.exe")  # test programs only: the pop runner, and the real game in unattended runs
# CE_RUN_WHILE_PLAYING=1, only on the user's own word: one run at a time next to their game, on the Intel chip, few compile threads.
BESIDE = os.environ.get("CE_RUN_WHILE_PLAYING") == "1"
INTEL = r"C:\Windows\System32\DriverStore\FileRepository\iigd_dch.inf_amd64_*\igvk64.json"
SMALL = {"SKATE3_MAP_PIPELINE_WORKERS": "2", "SKATE3_MAP_VARIANT_WORKERS": "1", "SKATE3_COMPILE_SLOTS": "1", "VK_LOADER_LAYERS_DISABLE": "~implicit~"}
FLOOR = 1.5  # GB of commit memory that a run beside the user's game always leaves free


class UserPlaying(Exception):
    pass


def game_processes():
    """(pid, name, command line) of every running game on this PC, with the runs of the Skate 2 port's test program.
    Asks Windows directly: a PowerShell for every check took 10 s and more on a busy PC."""
    k, nt, found = ctypes.WinDLL("kernel32"), ctypes.WinDLL("ntdll"), []
    k.OpenProcess.restype = wintypes.HANDLE
    k.CloseHandle.argtypes = [wintypes.HANDLE]
    k.QueryFullProcessImageNameW.argtypes = [wintypes.HANDLE, wintypes.DWORD, wintypes.LPWSTR, ctypes.POINTER(wintypes.DWORD)]
    nt.NtQueryInformationProcess.argtypes = [wintypes.HANDLE, ctypes.c_int, ctypes.c_void_p, wintypes.ULONG, ctypes.c_void_p]
    pids, used = (wintypes.DWORD * 16384)(), wintypes.DWORD()
    if not k.K32EnumProcesses(pids, ctypes.sizeof(pids), ctypes.byref(used)):
        raise OSError("Windows does not list the running programs")
    for pid in pids[:used.value // 4]:
        h = k.OpenProcess(0x1000, False, pid)  # PROCESS_QUERY_LIMITED_INFORMATION
        if not h:
            continue
        path, size = ctypes.create_unicode_buffer(1024), wintypes.DWORD(1024)
        k.QueryFullProcessImageNameW(h, 0, path, ctypes.byref(size))
        name = path.value.rsplit("\\", 1)[-1].lower()
        if name in PLAYED + TESTS or name.startswith("skate2_core-"):
            text = ctypes.create_string_buffer(65552)  # ProcessCommandLineInformation: a UNICODE_STRING, then its text
            bad = nt.NtQueryInformationProcess(h, 60, text, len(text), None)
            # an unreadable command line has no --hidden in it, so it counts as the user's game
            found.append((pid, name, "" if bad else text.raw[16:16 + struct.unpack_from("<H", text)[0]].decode("utf-16-le")))
        k.CloseHandle(h)
    return found


def is_the_users(process):
    """A game window somebody plays in: a real game program without --hidden (the test programs have no window)."""
    _, name, command = process
    return name.lower() in PLAYED and "--hidden" not in command


def running_unless_played():
    """The runs that take a slot. The test programs run for hours: they only take one beside the user's game."""
    running = game_processes()
    if BESIDE:
        return [p for p in running if not is_the_users(p)]
    if any(map(is_the_users, running)):
        raise UserPlaying("a game without --hidden is running: the user is playing, no test runs now")
    return [p for p in running if p[1] not in TESTS]


def free_commit_gb():
    """What Windows can still promise to programs. At 0 every program can crash, the user's game too."""
    status = (ctypes.c_ulonglong * 8)(64)  # MEMORYSTATUSEX: its size, then the page file's free bytes at 4
    if not ctypes.WinDLL("kernel32").GlobalMemoryStatusEx(status):
        raise OSError("Windows does not say how much memory is free")
    return status[4] / 2**30


def wait_for_slot(limit=1 if BESIDE else 2, patience=6 * 3600 if BESIDE else 3600, need=6.5 if BESIDE else 10):
    """No test run while the user plays; at most `limit` hidden runs on the whole PC, each started with `need` GB of commit memory free."""
    began = time.time()
    while True:
        running = running_unless_played()
        free = free_commit_gb()
        if len(running) < limit and free >= need:
            return
        if time.time() - began > patience:
            raise TimeoutError(f"{len(running)} hidden runs and {free:.1f} GB of free commit memory after {patience} s: {running}")
        time.sleep(5)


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
    (home / "private" / "cas").mkdir(parents=True, exist_ok=True)  # his own, empty: else he rides as the skater somebody's Edit Skater run left in the shared private/cas/record.txt
    return target


starting = threading.Lock()  # two of our own starts never take the same free slot


def watched(command, seconds, **how):
    """Runs a command of ours once a slot is free; stops it when it takes too long (-1) or when the user starts a game (UserPlaying)."""
    if BESIDE:
        how["env"] = {**(how.get("env") or os.environ), **SMALL, "VK_DRIVER_FILES": glob.glob(INTEL)[0]}
    with starting:
        wait_for_slot()
        p = subprocess.Popen(command, stdin=subprocess.DEVNULL, stderr=subprocess.STDOUT,
                             creationflags=subprocess.BELOW_NORMAL_PRIORITY_CLASS | subprocess.CREATE_NO_WINDOW, **how)
    began, lowest = time.time(), 99
    try:
        while time.time() - began < seconds:
            try:
                return p.wait(0.25 if BESIDE else 10)
            except subprocess.TimeoutExpired:
                lowest = free_commit_gb()
                if BESIDE and lowest < FLOOR:
                    break
                if not BESIDE:
                    running_unless_played()
        else:
            return -1
    finally:
        if p.poll() is None:
            p.kill()
            p.wait()
    print(f"stopped a run after {time.time() - began:.0f} s, only {lowest:.1f} GB of commit memory was left; again when there is room", flush=True)
    if how.get("stdout"):
        how["stdout"].seek(0)
        how["stdout"].truncate()
    return watched(command, seconds, **how)


def run(exe, map_name, args, out, seconds=300):
    """One hidden run of an installed exe into folder `out` (words.bin, log.txt). Returns the exit code."""
    out = Path(out)
    shutil.rmtree(out, ignore_errors=True)
    (out / "profile").mkdir(parents=True)
    env = {k: v for k, v in os.environ.items() if not k.startswith("SKATE3_") or k == "SKATE3_FILES" or "TRACE" in k}  # no other test hook from the shell
    command = [str(exe), "retail", map_name, "--physical-skater", "--hidden", "--mute-audio", "--no-controller", "--mods", "off",
               "--physics-mode", "easy", "--profile-dir", str(out / "profile"), "--career-progress-save", str(out / "career.s3host"),
               "--tu3-words", str(out / "words.bin"), "--state-hash", *map(str, args)]
    with open(out / "log.txt", "wb") as log:
        code = watched(command, seconds, cwd=Path(exe).parent, env=env, stdout=log)
    cut_to_script(out)
    return code


def cut_to_script(out):
    """Drops the ticks after the script: they belong to the few frames shown in real time, so a busy PC makes more or fewer of them."""
    done = re.search(r"SCRIPT_DONE ticks=\d+ \(lab ticks \d+\.\.(\d+)\)", (out / "log.txt").read_text(errors="replace"))
    words = out / "words.bin"
    if done and words.exists():
        words.write_bytes(words.read_bytes()[:max((t.end for t in ticks(words) if t.tick < int(done[1])), default=0)])


class Tick:
    """One tick of a --tu3-words file (tools/deck_viewer/tu3_words.hpp)."""
    __slots__ = ("tick", "state", "trucks", "before", "forces", "after", "contacts", "parts", "end")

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
        t.end = at
        yield t


if __name__ == "__main__":
    print(*game_processes() or ["no Skate process"], sep="\n")
    sys.exit()
