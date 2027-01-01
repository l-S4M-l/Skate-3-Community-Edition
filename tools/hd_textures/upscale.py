"""HD texture packs: chooses the textures and enlarges them (research/modding/HD_TEXTURES.md).

    python upscale.py select textures.tsv ids.txt [--archive worldDIST_University] [--without marquee worldproxy]
                                                                      the colour textures worth enlarging
    python upscale.py run <in dir> <out dir> [--model file.pth] [--scale 4] [--largest 2048] [--while-playing 0.5] [--minutes 60]
    python upscale.py sce <out.sce> <version> <pack.s3hd>... [--mod hd_textures_skate1]   the mod: assets/mods/<mod> and the pack files

`textures.tsv` and the pictures (<id>.rgba: u32 width, height, RGBA8) come from skate3_hd_textures list / dump, and its `pack` makes the
pack file of the output folder. `run` can be stopped at any time and started again: finished pictures are skipped. It waits while a
game is on the screen, or with --while-playing works that share of the time (the card always serves other programs first). Without --model it enlarges with a plain bicubic filter (to try the rest of the chain). With one it needs torch
and spandrel.
"""
import argparse
import csv
import ctypes
import gc
import json
import sys
import threading
import time
import zipfile
from pathlib import Path

import numpy as np
from PIL import Image

COLOUR = {"diffuse", "diffuse2", "decal", "decal2", "transparent", "alpha", "macrooverlay"}
# Not colour: a model made for pictures damages them (normals stop being unit length, masks and baked light get invented detail).
DATA = {"lightmap", "chromaticity", "normal", "normal2", "decal_n", "specular", "specular2", "environment", "noise", "blurmask", "detail", "lookup"}
SOFT = {"3aec13f1f17788e2", "23d37e0857e41e01", "77e8e712fb542a98",  # soft lights, a soft patch, hair on skin: the model makes hard edges
        # Skate 1: lamp glows, soft masks, the shine on a pipe
        "5213ad5986246894", "3f7795965cdf6850", "981f4315b2e70b51", "1b316cd7b5179395", "670d64c4b3700d2f", "d5b92c6590cb4f4e", "7a46689180948c9b",
        # Skate 2: the same, clouds, faded small print
        "4f4ac32e2930896a", "07c59c36c6fad850", "5ddd87d577330786", "120991a3b7cbc4dc", "3c14ed2d7ab53585", "ebb26dcab7a362fc", "fccd8c7bdedab1f5",
        "facabdcb2d9a4402",
        # Skate 2's clothes: flakes and smears on soft folds
        "d21ab9843e3a358f", "e0d7dd3adf64cb87", "76be33f8ee8b57af", "e9ca73631994a2fa", "28e3fefa8b85a437", "e6053443b5eede6c",
        # Skate 1's clothes: the same, and made-up glints and wrinkles on skin
        "1fd74420222853af", "2d9497cefb30e116", "52ab4712efd3fe73", "48f315ffa6a88514", "5f173680d9d0d844", "aa8dabc93da80a11", "9e8dce194f50fe21",
        "d0c2b6497a8397ad", "ace10c3443826529", "ef171cd7ff1c9ff2", "c1c987b0c3a2efac", "106c7c22e18da5a1",
        # Skate It: made-up twigs, threads, pale spots and a frame on plain dark or soft pictures of 32 x 32
        "1a00855b734f5045", "7c91ba1ef6dcfea7", "ae981d2fa5be5108", "b130f150b99debfa", "bd96d1e0653fefee"}
PAD = 16
TILE = 560  # (a 512 texture and its padding in one piece)


