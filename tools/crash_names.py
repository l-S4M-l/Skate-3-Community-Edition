#!/usr/bin/env python3
"""==== crash report ==== Puts the functions' names into a player's crash report: every `skate 3.exe+0x...` gets the function it is in.

    python tools/crash_names.py REPORT.txt [MAP]

MAP: the build's own list of addresses, which the linker writes beside the exe (skate 3.map). tools/make_playtest.py keeps the one of every
build it packs in local/crash-maps, and without MAP the one of the report's build is taken. The report is not changed: the text with the names
goes to the output. docs/CRASH_REPORTS.md.
"""
from __future__ import annotations

import bisect
import ctypes
import gzip
import re
import sys
from pathlib import Path

REPO = Path(__file__).resolve().parents[1]


def read_map(path: Path) -> tuple[str, list[int], list[str]]:
    """(the program's stamp, addresses from its start in order, their names)"""
    text = (gzip.open(path, "rb").read() if path.suffix == ".gz" else path.read_bytes()).decode("latin-1")
    stamp = re.search(r"Timestamp is ([0-9a-fA-F]+)", text)
    base = re.search(r"Preferred load address is ([0-9a-fA-F]+)", text)
    if not stamp or not base: raise SystemExit(f"{path} is not a linker's map")
    start = int(base[1], 16)
    found = sorted({int(at, 16) - start: name for name, at in re.findall(r"^ [0-9a-f]{4}:[0-9a-f]{8}\s+(\S+)\s+([0-9a-f]{16}) f ", text, re.MULTILINE)}.items())
    return stamp[1].upper().rjust(8, "0"), [at for at, _ in found], [name for _, name in found]


def plain(name: str) -> str:
    """?tick@Session@online_play@@QEAAXXZ -> online_play::Session::tick"""
    out = ctypes.create_string_buffer(4096)
    return out.value.decode("latin-1") if ctypes.windll.dbghelp.UnDecorateSymbolName(name.encode("latin-1"), out, len(out), 0x1000) else name  # UNDNAME_NAME_ONLY


def named(report: str, addresses: list[int], names: list[str]) -> str:
    def add(match: re.Match) -> str:
        at = int(match[1], 16)
        i = bisect.bisect_right(addresses, at) - 1
        return match[0] + (f"  {plain(names[i])} +0x{at - addresses[i]:X}" if i >= 0 else "")
    return re.sub(r"\bskate[\w .-]*\.exe\+0x([0-9A-Fa-f]+)", add, report, flags=re.IGNORECASE)  # (GitHub names a release's skate.3.exe)


def main() -> int:
    if len(sys.argv) not in (2, 3): print(__doc__); return 2
    report = Path(sys.argv[1]).read_text(encoding="utf-8", errors="replace")
    build, made = re.search(r"^Build: (\w+)", report, re.MULTILINE), re.search(r"^Program made: ([0-9A-F]{8})", report, re.MULTILINE)
    path = Path(sys.argv[2]) if len(sys.argv) == 3 else REPO / "local/crash-maps" / f"{build[1] if build else 'none'}.map.gz"
    if not path.is_file(): raise SystemExit(f"no map of this build: {path}")
    stamp, addresses, names = read_map(path)
    if made and made[1] != stamp: raise SystemExit(f"{path.name} belongs to another build: the report's program was made {made[1]}, the map's {stamp}")
    print(named(report, addresses, names))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
