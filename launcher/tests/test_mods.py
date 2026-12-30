from __future__ import annotations

import stat
import threading
import zipfile
from pathlib import Path

import pytest

from backend.errors import AlreadyInstalled, ConfirmationRequired, LauncherError, ValidationError
from backend.mod_validator import inspect_package, validate_metadata
from conftest import make_sce


def test_metadata_and_malformed_archive(tmp_path: Path) -> None:
    with pytest.raises(ValidationError): validate_metadata({"id": "Bad ID", "name": "x", "version": "1", "type": "wasm"})
    bad = tmp_path / "bad.sce"; bad.write_bytes(b"not zip")
    with pytest.raises(ValidationError): inspect_package(bad)


@pytest.mark.parametrize("name", ["../escape", "/absolute", "C:/absolute", "C:relative", "mod/payload.bin:hidden",
                                  "thumb.png.", "thumb.png ", "./thumb.png", "mod//payload.bin"])  # (each would land on a checked file)
def test_zip_traversal(tmp_path: Path, name: str) -> None:
    package = make_sce(tmp_path / "unsafe.sce", unsafe=name)
    with pytest.raises(ValidationError): inspect_package(package)


def test_install_reports_its_progress_and_refuses_a_damaged_package(services, tmp_path: Path) -> None:
    package = make_sce(tmp_path / "one.sce")
    seen = []
    services.mods.install(package, progress=lambda *step: seen.append(step))
    with zipfile.ZipFile(package) as archive:
        total = sum(info.file_size for info in archive.infolist())
        thumb = archive.getinfo("thumb.png")
    for step in ("Checking", "Installing"):
        done = [d for name, d, t in seen if name == step and t == total]
        assert done == sorted(done) and done[-1] == total
    data = bytearray(package.read_bytes()); data[thumb.header_offset + 30 + len("thumb.png") + 2] ^= 0xFF; package.write_bytes(data)
    with pytest.raises(ValidationError): services.mods.install(package, replace=True)


def test_install_replace_remove(services, tmp_path: Path) -> None:
    one = make_sce(tmp_path / "one.sce", version="1.0.0")
    two = make_sce(tmp_path / "two.sce", version="2.0.0")
    services.mods.install(one)
    seen = []
    with pytest.raises(AlreadyInstalled) as asked: services.mods.install(two, progress=lambda *step: seen.append(step))
    assert (asked.value.installed.version, asked.value.package.version) == ("1.0.0", "2.0.0")
    assert seen == []  # asked before the package is read whole: one can be gigabytes
    services.mods.install(two, replace=True)
    assert services.mods.get("test_mod").version == "2.0.0"
    services.mods.remove("test_mod")
    assert "test_mod" not in services.mods.list()


def test_an_old_file_that_will_not_go_does_not_undo_the_update(services, tmp_path: Path) -> None:
    services.mods.install(make_sce(tmp_path / "one.sce"))
    (services.paths.mods / "test_mod" / "mod" / "payload.bin").chmod(stat.S_IREAD)  # (Windows deletes no read-only file)
    services.mods.install(make_sce(tmp_path / "two.sce", version="2.0.0"), replace=True)
    assert services.mods.get("test_mod").version == "2.0.0"
    assert '"2.0.0"' in (services.paths.mods / "test_mod" / "info.json").read_text(encoding="utf-8")
    left = next(services.paths.mods.glob(".test_mod.*")); (left / "mod" / "payload.bin").chmod(stat.S_IWRITE)
    services.mods.install(make_sce(tmp_path / "three.sce", version="3.0.0"), replace=True)
    assert [p.name for p in services.paths.mods.iterdir()] == ["test_mod"]


def test_a_list_that_is_being_read_does_not_stop_an_update(services, tmp_path: Path) -> None:
    services.mods.install(make_sce(tmp_path / "one.sce"))
    reading = services.mods.registry_path.open(); threading.Timer(0.3, reading.close).start()  # as the window does, a moment
    services.mods.install(make_sce(tmp_path / "two.sce", version="2.0.0"), replace=True)
    assert services.mods.get("test_mod").version == "2.0.0"


def test_failed_replacement_preserves_old(services, tmp_path: Path, monkeypatch) -> None:
    one = make_sce(tmp_path / "one.sce")
    two = make_sce(tmp_path / "two.sce", version="2.0.0")
    services.mods.install(one)
    import backend.mod_manager as module
    real = module.atomic_write_json
    def fail(path, value):
        if path == services.mods.registry_path: raise OSError("simulated")
        real(path, value)
    monkeypatch.setattr(module, "atomic_write_json", fail)
    with pytest.raises(OSError): services.mods.install(two, replace=True)
    assert (services.paths.mods / "test_mod" / "info.json").exists()


def test_a_replacement_that_stays_held_preserves_old(services, tmp_path: Path, hold_renames) -> None:
    services.mods.install(make_sce(tmp_path / "one.sce"))
    two = make_sce(tmp_path / "two.sce", version="2.0.0")
    hold_renames(lambda source: source.parent.name.startswith("sce-"))  # the freshly unpacked folder
    with pytest.raises(LauncherError, match="Close the game"): services.mods.install(two, replace=True)
    assert '"1.0.0"' in (services.paths.mods / "test_mod" / "info.json").read_text(encoding="utf-8")
    assert services.mods.get("test_mod").version == "1.0.0"


def test_dependencies_conflicts_and_cycle(services, tmp_path: Path) -> None:
    for file, mod_id, deps, conflicts in [
        ("base.sce", "base_mod", [], []), ("addon.sce", "addon_mod", ["base_mod>=1"], []), ("other.sce", "other_mod", [], ["base_mod"]),
    ]: services.mods.install(make_sce(tmp_path / file, mod_id, dependencies=deps, conflicts=conflicts))
    plan = services.mods.plan_enable("addon_mod", "default")
    assert plan.enable == {"addon_mod", "base_mod"}
    with pytest.raises(ConfirmationRequired, match="^Turning on Addon Mod also turns on Base Mod.$"): services.mods.set_enabled("addon_mod", "default", True)
    services.mods.set_enabled("addon_mod", "default", True, confirmed=True)
    with pytest.raises(ConfirmationRequired, match="^Turning on Other Mod also turns off Base Mod.$"): services.mods.set_enabled("other_mod", "default", True)
    services.mods.set_enabled("other_mod", "default", True, confirmed=True)
    assert "base_mod" not in services.profiles.get("default").enabled_mods
    a = make_sce(tmp_path / "a.sce", "cycle_a", dependencies=["cycle_b"]); b = make_sce(tmp_path / "b.sce", "cycle_b", dependencies=["cycle_a"])
    services.mods.install(a); services.mods.install(b)
    with pytest.raises(ValidationError): services.mods.plan_enable("cycle_a", "default")


def test_removal_impact_all_profiles(services, tmp_path: Path) -> None:
    services.mods.install(make_sce(tmp_path / "base.sce", "base_mod")); services.mods.install(make_sce(tmp_path / "addon.sce", "addon_mod", dependencies=["base_mod"]))
    second = services.profiles.create("Second")
    for pid in ("default", second.id): services.mods.set_enabled("addon_mod", pid, True, confirmed=True)
    impact = services.mods.removal_impact("base_mod")
    assert set(impact) == {"default", second.id}
    with pytest.raises(ConfirmationRequired, match="Profiles that use it: Default, Second. Turned off with it: Addon Mod.$"): services.mods.remove("base_mod")
    services.mods.remove("base_mod", confirmed=True)
    assert all("addon_mod" not in p.enabled_mods for p in services.profiles.list())

