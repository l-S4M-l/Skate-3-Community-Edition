"""The Plants pack: `plants` mods.

A plain package (no encryption): the plants themselves (mod/plants.bin: pictures and models), what grows on what (mod/rules.txt), what
stands where on each map (mod/<map>.txt) and the trunks one can run into (mod/trunks-<map>.txt). The game reads it from
`gamedata\\plants\\<mod>` (tools/deck_viewer/plant_pack.hpp; the game's playtest layout passes the folder as --plants-dir) and lists the
mod on Game Settings > Mods while it is there. At every launch the launcher makes the packs it manages there equal to the active profile's
enabled `plants` mods, as it does for the Weather pack; plants.bin is some 200 MB, so the files are hard links where the drive has them.
"""
from __future__ import annotations

import io
import math
import struct
from pathlib import Path, PurePosixPath
from typing import BinaryIO, Callable, Iterable, TextIO

from .cosmetics import CosmeticsSync, sync_pack_folder
from .errors import ValidationError
from .game_folder import gamedata_of
from .hd_textures import _link

PLANTS_TYPE = "plants"
PLANTS_FOLDER = "plants"  # in gamedata\ (plants_folder), beside skate 3.exe in an older folder
MODELS = "mod/plants.bin"
MAGIC, FORMAT = b"S3TT", 3
MAX_LIST = 64 << 20  # bytes; as the game's limits below (viewer/src/grown_plants.hpp)
MAX_PLANTS, MAX_NUMBER = 1_000_000, 100_000.0
MAX_BED, MAX_COVER, MAX_RULES = 250.0, 1e7, 200  # m; plants a square metre x its range squared, of all `cover` and `again` lines of a map
TREE, KINDS = 0, 5
# the lists' lines: how many words follow the first, and which of those are plants of plants.bin (from 1; 0: none), which the first number
LINES = {"ground": (2, 0, 3), "strip": (1, 0, 2), "keep": (1, 0, 2), "print": (1, 0, 2), "swap": (2, 0, 3), "avoid": (6, 0, 1), "hedge": (4, 0, 2),
         "light": (3, 0, 1), "tone": (4, 1, 2), "plant": (6, 1, 2), "flowers": (6, 1, 2), "cover": (9, 2, 3), "again": (4, 1, 2), "trunk": (8, 0, 1)}


class _Reader:
    """plants.bin from its start to its end, never more of it in memory than a name (it is some 200 MB)."""
    def __init__(self, stream: BinaryIO, size: int):
        self.stream, self.left = stream, size

    def skip(self, count: int) -> None:
        if count > self.left:
            raise ValidationError(f"{MODELS}: ends early")
        self.left -= count
        while count:
            read = len(self.stream.read(min(count, 1 << 20)))
            if not read:
                raise ValidationError(f"{MODELS}: ends early")
            count -= read

    def take(self, count: int) -> bytes:
        if count > min(self.left, 4096):
            raise ValidationError(f"{MODELS}: ends early")
        self.left -= count
        return self.stream.read(count)

    def words(self, count: int) -> tuple[int, ...]:
        return struct.unpack(f"<{count}I", self.take(4 * count))

    def text(self) -> str:
        return self.take(self.words(1)[0]).decode("utf-8", "replace")


def read_models(stream: BinaryIO, size: int) -> set[str]:
    """The names of the plants in a plants.bin; ValidationError when it is another file or not whole."""
    pack = _Reader(stream, size)
    if size < 8 or pack.take(4) != MAGIC or pack.words(1)[0] != FORMAT:
        raise ValidationError(f"{MODELS}: not a plants file this launcher knows (format {FORMAT})")
    pictures = pack.words(1)[0]
    for _ in range(pictures):
        name, (wide, high) = pack.text(), pack.words(2)
        if not 0 < wide <= 4096 or not 0 < high <= 4096:
            raise ValidationError(f"{MODELS}: the size of its picture {name}")
        pack.skip(wide * high * 4)
    for _ in range(pack.words(1)[0]):
        name, (colour, bumps, *_rest) = pack.text(), pack.words(5)
        if not 0 < colour <= pictures or not 0 < bumps <= pictures:
            raise ValidationError(f"{MODELS}: its material {name} has no picture")
    kinds = {}
    for _ in range(pack.words(1)[0]):
        name, (kind, _whole_to, _height, rows) = pack.text(), pack.words(4)
        if kind >= KINDS:
            raise ValidationError(f"{MODELS}: the kind of its plant {name}")
        pack.skip(rows * 32)
        vertices, indices = pack.words(2)
        pack.skip(vertices * 56 + indices * 4)
        kinds[name] = kind
    if not kinds:
        raise ValidationError(f"{MODELS}: no plants in it")
    for name, kind in kinds.items():
        if kind == TREE and not name.endswith("_far") and f"{name}_far" not in kinds:
            raise ValidationError(f"{MODELS}: its tree {name} has no far version")
    return set(kinds)


