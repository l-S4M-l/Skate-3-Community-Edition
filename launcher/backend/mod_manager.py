from __future__ import annotations

import json
import os
import shutil
import tempfile
import uuid
import zipfile
from pathlib import Path
from typing import Any

from .activity import ActivityService
from .dependency_resolver import DependencyResolver, ResolutionPlan
from .errors import AlreadyInstalled, ConfirmationRequired, LauncherError, ValidationError
from .locking import data_lock
from .mod_validator import Progress, inspect_package, safe_extract, validate_metadata
from .models import ModMetadata
from .paths import AppPaths
from .profile_manager import ProfileManager
from .storage import atomic_write_json, read_json, retry


class ModManager:
    def __init__(self, paths: AppPaths, profiles: ProfileManager, activity: ActivityService):
        self.paths, self.profiles, self.activity = paths, profiles, activity
        self.registry_path = paths.data / "mods.json"

    def _registry(self) -> dict[str, Any]:
        return read_json(self.registry_path, {"schema_version": 1, "mods": {}})

    def list(self) -> dict[str, ModMetadata]:
        result: dict[str, ModMetadata] = {}
        for mod_id, raw in self._registry().get("mods", {}).items():
            try:
                result[mod_id] = validate_metadata(raw)
            except ValidationError:
                continue
        return result

    def get(self, mod_id: str) -> ModMetadata:
        try:
            return self.list()[mod_id]
        except KeyError as exc:
            raise ValidationError(f"Mod is not installed: {mod_id}") from exc

    def install(self, package: Path, replace: bool = False, progress: Progress | None = None) -> ModMetadata:
        installed = self.list()

        def named(offered: ModMetadata) -> None:
            if offered.id in installed and not replace:
                raise AlreadyInstalled(offered, installed[offered.id])
        metadata = inspect_package(package, progress, named).metadata
        existing = installed.get(metadata.id)
        with data_lock(self.registry_path, 60):
            for leftover in self.paths.mods.glob(f".{metadata.id}.*"):  # an old copy that could not be deleted at the time
                shutil.rmtree(leftover, ignore_errors=True)
            staging_root = Path(tempfile.mkdtemp(prefix="sce-", dir=self.paths.data))  # beside the mods (same drive), not in the game folder
            staged = staging_root / metadata.id
            target = self.paths.mods / metadata.id
            backup = self.paths.mods / f".{metadata.id}.backup-{uuid.uuid4().hex}"
            try:
                safe_extract(package, staged, progress)
                validate_metadata(json.loads((staged / "info.json").read_text(encoding="utf-8")))
                try:
                    if target.exists():
                        retry(os.replace, target, backup)
                    retry(os.replace, staged, target)
                except PermissionError as exc:
                    raise LauncherError(f"Windows would not let {metadata.name}'s files be replaced: another program has one open. "
                                        "Close the game and any folder window that shows the mod, then import it again.") from exc
                registry = self._registry()
                registry.setdefault("mods", {})[metadata.id] = metadata.to_dict()
                atomic_write_json(self.registry_path, registry)
            except Exception:
                if backup.exists():
                    shutil.rmtree(target, ignore_errors=True)
                    retry(os.replace, backup, target)
                raise
            finally:
                shutil.rmtree(staging_root, ignore_errors=True)
            shutil.rmtree(backup, ignore_errors=True)  # (the new version is in: an old file that will not go must not undo that)
        self.activity.add("mod_replaced" if existing else "mod_installed", f"{'Replaced' if existing else 'Installed'} {metadata.name}", {"id": metadata.id, "version": metadata.version})
        return metadata

    def install_folder(self, folder: Path, replace: bool = False, progress: Progress | None = None) -> ModMetadata:
        """A mod folder as a modder has it before packing (info.json, thumb.png, mod/): packed into a temporary .sce and installed
        like one (the same checks)."""
        if not folder.is_dir() or not (folder / "info.json").is_file():
            raise ValidationError("A mod folder needs an info.json (with thumb.png and mod/ beside it).")
        staging = Path(tempfile.mkdtemp(prefix="sce-pack-", dir=self.paths.data))
        try:
            package = staging / f"{folder.name}.sce"
            with zipfile.ZipFile(package, "w", zipfile.ZIP_DEFLATED) as archive:
                for path in sorted(folder.rglob("*")):
                    if path.is_file() and not path.name.startswith(".sce-"):
                        archive.write(path, path.relative_to(folder).as_posix())
            return self.install(package, replace, progress)
        finally:
            shutil.rmtree(staging, ignore_errors=True)

    def install_path(self, path: Path, replace: bool = False, progress: Progress | None = None) -> ModMetadata:
        """An .sce / .zip package or a mod folder."""
        return self.install_folder(path, replace, progress) if path.is_dir() else self.install(path, replace, progress)

    def removal_impact(self, mod_id: str) -> dict[str, list[str]]:
        self.get(mod_id)
        resolver, impact = DependencyResolver(self.list()), {}
        for profile in self.profiles.list():
            if mod_id in profile.enabled_mods:
                affected = sorted(resolver.plan_disable(mod_id, set(profile.enabled_mods)).disable)
                impact[profile.id] = affected
        return impact

    def remove(self, mod_id: str, confirmed: bool = False) -> None:
        metadata = self.get(mod_id)
        impact = self.removal_impact(mod_id)
        if impact and not confirmed:
            others = {v for affected in impact.values() for v in affected} - {mod_id}
            raise ConfirmationRequired(f"{metadata.name} is turned on. Profiles that use it: {', '.join(self.profiles.get(p).name for p in impact)}."
                                       + (f" Turned off with it: {self._names(others)}." if others else ""))
        with data_lock(self.registry_path):
            for profile in self.profiles.list():
                profile.enabled_mods = [v for v in profile.enabled_mods if v not in set(impact.get(profile.id, [])) | {mod_id}]
                self.profiles.save(profile)
            target = self.paths.mods / mod_id
            trash = self.paths.mods / f".{mod_id}.remove-{uuid.uuid4().hex}"
            if target.exists():
                retry(os.replace, target, trash)
            try:
                registry = self._registry()
                registry.get("mods", {}).pop(mod_id, None)
                atomic_write_json(self.registry_path, registry)
                shutil.rmtree(trash, ignore_errors=True)
            except Exception:
                if trash.exists():
                    os.replace(trash, target)
                raise
        self.activity.add("mod_removed", f"Removed {metadata.name}", {"id": mod_id})

    def _names(self, mod_ids: set[str]) -> str:
        mods = self.list()
        return ", ".join(sorted(mods[v].name if v in mods else v for v in mod_ids))

    def plan_enable(self, mod_id: str, profile_id: str) -> ResolutionPlan:
        profile = self.profiles.get(profile_id)
        return DependencyResolver(self.list()).plan_enable(mod_id, set(profile.enabled_mods))

    def set_enabled(self, mod_id: str, profile_id: str, enabled: bool, confirmed: bool = False) -> ResolutionPlan:
        profile = self.profiles.get(profile_id)
        current = set(profile.enabled_mods)
        resolver = DependencyResolver(self.list())
        plan = resolver.plan_enable(mod_id, current) if enabled else resolver.plan_disable(mod_id, current)
        if plan.missing:
            raise ValidationError("Missing dependencies: " + ", ".join(plan.missing))
        also = [f"turns {state} {self._names(others - {mod_id})}" for state, others in (("on", plan.enable), ("off", plan.disable)) if others - {mod_id}]
        if also and not confirmed:
            raise ConfirmationRequired(f"Turning {'on' if enabled else 'off'} {self.get(mod_id).name} also {' and '.join(also)}.")
        current |= plan.enable
        current -= plan.disable
        profile.enabled_mods = sorted(current)
        self.profiles.save(profile)
        self.activity.add("mod_enabled" if enabled else "mod_disabled", f"{'Enabled' if enabled else 'Disabled'} {mod_id} in {profile.name}")
        return plan

