from __future__ import annotations

import json
import re
import stat
import zipfile
from dataclasses import dataclass, field
from pathlib import Path, PurePosixPath
from typing import Any, Callable

from packaging.specifiers import SpecifierSet
from packaging.version import InvalidVersion, Version

from . import __version__
from .errors import ValidationError
from .cosmetics import COSMETICS_TYPE, check_cosmetics
from .replay_fx import REPLAY_FX_TYPE, check_replay_fx
from .tas import TAS_TYPE, check_tas
from .weather import WEATHER_TYPE, check_weather
from .christmas import CHRISTMAS_TYPE, check_christmas
from .clouds import CLOUDS_TYPE, check_clouds
from .plants import PLANTS_TYPE, check_plants
from .challenges import CHALLENGES_TYPE, check_challenges
from .tricks import TRICKS_TYPE, check_tricks
from .plugins import PLUGIN_TYPE, check_plugin
from .hd_textures import HEAD, HD_TEXTURES_TYPE, check_hd_textures, is_pack_file
from .models import ModMetadata

ID_RE = re.compile(r"^[a-z0-9][a-z0-9_.-]{1,63}$")
MAX_ARCHIVE = 512 * 1024 * 1024
MAX_EXPANDED = 1024 * 1024 * 1024
MAX_HD_TEXTURES = 16 * 1024 * 1024 * 1024  # a package with an HD texture pack in it, either way
MAX_FILES = 10_000
PACKAGE_SUFFIXES = (".sce", ".zip")  # an .sce is a ZIP; a .zip of the same layout installs the same way
KNOWN_TYPES = {"wasm", "files", COSMETICS_TYPE, REPLAY_FX_TYPE, TAS_TYPE, WEATHER_TYPE, CHRISTMAS_TYPE, CLOUDS_TYPE, PLANTS_TYPE, CHALLENGES_TYPE, TRICKS_TYPE, PLUGIN_TYPE, HD_TEXTURES_TYPE}

Progress = Callable[[str, int, int], None]  # what is being done, bytes done, bytes in all


@dataclass
class PackageInspection:
    metadata: ModMetadata
    files: list[str]
    warnings: list[str] = field(default_factory=list)


def parse_dependency(value: str) -> tuple[str, SpecifierSet]:
    match = re.fullmatch(r"([a-z0-9][a-z0-9_.-]{1,63})(.*)", value.strip())
    if not match:
        raise ValidationError(f"Invalid dependency expression: {value!r}")
    try:
        return match.group(1), SpecifierSet(match.group(2) or "")
    except Exception as exc:
        raise ValidationError(f"Invalid dependency constraint: {value!r}") from exc


def validate_metadata(raw: Any) -> ModMetadata:
    if not isinstance(raw, dict):
        raise ValidationError("info.json must contain a JSON object.")
    for key in ("id", "name", "version", "type"):
        if not isinstance(raw.get(key), str) or not raw[key].strip():
            raise ValidationError(f"Metadata field {key!r} must be a non-empty string.")
    if not ID_RE.fullmatch(raw["id"]):
        raise ValidationError("Mod id must be 2-64 lowercase letters, digits, dots, dashes or underscores.")
    try:
        Version(raw["version"])
        Version(str(raw.get("min_launcher_version", "0.0.0")))
    except InvalidVersion as exc:
        raise ValidationError(f"Invalid semantic version: {exc}") from exc
    for key in ("dependencies", "conflicts", "tags"):
        if key in raw and (not isinstance(raw[key], list) or any(not isinstance(v, str) for v in raw[key])):
            raise ValidationError(f"Metadata field {key!r} must be an array of strings.")
    for dep in raw.get("dependencies", []):
        parse_dependency(dep)
    known = {"id", "name", "version", "type", "author", "description", "dependencies", "conflicts", "website", "min_launcher_version", "tags"}
    return ModMetadata(
        id=raw["id"], name=raw["name"], version=raw["version"], type=raw["type"],
        author=str(raw.get("author", "Unknown")), description=str(raw.get("description", "")),
        dependencies=list(raw.get("dependencies", [])), conflicts=list(raw.get("conflicts", [])),
        website=str(raw.get("website", "")), min_launcher_version=str(raw.get("min_launcher_version", "0.0.0")),
        tags=list(raw.get("tags", [])), extra={k: v for k, v in raw.items() if k not in known},
    )


