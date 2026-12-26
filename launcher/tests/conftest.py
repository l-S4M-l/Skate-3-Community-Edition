from __future__ import annotations

import base64
import ctypes
import json
import os
import time
import zipfile
from pathlib import Path
from typing import Callable

import pytest

from backend.services import Services

if os.name == "nt":
    ctypes.windll.kernel32.SetErrorMode(1)  # SEM_FAILCRITICALERRORS: no "Unsupported 16-Bit Application" box from the tests' fake games

PNG = base64.b64decode("iVBORw0KGgoAAAANSUhEUgAAAAEAAAABCAQAAAC1HAwCAAAAC0lEQVR42mNk+A8AAQUBAScY42YAAAAASUVORK5CYII=")


@pytest.fixture
def services(tmp_path: Path) -> Services:
    return Services.create(tmp_path)


@pytest.fixture
def hold_renames(monkeypatch) -> Callable:
    """hold_renames(held): a rename is refused, as while a virus scanner reads a file, whenever held(source) says so; no real waits."""
    def hold(held: Callable[[Path], bool]) -> None:
        real = os.replace
        def replace(source, target):
            if held(Path(source)): raise PermissionError(13, "Access is denied", str(source))
            real(source, target)
        monkeypatch.setattr(os, "replace", replace)
        monkeypatch.setattr(time, "sleep", lambda seconds: None)
    return hold


def make_sce(path: Path, mod_id: str = "test_mod", version: str = "1.0.0", dependencies: list[str] | None = None, conflicts: list[str] | None = None, unsafe: str | None = None) -> Path:
    info = {"id": mod_id, "name": mod_id.replace("_", " ").title(), "version": version, "type": "wasm", "dependencies": dependencies or [], "conflicts": conflicts or []}
    with zipfile.ZipFile(path, "w") as archive:
        archive.writestr("info.json", json.dumps(info)); archive.writestr("thumb.png", PNG); archive.writestr("mod/payload.bin", b"safe")
        if unsafe: archive.writestr(unsafe, b"bad")
    return path

