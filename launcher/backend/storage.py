from __future__ import annotations

import json
import os
import shutil
import tempfile
import time
from pathlib import Path
from typing import Any, Callable

from .errors import ValidationError
from .locking import data_lock


def retry(function: Callable, *args, attempts: int = 10, delay: float = 0.2):
    """Antivirus scanners hold a fresh exe, or a file of a fresh folder, for a moment, and the window reads the launcher's own files while a
    worker writes them: try again before giving up."""
    for attempt in range(attempts):
        try:
            return function(*args)
        except PermissionError:
            if attempt == attempts - 1:
                raise
            time.sleep(delay)


def read_json(path: Path, default: Any) -> Any:
    if not path.exists():
        return default
    try:
        with retry(path.open, "r", -1, "utf-8") as stream:
            return json.load(stream)
    except (OSError, json.JSONDecodeError) as exc:
        backup = path.with_suffix(path.suffix + ".corrupt")
        try:
            shutil.copy2(path, backup)
        except OSError:
            pass
        raise ValidationError(f"Cannot read {path.name}; a copy was preserved at {backup.name}: {exc}") from exc


def atomic_write_json(path: Path, value: Any) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    fd, name = tempfile.mkstemp(prefix=f".{path.name}.", suffix=".tmp", dir=path.parent)
    try:
        with os.fdopen(fd, "w", encoding="utf-8", newline="\n") as stream:
            json.dump(value, stream, indent=2, ensure_ascii=False, sort_keys=True)
            stream.write("\n")
            stream.flush()
            os.fsync(stream.fileno())
        retry(os.replace, name, path)
    except Exception:
        try:
            os.unlink(name)
        except OSError:
            pass
        raise


def mutate_json(path: Path, default: Any, mutator: Any) -> Any:
    with data_lock(path):
        value = read_json(path, default)
        result = mutator(value)
        atomic_write_json(path, value)
        return result

