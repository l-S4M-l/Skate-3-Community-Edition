from __future__ import annotations

import json

from conftest import make_sce
from console.commands import parser, run


def test_cli_parsing() -> None:
    args = parser().parse_args(["mods", "enable", "example", "--yes"])
    assert args.mods_command == "enable" and args.yes


def test_an_installed_mod_is_replaced_only_with_yes(services, tmp_path, capsys) -> None:
    services.mods.install(make_sce(tmp_path / "one.sce"))
    update = ["mods", "install", str(make_sce(tmp_path / "two.sce", version="2.0.0"))]
    assert run(update, services) == 3
    assert capsys.readouterr().out.strip() == "Error: Test Mod 1.0.0 is already installed; this file is version 2.0.0. Add --yes to go ahead."
    assert run([*update, "--yes"], services) == 0 and services.mods.get("test_mod").version == "2.0.0"


def test_json_output(services, capsys) -> None:
    assert run(["--json", "profiles", "list"], services) == 0
    value = json.loads(capsys.readouterr().out)
    assert value["ok"] is True and value["result"][0]["id"] == "default"