def _safe_name(info: zipfile.ZipInfo) -> str:
    name = info.filename.replace("\\", "/")
    path = PurePosixPath(name)
    # an empty or "." part, and on Windows a dot or a space at a part's end, drop out on the way to the disk: such an entry would land on
    # another one that was checked ("thumb.png." on thumb.png). A colon is a drive, or a hidden part of another file
    if name.rstrip("/") != path.as_posix() or path.is_absolute() or ":" in name or any(part[-1] in ". " for part in path.parts):
        raise ValidationError(f"Unsafe archive path: {name!r}")
    mode = info.external_attr >> 16
    if stat.S_ISLNK(mode):
        raise ValidationError(f"Symbolic links are not allowed: {name}")
    return name


def inspect_package(path: Path, progress: Progress | None = None, named: Callable[[ModMetadata], None] | None = None) -> PackageInspection:
    """`named` is called with what the package says it is before the rest of it is read: a pack can be gigabytes."""
    if not path.is_file() or path.suffix.lower() not in PACKAGE_SUFFIXES:
        raise ValidationError("Package must be an existing .sce (or .zip) file.")
    try:
        with zipfile.ZipFile(path) as archive:
            infos = archive.infolist()
            if len(infos) > MAX_FILES:
                raise ValidationError("Package contains too many files.")
            names = [_safe_name(info) for info in infos]
            hd = any(is_pack_file(name) for name in names)
            if path.stat().st_size > (MAX_HD_TEXTURES if hd else MAX_ARCHIVE):
                raise ValidationError(f"Package exceeds the {'16 GiB' if hd else '512 MiB'} compressed size limit.")
            lowered = [name.casefold() for name in names]
            if len(lowered) != len(set(lowered)):
                raise ValidationError("Package contains duplicate archive entries.")
            total = sum(info.file_size for info in infos)
            if total > (MAX_HD_TEXTURES if hd else MAX_EXPANDED):
                raise ValidationError(f"Package exceeds the {'16 GiB' if hd else '1 GiB'} expanded size limit.")
            if "info.json" not in names or "thumb.png" not in names or not any(n.startswith("mod/") for n in names):
                raise ValidationError("Package root must contain info.json, thumb.png and mod/.")
            try:
                raw = json.loads(archive.read("info.json").decode("utf-8"))
            except (UnicodeDecodeError, json.JSONDecodeError) as exc:
                raise ValidationError(f"Invalid info.json: {exc}") from exc
            metadata = validate_metadata(raw)
            if Version(metadata.min_launcher_version) > Version(__version__):
                raise ValidationError(f"Package requires launcher {metadata.min_launcher_version} or newer.")
            if named:
                named(metadata)
            done = 0
            for info in infos:  # as testzip: reading a file to its end checks its CRC (BadZipFile)
                with archive.open(info) as source:
                    while chunk := source.read(1024 * 1024):
                        done += len(chunk)
                        if progress:
                            progress("Checking", done, total)
            thumb = archive.read("thumb.png")
            if not thumb.startswith(b"\x89PNG\r\n\x1a\n"):
                raise ValidationError("thumb.png is not a valid PNG file.")
    except (zipfile.BadZipFile, OSError) as exc:
        raise ValidationError(f"Invalid SCE/ZIP archive: {exc}") from exc
    warnings = [] if metadata.type in KNOWN_TYPES else [f"Unknown mod type: {metadata.type}"]
    if metadata.type == "patch":
        # .cea memory patches were for the old recomp exe; the launcher no longer applies them (removed 2026-12-09)
        raise ValidationError("Patch mods (.cea memory patches for the old recomp exe) are no longer supported.")
    if metadata.type == COSMETICS_TYPE:
        # custom cosmetics (backend/cosmetics.py): every item's image present and readable, its model an alias / name / id
        with zipfile.ZipFile(path) as archive:
            warnings.extend(check_cosmetics(raw, names, archive.read).warnings)
    elif metadata.type == REPLAY_FX_TYPE:
        # Replay Editor FX packs (backend/replay_fx.py): presets' look values known, their LUT / overlay files in the pack
        warnings.extend(check_replay_fx(raw, names).warnings)
    elif metadata.type == TAS_TYPE:
        # the TAS tools mod (backend/tas.py): its key file(s) under mod/, each a key the game can read
        with zipfile.ZipFile(path) as archive:
            warnings.extend(check_tas(raw, names, archive.read).warnings)
    elif metadata.type == WEATHER_TYPE:
        # the Weather pack (backend/weather.py): its shaders SPIR-V, its recordings present
        with zipfile.ZipFile(path) as archive:
            warnings.extend(check_weather(raw, names, archive.read).warnings)
    elif metadata.type == CHRISTMAS_TYPE:
        # the Christmas pack (backend/christmas.py): its two models glTF binaries, its placements readable
        with zipfile.ZipFile(path) as archive:
            warnings.extend(check_christmas(raw, names, archive.read).warnings)
    elif metadata.type == CLOUDS_TYPE:
        # the Clouds pack (backend/clouds.py): its shaders SPIR-V, its noise the picture the game reads
        with zipfile.ZipFile(path) as archive:
            check_clouds(names, archive.read)
    elif metadata.type == PLANTS_TYPE:
        # the Plants pack (backend/plants.py): its plants.bin whole, its lists lines the game knows
        with zipfile.ZipFile(path) as archive:
            warnings.extend(check_plants(dict(zip(names, (info.file_size for info in infos))), archive.open))
    elif metadata.type == CHALLENGES_TYPE:
        # a challenge pack (backend/challenges.py): its mod/challenges.json, format 1, and what of it the game can play
        with zipfile.ZipFile(path) as archive:
            warnings.extend(check_challenges(raw, names, archive.read).warnings)
    elif metadata.type == TRICKS_TYPE:
        # a trick pack (backend/tricks.py): its mod/tricks.json, format 1, and the bank it names
        with zipfile.ZipFile(path) as archive:
            warnings.extend(check_tricks(raw, names, archive.read).warnings)
    elif metadata.type == PLUGIN_TYPE:
        # a plugin mod (backend/plugins.py): its code, an x64 DLL signed with the Community Edition release key
        with zipfile.ZipFile(path) as archive:
            warnings.extend(check_plugin(raw, names, archive.read).warnings)
    elif metadata.type == HD_TEXTURES_TYPE:
        # an HD texture pack (backend/hd_textures.py): its mod/*.s3hd (only their heads are read: they can be gigabytes)
        with zipfile.ZipFile(path) as archive:
            check_hd_textures(names, lambda name: archive.open(name).read(HEAD))
    else:
        warnings.append(f"Runtime for {metadata.type!r} mods is not implemented; files will be managed but not executed.")
    return PackageInspection(metadata, names, warnings)


def safe_extract(path: Path, destination: Path, progress: Progress | None = None) -> None:
    """Unpacks a package inspect_package has passed (not inspected again: a pack can be gigabytes)."""
    destination.mkdir(parents=True, exist_ok=True)
    root = destination.resolve()
    with zipfile.ZipFile(path) as archive:
        done, total = 0, sum(info.file_size for info in archive.infolist())
        for info in archive.infolist():
            name = _safe_name(info)
            target = (destination / PurePosixPath(name)).resolve()
            if root not in target.parents and target != root:
                raise ValidationError(f"Extraction escaped staging directory: {name}")
            if info.is_dir():
                target.mkdir(parents=True, exist_ok=True)
            else:
                target.parent.mkdir(parents=True, exist_ok=True)
                with archive.open(info) as source, target.open("wb") as output:
                    while chunk := source.read(1024 * 1024):
                        output.write(chunk)
                        done += len(chunk)
                        if progress:
                            progress("Installing", done, total)