def select(rows: list[dict[str, str]], archive: str = "", without: tuple[str, ...] = ()) -> list[str]:
    """The ids of the colour textures of the archives whose name has `archive` and starts with none of `without`: the largest copy of each (the small twin of a streamed
    texture is only seen far away), with mips, and big enough that its bytes cannot be guessed (they are the key to its picture)."""
    largest: dict[str, int] = {}
    named = lambda row: [n for n in row["names"].split(",") if n.startswith("0x")]
    size = lambda row: int(row["width"]) * int(row["height"])
    for row in rows:
        for name in named(row):
            largest[name] = max(largest.get(name, 0), size(row))
    out = []
    for row in rows:
        roles = set(row["roles"].split(","))
        bigs = row["bigs"].split(",")
        if archive.lower() not in row["bigs"].lower() or all(b.startswith(("proxy", *without)) for b in bigs):
            continue
        if not roles & COLOUR or roles & DATA or row["faces"] != "1" or row["levels"] == "1" or size(row) < 32 * 32:
            continue
        if named(row) and all(largest[n] > size(row) for n in named(row)):
            continue
        out.append(row["id"])
    return [i for i in out if i not in SOFT]


def read_picture(path: Path) -> np.ndarray:
    data = path.read_bytes()
    w, h = np.frombuffer(data, "<u4", 2)
    return np.frombuffer(data, np.uint8, offset=8).reshape(h, w, 4)


def write_picture(path: Path, rgba: np.ndarray) -> None:
    part = path.with_suffix(".part")
    with part.open("wb") as file:
        file.write(np.array([rgba.shape[1], rgba.shape[0]], "<u4").tobytes())
        file.write(rgba.tobytes())
    part.replace(path)


def tiles(rgb: np.ndarray, axis: int) -> bool:
    """Whether the picture goes on at its opposite edge along `axis` (a floor, a wall): the step over the seam is like one inside."""
    a = np.moveaxis(rgb.astype(np.float32), axis, 0)
    seam = np.abs(a[0] - a[-1]).mean()
    inside = np.abs(np.diff(a, axis=0)).mean()
    return bool(seam <= 2 * inside + 2)


def padded(image: np.ndarray, wrap: tuple[bool, bool]) -> np.ndarray:
    for axis in (0, 1):
        pad = [(0, 0)] * image.ndim
        pad[axis] = (PAD, PAD)
        image = np.pad(image, pad, mode="wrap" if wrap[axis] else "edge")
    return image


def resized(image: np.ndarray, width: int, height: int, how=Image.Resampling.BICUBIC) -> np.ndarray:
    """float32 h, w, c -> height, width, c."""
    planes = [Image.fromarray(np.ascontiguousarray(image[..., c])).resize((width, height), how) for c in range(image.shape[2])]
    return np.stack([np.asarray(p) for p in planes], -1)


def bicubic(image: np.ndarray, scale: int) -> np.ndarray:
    return resized(image, image.shape[1] * scale, image.shape[0] * scale)


def reduced(image: np.ndarray, factor: int) -> np.ndarray:
    h, w = image.shape[0] // factor, image.shape[1] // factor
    return image.reshape(h, factor, w, factor, -1).mean((1, 3))


def with_grain(rgb: np.ndarray, out: np.ndarray) -> np.ndarray:
    """float32 0..1. The model smooths strong grain (asphalt, gravel, rough walls) too, and the ground then looks flat from a distance: what
    `out` lost of it is put back. Under 4 of 255 on average it is compression noise and stays out."""
    scale, wrap = out.shape[0] // rgb.shape[0], (tiles(rgb * 255, 0), tiles(rgb * 255, 1))
    lost = padded(rgb - reduced(out, scale), wrap)
    strength = np.clip((np.abs(lost).mean() * 255 - 4) / 4, 0, 1)
    return out + strength * bicubic(lost, scale)[PAD * scale:-PAD * scale, PAD * scale:-PAD * scale] if strength else out


