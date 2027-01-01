# SPDX-License-Identifier: GPL-3.0-only
"""Plants.sce from a folder with plants.bin, rules.txt, <map>.txt and trunks-<map>.txt:

    python -I tools/plants/make_pack.py FOLDER Plants.sce

info.json, thumb.png and mod/LICENSES.md (LICENSES.txt there) come from assets/mods/plants. The notes in the lists (what follows a #) stay behind, and the same files
always give the same package. plants.bin (some 200 MB) is not in the repository, so the build does not make this pack.
"""
import sys
import zipfile
from pathlib import Path

ASSETS = Path(__file__).resolve().parents[2] / "assets" / "mods" / "plants"


def bare(text: str) -> bytes:
    lines = (line.split("#", 1)[0].rstrip() for line in text.splitlines())
    return "".join(f"{line}\n" for line in lines if line).encode()


def main() -> None:
    folder, target = Path(sys.argv[1]), Path(sys.argv[2])
    files = [(name, (ASSETS / name).read_bytes()) for name in ("info.json", "thumb.png")] + [("mod/LICENSES.md", (ASSETS / "LICENSES.txt").read_bytes())]
    files += [("mod/plants.bin", (folder / "plants.bin").read_bytes())]
    files += [(f"mod/{path.name}", bare(path.read_text(encoding="utf-8"))) for path in sorted(folder.glob("*.txt"))]
    with zipfile.ZipFile(target, "w", zipfile.ZIP_DEFLATED, compresslevel=9) as archive:
        for name, data in files:
            archive.writestr(zipfile.ZipInfo(name, (2026, 1, 1, 0, 0, 0)), data, zipfile.ZIP_DEFLATED)
    print(f"{target}: {len(files)} files, {target.stat().st_size / 1e6:.1f} MB")


if __name__ == "__main__":
    main()
