#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""The Clouds pack's noise (assets/mods/clouds/mod/textures/cloud_noise.png): a tiling 64 x 64 x 64 volume, its slices below each other
(64 x 4096, RGBA8). R the billows (gradient noise swelled by cells, spread evenly over 0..1, so a cover of 0.3 fills about 30 %), G B A
cells of three sizes for the wisps. Run: py tools/clouds/make_noise.py OUT.png"""
import sys
import numpy as np
from PIL import Image

N = 64
rng = np.random.default_rng(3)
at = (np.arange(N) + 0.5) / N
grid = np.stack(np.meshgrid(at, at, at, indexing="ij"), -1)  # z, y, x


def cells(n):  # 1 at a cell's point, 0 far from any; tiles
    points = rng.random((n, n, n, 3))
    g = grid * n
    base = np.floor(g).astype(int)
    best = np.full((N, N, N), 9.0)
    for o in np.ndindex(3, 3, 3):
        c = base + np.array(o) - 1
        w = c % n
        best = np.minimum(best, ((c + points[w[..., 0], w[..., 1], w[..., 2]] - g) ** 2).sum(-1))
    return 1 - np.clip(np.sqrt(best), 0, 1)


def gradient(n):  # tiling Perlin noise
    v = rng.normal(size=(n, n, n, 3))
    v /= np.linalg.norm(v, axis=-1, keepdims=True)
    g = grid * n
    base = np.floor(g).astype(int)
    f = g - base
    s = f * f * f * (f * (f * 6 - 15) + 10)
    out = np.zeros((N, N, N))
    for o in np.ndindex(2, 2, 2):
        o = np.array(o)
        w = (base + o) % n
        out += np.prod(np.where(o, s, 1 - s), -1) * (v[w[..., 0], w[..., 1], w[..., 2]] * (f - o)).sum(-1)
    return out


def spread(a):  # even over 0..1
    r = np.empty(a.size)
    r[np.argsort(a, axis=None)] = np.linspace(0, 1, a.size)
    return r.reshape(a.shape)


billow = sum(gradient(4 << i) * 0.55 ** i for i in range(4))
puffs = cells(4) * 0.6 + cells(8) * 0.28 + cells(16) * 0.12
volume = np.stack([spread(spread(billow) * 0.6 + spread(puffs) * 0.4)] + [spread(cells(n)) for n in (6, 12, 20)], -1)
Image.fromarray((volume * 255 + 0.5).astype(np.uint8).reshape(N * N, N, 4), "RGBA").save(sys.argv[1], optimize=True)
