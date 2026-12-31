"""==== crash reports ==== Crashes the running game on purpose: rips memory out from under it, to see that the launcher's crash window opens.

    python tools/crash_game.py [PID] [--share 25] [--seed 1]

Without PID: the one game that is open. --share is how much of its memory goes, in percent, in random 64 KB pieces (the same ones for the
same --seed and memory). What was not saved in the game is lost. The launcher test that does all of it by itself, hidden:
launcher/tests/test_real_crash.py.
"""
from __future__ import annotations

import argparse
import ctypes
import random
import subprocess
from ctypes import wintypes

PIECE = 64 * 1024
COMMITTED, PRIVATE, READ_WRITE, DECOMMIT = 0x1000, 0x20000, 0x04, 0x4000


class Region(ctypes.Structure):
    _fields_ = [("base", ctypes.c_uint64), ("allocation", ctypes.c_uint64), ("first_protect", wintypes.DWORD), ("partition", wintypes.DWORD),
                ("size", ctypes.c_uint64), ("state", wintypes.DWORD), ("protect", wintypes.DWORD), ("type", wintypes.DWORD), ("pad", wintypes.DWORD)]


kernel32 = ctypes.WinDLL("kernel32", use_last_error=True)
kernel32.OpenProcess.restype = wintypes.HANDLE
kernel32.VirtualQueryEx.argtypes = [wintypes.HANDLE, ctypes.c_uint64, ctypes.POINTER(Region), ctypes.c_size_t]
kernel32.VirtualQueryEx.restype = ctypes.c_size_t
kernel32.VirtualFreeEx.argtypes = [wintypes.HANDLE, ctypes.c_uint64, ctypes.c_size_t, wintypes.DWORD]
kernel32.QueryFullProcessImageNameW.argtypes = [wintypes.HANDLE, wintypes.DWORD, wintypes.LPWSTR, ctypes.POINTER(wintypes.DWORD)]
kernel32.CloseHandle.argtypes = [wintypes.HANDLE]


def pieces(process: int) -> list[tuple[int, int]]:
    """The game's own plain memory: not its program, its files, nor what it shares with the graphics card (those are other kinds)."""
    found, at, region = [], 0, Region()
    while kernel32.VirtualQueryEx(process, at, ctypes.byref(region), ctypes.sizeof(region)):
        if (region.state, region.type, region.protect) == (COMMITTED, PRIVATE, READ_WRITE):
            found += [(p, min(PIECE, region.base + region.size - p)) for p in range(region.base, region.base + region.size, PIECE)]
        at = region.base + region.size
    return found


def rip(pid: int, share: float, seed: int = 1) -> int:
    """Takes `share` percent of the game's memory away. Returns how many bytes went before it died."""
    process = kernel32.OpenProcess(0x1000 | 0x0400 | 0x0008, False, pid)  # its name, its memory's list, taking memory away
    if not process: raise OSError(f"no process {pid}, or not ours to touch")
    try:
        name, size = ctypes.create_unicode_buffer(1024), wintypes.DWORD(1024)
        kernel32.QueryFullProcessImageNameW(process, 0, name, ctypes.byref(size))
        if not name.value.rsplit("\\", 1)[-1].lower().startswith("skate"): raise ValueError(f"process {pid} is not the game: {name.value}")
        all_of_it = pieces(process)
        return sum(size for at, size in random.Random(seed).sample(all_of_it, max(1, round(len(all_of_it) * share / 100)))
                   if kernel32.VirtualFreeEx(process, at, size, DECOMMIT))
    finally:
        kernel32.CloseHandle(process)


def open_games() -> list[int]:
    lines = subprocess.run(["tasklist", "/fo", "csv", "/nh"], capture_output=True, text=True, errors="replace").stdout.splitlines()
    return [int(line.split('","')[1]) for line in lines if line.lower().startswith(('"skate 3.exe"', '"skate.3.exe"'))]


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("pid", type=int, nargs="?"); ap.add_argument("--share", type=float, default=25); ap.add_argument("--seed", type=int, default=1)
    a = ap.parse_args()
    games = [a.pid] if a.pid else open_games()
    if len(games) != 1: print(f"{len(games)} games are open: " + ("start one first" if not games else f"say which, {games}")); return 1
    print(f"took {rip(games[0], a.share, a.seed) / 1e6:.0f} MB away from the game")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