def check_list(name: str, lines: TextIO, models: set[str]) -> tuple[int, float, int]:
    """How much a list sets: plants, flowers and the square metres of their beds, the growing cover, its rules. ValidationError for a line the
    game cannot read (it would leave the whole map its own plants)."""
    plants, cover, rules = 0, 0.0, 0
    for number, line in enumerate(lines, 1):
        words = line.split("#", 1)[0].split()
        if not words:
            continue
        count, names_at, numbers_at = LINES.get(words[0], (0, 0, 0))
        try:
            good = 0 < count < len(words) and all(math.isfinite(v) and abs(v) <= MAX_NUMBER for v in map(float, words[numbers_at:count + 1]))
        except ValueError:
            good = False
        if not good:
            raise ValidationError(f"{name} line {number}: not a line the game knows")
        if names_at and (unknown := [n for n in words[names_at].split(",") if n not in models]):
            raise ValidationError(f"{name} line {number}: {MODELS} has no plant {unknown[0]!r}")
        if words[0] == "plant":
            plants += 1
        elif words[0] == "flowers":
            if not 0 <= (reach := float(words[4])) <= MAX_BED:
                raise ValidationError(f"{name} line {number}: a bed of more than {MAX_BED:g} m")
            plants += max(int(float(words[5])), 0) + int(4 * reach * reach)
        elif words[0] in ("cover", "again"):
            per_m2, reach = (words[3], words[7]) if words[0] == "cover" else (words[2], words[4])
            cover, rules = cover + float(per_m2) * float(reach) ** 2, rules + 1
    return plants, cover, rules


def check_plants(sizes: dict[str, int], open_file: Callable[[str], BinaryIO]) -> list[str]:
    """A `plants` package (`sizes`: every file's name and size): plants.bin whole and every list readable, or the package is refused, since
    the game would keep its own plants. -> warnings."""
    files = {n.casefold(): n for n in sizes if ".." not in PurePosixPath(n).parts}
    if (name := files.get(MODELS)) is None:
        raise ValidationError(f"A plants pack needs {MODELS}.")
    with open_file(name) as stream:
        models = read_models(stream, sizes[name])
    lists = sorted(n for k, n in files.items() if k.startswith("mod/") and k.count("/") == 1 and k.endswith(".txt"))
    maps, set_by = 0, {}
    for name in lists:
        if sizes[name] > MAX_LIST:
            raise ValidationError(f"{name}: over {MAX_LIST >> 20} MiB")
        with open_file(name) as stream:
            set_by[name.casefold()] = check_list(name, io.TextIOWrapper(stream, "utf-8", "replace"), models)
        maps += not name.casefold().startswith(("mod/rules.", "mod/trunks-"))
    everywhere = set_by.pop("mod/rules.txt", (0, 0.0, 0))
    for name, on_map in {"mod/rules.txt": (0, 0.0, 0), **set_by}.items():  # (the game reads the rules, then the map's own list)
        if any(a + b > most for a, b, most in zip(everywhere, on_map, (MAX_PLANTS, MAX_COVER, MAX_RULES))):
            raise ValidationError(f"{name}: too many plants")
    return [] if maps else ["No mod/<map>.txt: every map keeps its own plants."]


def plants_folder(game_dir: Path) -> Path:
    data = gamedata_of(game_dir)
    return (data if data is not None else game_dir) / PLANTS_FOLDER


def sync_plants(game_dir: Path, mods_root: Path, enabled: Iterable[tuple[str, str]]) -> CosmeticsSync:
    """Makes the game's plants folder hold exactly the launcher's enabled `plants` mods (as sync_hd_textures does)."""
    return sync_pack_folder(plants_folder(game_dir), mods_root, enabled, copy=_link)
