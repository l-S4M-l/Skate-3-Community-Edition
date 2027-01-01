# SPDX-License-Identifier: GPL-3.0-only
"""The launcher pictures of the Plants and the Clouds pack, each made of nothing but what is in that pack, on a sky drawn here.

    python tools/plants/make_thumb.py plants PLANTS.BIN assets/mods/plants/thumb.png      (its far trees' own pictures)
    python tools/plants/make_thumb.py clouds assets/mods/clouds/mod/textures/cloud_noise.png assets/mods/clouds/thumb.png
"""
import struct
import sys

import numpy as np
from PIL import Image

SIZE, FINE = 256, 512


def sky(high: np.ndarray, low: np.ndarray) -> np.ndarray:
    t = np.linspace(0, 1, FINE)[:, None, None] ** 0.8
    return np.broadcast_to(high * (1 - t) + low * t, (FINE, FINE, 3)).copy()


def picture(path: str, wanted: str) -> np.ndarray:
    with open(path, "rb") as f:
        word = lambda: struct.unpack("<I", f.read(4))[0]
        assert f.read(4) == b"S3TT" and word() == 3
        for _ in range(word()):
            name = f.read(word()).decode(); wide, high = word(), word()
            if name == wanted:
                return np.frombuffer(f.read(wide * high * 4), np.uint8).reshape(high, wide, 4).astype(np.float32) / 255
            f.seek(wide * high * 4, 1)
    raise SystemExit(f"no picture {wanted}")


def plants(path: str) -> np.ndarray:
    trees, out = picture(path, "trees_leaf"), sky(np.array([0.30, 0.53, 0.80]), np.array([0.80, 0.88, 0.93]))
    ground = int(FINE * 0.80)
    shade = np.linspace(0, 1, FINE - ground)[:, None, None]
    grain = np.random.default_rng(3).normal(1, 0.10, (FINE - ground, FINE, 1))
    out[ground:] = (np.array([0.36, 0.47, 0.20]) * (1 - shade) + np.array([0.24, 0.36, 0.13]) * shade) * grain
    # (x0, x1, y0, y1) on the 4096 x 1024 sheet; where its foot stands (x, y of 512) and how tall
    for box, x, y, tall, light in (((1480, 1652, 0, 294), 66, 424, 215, 2.3), ((2838, 3062, 2, 284), 452, 428, 230, 2.0), ((214, 432, 0, 294), 260, 446, 380, 2.05),
                                   ((816, 944, 784, 950), 118, 474, 170, 1.75), ((1000, 1080, 570, 756), 402, 476, 215, 1.75)):
        x0, x1, y0, y1 = box
        cut = trees[y0:y1, x0:x1]
        wide = round(tall * (x1 - x0) / (y1 - y0))
        small = np.asarray(Image.fromarray((cut * 255).astype(np.uint8)).resize((wide, tall), Image.LANCZOS), np.float32) / 255
        left, top = x - wide // 2, y - tall
        a, b = max(left, 0), min(left + wide, FINE)
        spot = np.hypot((np.arange(FINE) - x) / (wide * 0.42), ((np.arange(FINE) - y) / (wide * 0.07))[:, None])
        out *= 1 - 0.5 * np.clip(1.2 - spot, 0, 1)[..., None] * (np.arange(FINE)[:, None, None] >= ground)
        part, alpha = small[:, a - left:b - left], np.clip((small[:, a - left:b - left, 3:] - 0.25) / 0.4, 0, 1)
        lit = np.linspace(1.12, 0.88, tall)[:, None, None]
        out[top:y, a:b] = out[top:y, a:b] * (1 - alpha) + np.clip(part[..., :3] * light * lit, 0, 1) * alpha
    return out


