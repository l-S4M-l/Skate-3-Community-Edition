"""A plugin mod's own page in the launcher: with a mod/launcher_page.py its pack has a button in the sidebar for as long as it is installed
(main_window.py _show_mod_pages). The file is code, so it must be signed as the mod's DLL is (backend/plugin_signing.py); it holds TITLE,
ICON (a name of icons.py) and page(folder), which makes the widget from the installed mod's folder (docs/MODDING.md "Plugin mods")."""
from __future__ import annotations

import logging
from pathlib import Path
from types import ModuleType

from PyQt5.QtWidgets import QWidget

from backend.plugin_signing import check_plugin_signature
from backend.plugins import unsigned_allowed
from .icons import PATHS

log = logging.getLogger(__name__)
PAGE = "launcher_page.py"


def written(folder: Path) -> int:
    """When an installed mod's page was written; 0: it has none."""
    try: return (folder / "mod" / PAGE).stat().st_mtime_ns
    except OSError: return 0


def load(folder: Path) -> tuple[str, str, QWidget] | None:
    """Its title, icon and widget; None when it is not signed or does not work (the log says why)."""
    path = folder / "mod" / PAGE; signature = path.with_name(PAGE + ".sig")
    try:
        code = path.read_bytes()
        why = check_plugin_signature(code, signature.read_bytes() if signature.is_file() else None, PAGE)
        if why and not unsigned_allowed():
            log.warning("The page of %s is not shown: %s", folder.name, why); return None
        module = ModuleType("launcher_page"); exec(compile(code, str(path), "exec"), module.__dict__)
        return str(module.TITLE), module.ICON if module.ICON in PATHS else "mods", module.page(folder)
    except Exception:  # (a mod's mistake must not keep the launcher from opening)
        log.exception("The page of %s does not work", folder.name); return None
