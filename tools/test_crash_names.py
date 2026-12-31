"""==== crash report ==== tools/crash_names.py: an address in a report gets the name of the function it is in, from the build's own map only."""
from __future__ import annotations

import contextlib
import gzip
import io
import sys
import tempfile
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import crash_names

MAP = """ skate 3

 Timestamp is 6954a1b2 (Wed Dec 31 04:09:22 2026)

 Preferred load address is 0000000140000000

  Address         Publics by Value              Rva+Base               Lib:Object

 0000:00000000       __ImageBase                0000000140000000     <linker-defined>
 0001:00000000       main                       0000000140001000 f   main.cpp.obj
 0001:00000500       ?tick@Session@online_play@@QEAAXXZ 0000000140001500 f   main.cpp.obj

 Static symbols

 0001:00000900       ?draw@?A0x1234@@YAXXZ      0000000140001900 f   vk.cpp.obj
"""
REPORT = "HEAD\nBuild: 42\nProgram made: 6954A1B2\n   0  igvk64.dll+0x1510\n   1  skate 3.exe+0x1510\n   2  skate 3.exe+0x1000\n   3  skate 3.exe+0x1A00\n"


class Names(unittest.TestCase):
    def run_tool(self, report: str, packed: bool) -> str:
        with tempfile.TemporaryDirectory() as folder:
            text, names = Path(folder) / "r.txt", Path(folder) / ("m.map.gz" if packed else "m.map")
            text.write_text(report); names.write_bytes(gzip.compress(MAP.encode()) if packed else MAP.encode())
            sys.argv = ["crash_names.py", str(text), str(names)]
            with contextlib.redirect_stdout(io.StringIO()) as out: crash_names.main()
            return out.getvalue()

    def test_names(self):
        for packed in (False, True):
            out = self.run_tool(REPORT, packed)
            self.assertIn("igvk64.dll+0x1510\n", out)
            self.assertIn("skate 3.exe+0x1510  online_play::Session::tick +0x10\n", out)
            self.assertIn("skate 3.exe+0x1000  main +0x0\n", out)
            self.assertIn("draw +0x100\n", out)

    def test_another_builds_map_is_refused(self):
        with self.assertRaises(SystemExit): self.run_tool(REPORT.replace("6954A1B2", "00000001"), False)


class Private(unittest.TestCase):
    """A report leaves the PC only by the player's own hand: in the game, one file writes it and nothing else knows where it is."""

    def test_nothing_else_in_the_game_knows_the_folder(self):
        repo = Path(__file__).resolve().parents[1]
        know = {f.relative_to(repo).as_posix() for part in ("tools/deck_viewer", "viewer", "online", "replay", "modding", "tas", "assets", "renderer/src", "renderer/include", "src", "include", "plugins", "missions")
                for f in (repo / part).rglob("*") if f.suffix in (".cpp", ".hpp", ".h") and b"crash-reports" in f.read_bytes()}
        self.assertEqual(know, {"tools/deck_viewer/main.cpp", "tools/deck_viewer/crash_report.hpp", "tools/deck_viewer/crash_report_tests.cpp"})

    def test_what_writes_it_opens_no_connection(self):
        code = (Path(__file__).resolve().parent / "deck_viewer/crash_report.cpp").read_text(encoding="utf-8").lower()
        for word in ("winhttp", "wininet", "winsock", "ws2_", "socket", "http", "curl", "pipe", "online", "minidump"): self.assertNotIn(word, code)


if __name__ == "__main__":
    unittest.main()