def clouds(path: str) -> np.ndarray:
    noise = np.asarray(Image.open(path).convert("RGBA"), np.float32).reshape(64, 64, 64, 4) / 255
    def at(p: np.ndarray, channel: int) -> np.ndarray:  # trilinear, tiling
        q = p * 64; i = np.floor(q).astype(np.int32); f = (q - i).astype(np.float32); total = 0
        for k in range(8):
            d = (k & 1, k >> 1 & 1, k >> 2)
            j, part = [(i[..., a] + d[a]) & 63 for a in range(3)], [f[..., a] if d[a] else 1 - f[..., a] for a in range(3)]
            total = total + noise[j[2], j[1], j[0], channel] * (part[0] * part[1] * part[2])
        return total
    # a few heaps of cloud side by side (x, y, z, radius; the picture is 2 wide), flat below, their edges eaten away by the noise
    heaps = np.array([(-0.42, 0.02, 0, 0.30), (-0.12, 0.17, 0.05, 0.36), (0.20, 0.08, 0, 0.33), (0.47, -0.04, -0.05, 0.22), (-0.70, -0.08, 0, 0.20), (0.02, 0.42, 0.1, 0.22), (0.62, 0.68, 0.6, 0.15),
                      (0.80, 0.64, 0.6, 0.11), (-0.74, 0.62, 0.8, 0.12), (-0.58, -0.62, 0.4, 0.16), (-0.36, -0.60, 0.4, 0.20), (-0.12, -0.65, 0.4, 0.14), (0.62, -0.58, 0.7, 0.17), (0.82, -0.62, 0.7, 0.14)], np.float32)
    floor = np.array([-0.17] * 6 + [0.60, 0.60, 0.55, -0.74, -0.74, -0.74, -0.70, -0.70], np.float32)
    def density(p: np.ndarray) -> np.ndarray:
        inside = np.full(p.shape[:-1], -1.0)
        for (x, y, z, r), low in zip(heaps, floor):
            d = 1 - np.sqrt((p[..., 0] - x) ** 2 + (p[..., 1] - y) ** 2 + (p[..., 2] - z) ** 2) / r
            inside = np.maximum(inside, np.minimum(d * r / 0.25, (p[..., 1] - low) / 0.07 - 0.15))
        some, out = inside > 0, np.zeros(p.shape[:-1])
        q = p[some]
        out[some] = np.clip((inside[some] - (1 - at(q / 1.7 + 0.31, 0)) * 0.42 - (1 - at(q / 0.62, 1)) * 0.36 - (1 - at(q / 0.23, 1)) * 0.17) * 5, 0, 1)
        return out
    y, x = np.mgrid[0:SIZE, 0:SIZE] / SIZE
    plane = np.stack([2 * x - 1, 1 - 2 * y], -1)
    out, through, light = sky(np.array([0.13, 0.36, 0.74]), np.array([0.55, 0.75, 0.93]))[::2, ::2], np.ones((SIZE, SIZE, 1)), np.zeros((SIZE, SIZE, 3))
    sun, steps, near, far = np.array([-0.50, 0.72, -0.48]), 64, -0.5, 1.0
    for k in range(steps):
        p = np.concatenate([plane, np.full((SIZE, SIZE, 1), near + (far - near) * (k + 0.5) / steps)], -1)
        d, shaded = density(p)[..., None], np.zeros((SIZE, SIZE, 1))
        there = (d > 0)[..., 0] & (through > 0.01)[..., 0]
        if not there.any():
            continue
        shaded[there] = sum(density(p[there] + sun * s) * w for s, w in ((0.03, 0.4), (0.08, 0.6), (0.16, 0.9), (0.30, 1.2)))[:, None]
        glow = np.array([1.0, 0.97, 0.93]) * 0.78 * np.exp(-0.9 * shaded) + np.array([0.40, 0.47, 0.58]) * (0.72 + 0.3 * np.clip(p[..., 1:2], -0.6, 0.6))
        some = 1 - np.exp(-d * (far - near) / steps * 30)
        light, through = light + through * some * np.minimum(glow, 1.0), through * (1 - some)
    return out * through + light


if __name__ == "__main__":
    kind, source, target = sys.argv[1:4]
    image = {"plants": plants, "clouds": clouds}[kind](source)
    Image.fromarray((np.clip(image, 0, 1) * 255).astype(np.uint8)).resize((SIZE, SIZE), Image.LANCZOS).save(target, optimize=True)
