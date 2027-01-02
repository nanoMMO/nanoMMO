#!/usr/bin/env python3
"""Draws the masks that give the pictures of the docs a rough edge, which fades out in patches of several sizes.

    uv run --with numpy --with pillow scripts/edges.py

Writes docs/assets/edges/<name>.webp. Black with an alpha channel, for `mask-image` in theme.css.
"""

import pathlib

import numpy as np
from PIL import Image

FOLDER = pathlib.Path(__file__).resolve().parent.parent / "docs/assets/edges"
# Name, width, height and seed. The wide ones are for the home page.
MASKS = (("1", 480, 270, 3), ("2", 480, 270, 14), ("3", 480, 270, 27), ("wide", 720, 300, 8), ("tall", 360, 300, 5))
FADE = 0.15  # How far the edge reaches into the picture, as a fraction of the height.


def smooth(x):
    x = np.clip(x, 0, 1)
    return x * x * x * (x * (6 * x - 15) + 10)


def noise(x, y, rng):
    """Value noise from -1 to 1, a cell per unit."""
    left, top = np.floor(x).astype(int), np.floor(y).astype(int)
    grid = rng.uniform(-1, 1, (int(top.max() - top.min()) + 2, int(left.max() - left.min()) + 2))
    column, row = left - left.min(), top - top.min()
    u, v = smooth(x - left), smooth(y - top)
    upper = grid[row, column] * (1 - u) + grid[row, column + 1] * u
    lower = grid[row + 1, column] * (1 - u) + grid[row + 1, column + 1] * u
    return upper * (1 - v) + lower * v


def octaves(x, y, rng, count):
    return sum(noise(x * 2**i, y * 2**i, rng) * 0.55**i for i in range(count))


def edge(width, height, seed):
    """Alpha from 0 to 1. Noise moves the edge in and out, by more where the picture is already thin."""
    rng = np.random.default_rng(seed)
    y, x = np.mgrid[0:height, 0:width] / height
    ratio = width / height
    bend_x, bend_y = octaves(5 * x, 5 * y, rng, 2), octaves(5 * x, 5 * y, rng, 2)
    border = np.minimum(np.minimum(x, ratio - x), np.minimum(y, 1 - y)) / FADE
    rough = octaves(3.2 * x + 0.5 * bend_x, 3.2 * y + 0.5 * bend_y, rng, 5)
    return smooth((border - 0.1 + 0.42 * rough) / 0.95) * smooth(border / 0.4)


FOLDER.mkdir(exist_ok=True)
for name, width, height, seed in MASKS:
    pixels = np.zeros((height, width, 4), np.uint8)
    pixels[..., 3] = np.round(255 * edge(width, height, seed))
    path = FOLDER / f"{name}.webp"
    Image.fromarray(pixels).save(path, quality=0, alpha_quality=100, method=6)
    print(path.name, path.stat().st_size)