def enlarge(rgba: np.ndarray, scale: int, model) -> np.ndarray:
    """`model`: float32 h, w, 3 (0..1) -> 4 x as large; None: bicubic. Alpha (gloss, or a cut-out's edge) is always bicubic."""
    wrap = (tiles(rgba[..., :3], 0), tiles(rgba[..., :3], 1))
    big = padded(rgba.astype(np.float32) / 255, wrap)
    cut = slice(PAD * scale, -PAD * scale)
    colour = big[..., :3]
    if model is None:
        out = bicubic(colour, scale)[cut, cut]
    else:
        h, w = colour.shape[:2]
        whole = np.zeros((h * 4, w * 4, 3), np.float32)
        for y in range(0, h, TILE):
            for x in range(0, w, TILE):
                y0, x0 = max(y - PAD, 0), max(x - PAD, 0)
                y1, x1 = min(y + TILE, h), min(x + TILE, w)
                piece = model(colour[y0:min(y1 + PAD, h), x0:min(x1 + PAD, w)])
                whole[y * 4:y1 * 4, x * 4:x1 * 4] = piece[(y - y0) * 4:(y1 - y0) * 4, (x - x0) * 4:(x1 - x0) * 4]
        out = reduced(whole, 4 // scale)[cut, cut]
        # The model may shift a colour: the picture seen from far away stays the game's own. Only broad differences (over 8 texels): the
        # small ones are the compression noise it took out.
        off = padded(rgba[..., :3].astype(np.float32) / 255 - reduced(out, scale), wrap)
        broad = resized(off, off.shape[1] // 8, off.shape[0] // 8, Image.Resampling.BOX)
        out = with_grain(rgba[..., :3].astype(np.float32) / 255, out + resized(broad, off.shape[1] * scale, off.shape[0] * scale)[cut, cut])
    alpha = bicubic(big[..., 3:], scale)[cut, cut] if (rgba[..., 3] != 255).any() else np.ones_like(out[..., :1])
    return (np.concatenate((out, alpha), -1).clip(0, 1) * 255 + 0.5).astype(np.uint8)


def load_model(path: Path, share: float):
    """`share`: of the card's time while GAME_UP is set, with a rest after each layer, so a game never waits long."""
    import torch
    from spandrel import ModelLoader
    IDLE = 0  # D3DKMT_SCHEDULINGPRIORITYCLASS_IDLE: every other program's work goes first
    ctypes.windll.gdi32.D3DKMTSetProcessSchedulingPriorityClass(ctypes.c_void_p(-1), IDLE)
    torch.cuda.set_per_process_memory_fraction(0.6)  # (0.4 is too little for the largest pieces on a 16 GB card)
    torch.set_float32_matmul_precision("high")  # an eighth faster; at most 2 of 255 off
    net = ModelLoader(device="cuda").load_from_file(path)
    if net.scale != 4:
        raise SystemExit(f"{path}: a {net.scale}x model, 4x expected")
    net.eval()  # (full precision: neither PBRify model supports half)
    # The model makes the same masks (0.7 GB) on the processor again in every other block: 8 to 17 cores and a fifth of the time.
    masks: dict[tuple[int, ...], list] = {}

    def keep_masks(block) -> None:
        make = block.calculate_mask

        def kept(h: int, w: int, dtype=None) -> list:
            key = (h, w, *block.split_size, *block.shift_size)
            if key not in masks:
                for old in [k for k in masks if k[:2] != key[:2]]:
                    del masks[old]
                masks[key] = [m.cuda() for m in make(h, w, dtype=dtype)]
            return masks[key]
        block.calculate_mask = kept
    for block in net.model.modules():
        if hasattr(block, "calculate_mask"):
            keep_masks(block)
    began = 0.0

    def rest(*_) -> None:
        nonlocal began
        if GAME_UP.is_set():
            torch.cuda.synchronize()
            time.sleep((time.perf_counter() - began) * (1 / share - 1))
            began = time.perf_counter()
    if share:
        for layer in net.model.modules():
            if not any(layer.children()):
                layer.register_forward_hook(rest)

    def run(image: np.ndarray) -> np.ndarray:
        nonlocal began
        began = time.perf_counter()
        with torch.inference_mode():
            x = torch.from_numpy(np.ascontiguousarray(image)).permute(2, 0, 1)[None].cuda()
            return net(x)[0].permute(1, 2, 0).cpu().numpy()
    return run


def release_memory() -> None:
    import torch
    gc.collect()
    torch.cuda.empty_cache()


GAME_UP = threading.Event()


def playing() -> bool:
    """A full-screen game, or the game itself in a window (not a hidden test run of it)."""
    state = ctypes.c_int()
    ctypes.windll.shell32.SHQueryUserNotificationState(ctypes.byref(state))
    if state.value in (2, 3):  # QUNS_BUSY, QUNS_RUNNING_D3D_FULL_SCREEN
        return True
    user, kernel, found = ctypes.windll.user32, ctypes.windll.kernel32, []

    @ctypes.WINFUNCTYPE(ctypes.c_bool, ctypes.c_void_p, ctypes.c_void_p)
    def look(window, _) -> bool:
        if user.IsWindowVisible(ctypes.c_void_p(window)):
            pid, name, size = ctypes.c_ulong(), ctypes.create_unicode_buffer(1024), ctypes.c_ulong(1024)
            user.GetWindowThreadProcessId(ctypes.c_void_p(window), ctypes.byref(pid))
            process = ctypes.c_void_p(kernel.OpenProcess(0x1000, False, pid))  # PROCESS_QUERY_LIMITED_INFORMATION
            if kernel.QueryFullProcessImageNameW(process, 0, name, ctypes.byref(size)) and name.value.lower().endswith(("\\skate 3.exe", "\\skate.3.exe")):
                found.append(name.value)
            kernel.CloseHandle(process)
        return True
    user.EnumWindows(look, None)
    return bool(found)


def wait_for_the_game(share: float) -> None:
    if share:
        GAME_UP.set() if playing() else GAME_UP.clear()
    elif playing():
        print("waiting: a game is running", flush=True)
        while playing():
            time.sleep(20)


def run(args: argparse.Namespace) -> None:
    IDLE_PRIORITY_CLASS = 0x40
    ctypes.windll.kernel32.SetPriorityClass(ctypes.c_void_p(-1), IDLE_PRIORITY_CLASS)
    args.output.mkdir(parents=True, exist_ok=True)
    todo = [p for p in args.input.glob("*.rgba") if p.stem not in SOFT and not (args.output / p.name).exists()]
    todo.sort(key=lambda p: (*np.fromfile(p, "<u4", 2), p.name))  # size by size: each new one costs the model new masks, made on the processor
    wait_for_the_game(args.while_playing)
    model = load_model(args.model, args.while_playing) if args.model and todo else None
    checked = began = time.monotonic()
    for n, path in enumerate(todo, 1):
        if args.minutes and time.monotonic() - began > args.minutes * 60:
            break
        if time.monotonic() - checked > 5:
            if args.while_playing:
                wait_for_the_game(args.while_playing)
            elif playing():
                if model:
                    model = None  # the game gets the video memory back
                    release_memory()
                wait_for_the_game(0)
                model = load_model(args.model, 0) if args.model else None
            checked = time.monotonic()
        rgba = read_picture(path)
        scale = args.scale
        while scale > 1 and max(rgba.shape[:2]) * scale > args.largest:
            scale //= 2
        if scale > 1:
            write_picture(args.output / path.name, enlarge(rgba, scale, model))
        if n % 50 == 0 or n == len(todo):
            print(f"{n} / {len(todo)}, {time.monotonic() - began:.0f} s", flush=True)


def make_sce(out: Path, version: str, packs: list[Path], mod: str) -> None:
    folder = Path(__file__).resolve().parents[2] / "assets" / "mods" / mod
    info = json.loads((folder / "info.json").read_text(encoding="utf-8")) | {"version": version}
    with zipfile.ZipFile(out, "w", zipfile.ZIP_STORED) as archive:  # (sealed pictures do not get smaller)
        archive.writestr("info.json", json.dumps(info, indent=2))
        archive.write(folder / "thumb.png", "thumb.png")
        for pack in packs:
            archive.write(pack, f"mod/{pack.name}")


def self_check() -> None:
    rng = np.random.default_rng(1)
    noise = bicubic(padded(rng.random((16, 16, 4), np.float32), (True, True)), 4)[PAD * 4:-PAD * 4, PAD * 4:-PAD * 4]
    floor = (noise.clip(0, 1) * 255).astype(np.uint8)  # goes on at its edges
    assert tiles(floor[..., :3], 0) and tiles(floor[..., :3], 1)
    ramp = np.repeat(np.linspace(0, 255, 64)[:, None], 64, 1)[..., None].repeat(4, -1).astype(np.uint8)  # does not, top to bottom
    assert not tiles(ramp[..., :3], 0) and tiles(ramp[..., :3], 1)
    nearest = lambda x: x.repeat(4, 0).repeat(4, 1)
    for model in (None, nearest, lambda x: nearest(x) * 0.8):  # (the last one darkens: put right)
        for scale in (2, 4):
            big = enlarge(floor, scale, model)
            assert big.shape == (64 * scale, 64 * scale, 4)
            assert np.abs(reduced(big.astype(np.float32), scale * 8) - reduced(floor.astype(np.float32), 8)).mean() < 2, (model, scale)
            rolled = enlarge(np.roll(floor, 8, (0, 1)), scale, model)  # no seam: where the picture is cut does not matter
            assert np.abs(rolled.astype(int) - np.roll(big, 8 * scale, (0, 1))).max() <= 1
    rough = rng.integers(0, 256, (64, 64, 4), np.uint8)
    flat = enlarge(rough, 4, lambda x: nearest(x) * 0 + 0.5)  # a model that takes all of the grain out: most of it is back
    assert np.abs(reduced(flat[..., :3].astype(np.float32), 4) - rough[..., :3]).mean() < 0.4 * np.abs(rough[..., :3] - 127.5).mean()
    row = {"id": "a", "width": "512", "height": "512", "faces": "1", "levels": "10", "roles": "diffuse", "bigs": "worldA.big", "names": "0x1"}
    rows = [row, row | {"id": "twin", "width": "64", "height": "64"}, row | {"id": "normal", "roles": "normal", "names": "0x2"},
            row | {"id": "far", "bigs": "proxyA.big", "names": "0x3"}, row | {"id": "b", "bigs": "worldB.big", "names": "0x4"}]
    assert select(rows) == ["a", "b"] and select(rows, "worldA") == ["a"] and select(rows, without=("worldA",)) == ["b"]
    print("ok")


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    commands = parser.add_subparsers(dest="command", required=True)
    c = commands.add_parser("select")
    c.add_argument("table", type=Path)
    c.add_argument("ids", type=Path)
    c.add_argument("--archive", default="")
    c.add_argument("--without", nargs="+", default=[], help="archives (the start of their names) the game takes no larger copies for")
    c = commands.add_parser("run")
    c.add_argument("input", type=Path)
    c.add_argument("output", type=Path)
    c.add_argument("--model", type=Path)
    c.add_argument("--scale", type=int, choices=(2, 4), default=4)
    c.add_argument("--largest", type=int, default=2048)
    c.add_argument("--while-playing", type=float, default=0, metavar="SHARE", help="0: waits (default); 0.5: works half of the time")
    c.add_argument("--minutes", type=float, default=0, help="stops after this long (0: when all is done)")
    c = commands.add_parser("sce")
    c.add_argument("sce", type=Path)
    c.add_argument("version")
    c.add_argument("packs", type=Path, nargs="+")
    c.add_argument("--mod", default="hd_textures", choices=("hd_textures", "hd_textures_skate1", "hd_textures_skate2", "hd_textures_skateit"))
    commands.add_parser("self-check")
    args = parser.parse_args()
    if args.command == "self-check":
        self_check()
    elif args.command == "run":
        run(args)
    elif args.command == "sce":
        make_sce(args.sce, args.version, args.packs, args.mod)
    else:
        csv.field_size_limit(1 << 30)
        with args.table.open(encoding="utf-8", errors="replace", newline="") as file:
            ids = select(list(csv.DictReader(file, delimiter="\t", quoting=csv.QUOTE_NONE)), args.archive, tuple(args.without))
        args.ids.write_text("\n".join(ids) + "\n")
        print(len(ids), "textures")


if __name__ == "__main__":
    sys.exit(main())
