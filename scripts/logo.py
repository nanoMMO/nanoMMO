#!/usr/bin/env python3
"""The game's logo, drawn from Cinzel: carved gold with a few deep cracks, and embers burning in the last letters.

    python3 -m venv /tmp/logo && /tmp/logo/bin/pip install numpy scipy pillow
    /tmp/logo/bin/python scripts/logo.py            # client/assets/images/logo.png, for the client
    /tmp/logo/bin/python scripts/logo.py --hd <png> # the whole picture, 6302 pixels wide

The letters are a height field: a ridge along the middle of each stroke, worn down at the cracks, with the
chisel's scratches on it, lit from the top left. The cracks are the borders of Voronoi cells about half a letter
across, bent by noise. The wear grows to the right, where the cracks are wider and the gold has come off the edges,
and the fire shows through what's gone and lights the gold beside it. Each random number comes from a seed, so the
picture is the same each time. Lengths are in ems (EM) or in pixels at a scale of 1, times K.
"""

import argparse
import pathlib

import numpy as np
from PIL import Image, ImageDraw, ImageFont
from scipy import ndimage as nd
from scipy.spatial import cKDTree

ROOT = pathlib.Path(__file__).resolve().parent.parent
FONT = str(ROOT / "client/assets/fonts/Cinzel-Bold.ttf")
WORD = "nanoMMO"
SEED = 6
K = 2.0
POINTS = 420
EM = POINTS * K
TALL = 1.12  # the letters, a little taller than the font's
LEFT, RIGHT, TOP, BOTTOM = (round(v * K) for v in (170, 560, 330, 210))
# Gold, from in shadow to in full light.
GOLD = np.array([(70, 32, 10), (150, 88, 28), (220, 160, 66), (250, 218, 140), (255, 252, 238)], float)
LIGHT = np.array([-0.52, -0.62, 0.59])
# The fire, from its edge to its middle.
EMBER, FLAME, HOTTEST = np.array([(255, 74, 34), (255, 150, 58), (255, 232, 178)], float)
# The client's picture: the part of the whole it keeps, and how wide its letters are. client/ui/logo.cc has where
# the letters are in it.
KEPT = (100, 380, 5422, 1634)
CLIENT_LETTERS = 2000


def gold(light):
    """The colour of gold in so much light, from 0 to 1."""
    at = np.linspace(0, 1, len(GOLD))
    return np.stack([np.interp(np.clip(light, 0, 1), at, GOLD[:, c]) for c in range(3)], axis=-1)


def noise(shape, scale, rng, octaves=4, stretch=1.0):
    """Smooth noise about 0 with a deviation of 1, scale pixels across and stretch times as long."""
    out = np.zeros(shape)
    for octave in range(octaves):
        s = max(scale / 2**octave, 1.0)
        small = rng.standard_normal((int(shape[0] / s) + 4, int(shape[1] / (s * stretch)) + 4))
        layer = nd.zoom(small, (s, s * stretch), order=3)[: shape[0], : shape[1]]
        out += layer / layer.std() * 0.55**octave
    return out / out.std()


def cells(shape, size, rng, bend):
    """Voronoi cells about size across: each pixel's cell, how far it is from the border beside it, and how many."""
    h, w = shape
    count = int(h * w / size**2)
    points = np.c_[rng.uniform(0, h, count), rng.uniform(0, w, count)]
    y, x = np.mgrid[0:h, 0:w].astype(float)
    far, cell = cKDTree(points).query(np.c_[(y + bend[0]).ravel(), (x + bend[1]).ravel()], k=2, workers=4)
    return cell[:, 0].reshape(shape), ((far[:, 1] - far[:, 0]) / 2).reshape(shape), count


def letters():
    """How much of each pixel the word covers, with room round it for the glow, and where it starts and ends."""
    left, top, right, bottom = ImageFont.truetype(FONT, POINTS).getbbox(WORD)
    w, h = right - left, round((bottom - top) * TALL)
    font = ImageFont.truetype(FONT, POINTS * 4)
    left, top, right, bottom = font.getbbox(WORD)
    word = Image.new("L", (right - left, bottom - top))
    ImageDraw.Draw(word).text((-left, -top), WORD, 255, font)
    word = word.resize((round(w * K), round(h * K)), Image.LANCZOS)
    out = Image.new("L", (word.width + LEFT + RIGHT, word.height + TOP + BOTTOM))
    out.paste(word, (LEFT, TOP))
    return np.asarray(out) / 255.0, LEFT, LEFT + word.width


def normals(height):
    dy, dx = np.gradient(height)
    return dx, dy


def draw():
    """The whole picture, on transparent."""
    rng = np.random.default_rng(SEED)
    ink, start, end = letters()
    shape = ink.shape
    h, w = shape
    solid = ink > 0.5
    x = np.clip((np.arange(w)[None, :] - start) / (end - start), 0, 1)
    # How worn each place is, from 0 to 1, more to the right.
    wear = 1 / (1 + np.exp(-3.4 * (noise(shape, EM * 0.34, rng, 2) * 0.8 + 2.6 * (x - 0.7796))))
    bend = [noise(shape, EM * 0.07, rng, 4) * EM * 0.013 for _ in range(2)]
    rough = noise(shape, EM * 0.02, rng, 4)
    plate, to_plate, plates = cells(shape, EM * 0.46, rng, bend)
    # The draws of a second, smaller set of cells that an earlier cut of the logo had. Without them the cracks
    # would fall somewhere else.
    unused = int(h * w / (EM * 0.058) ** 2)
    rng.uniform(size=2 * unused)
    inside = nd.distance_transform_edt(solid)
    uneven = np.clip(1 + 0.5 * noise(shape, EM * 0.09, rng, 2) + 0.15 * rough, 0, None)
    rng.uniform(size=unused)

    # What's left of the gold: between the cracks, and in from the edges where it's worn.
    crack = EM * 0.0161 * np.clip(wear * 1.2 + 0.22, 0, 1.2) * uneven
    keep = solid & (to_plate > crack)
    keep &= inside > EM * 0.008 * np.clip(rough * 0.8 + wear * 2 - 0.9, 0, None)
    cover = nd.gaussian_filter(keep.astype(float), 0.6 * K**0.5) * np.where(solid, 1, ink)

    # Carved, then lit: each plate a little askew, and dark in the cracks' lips.
    to_crack = nd.distance_transform_edt(keep)
    height = nd.gaussian_filter(np.minimum(inside, EM * 0.075), 1.6 * K)
    height += nd.gaussian_filter(np.minimum(to_crack, EM * 0.012), 0.7 * K)
    height += K * 0.22 * noise(shape, EM * 0.05, rng, 3)
    close = np.random.default_rng(SEED + 100)
    height += K * 0.085 * noise(shape, EM * 0.008, close, 3)
    height += K * 0.10 * np.minimum(noise(shape, EM * 0.011, close, 3), -0.9)
    height += K * 0.055 * noise(shape, EM * 0.004, close, 2, stretch=11)
    dy, dx = np.gradient(height)
    rng.normal(size=(2, unused))
    slab = rng.normal(0, 0.13, (2, plates))
    dy += slab[0][plate]
    dx += slab[1][plate]
    nz = 1 / np.sqrt(dx**2 + dy**2 + 1)
    nx, ny = -dx * nz, -dy * nz
    lit = np.clip(nx * LIGHT[0] + ny * LIGHT[1] + nz * LIGHT[2], 0, 1)
    half = LIGHT + [0, 0, 1]
    half /= np.linalg.norm(half)
    shine = np.clip(nx * half[0] + ny * half[1] + nz * half[2], 0, 1) ** 26
    colour = gold(0.10 + 0.92 * lit**1.15 + 0.62 * shine)
    colour *= (1 - 0.42 * np.exp(-to_crack / (EM * 0.0055)))[..., None]
    below = np.clip(ny * 0.85 + nx * 0.25, 0, 1) * (0.35 + 0.9 * wear) * 0.10
    colour += below[..., None] * (EMBER * 0.55 + FLAME * 0.45)

    # The fire: hottest in the thin cracks, seen through what's gone, lighting the gold beside it and the air.
    hole = solid & ~keep
    heat = hole * np.clip(wear * 1.5 - 0.12, 0, 1.15) * np.clip(0.75 + 0.4 * noise(shape, EM * 0.12, rng, 3), 0.1, 1.5)
    heat *= 1.5 * np.clip(1.25 - nd.distance_transform_edt(hole) / (EM * 0.030), 0.12, 1)
    near, far, wide = (nd.gaussian_filter(heat, EM * reach) for reach in (0.008, 0.04, 0.20))
    colour += (near * 0.9 * cover)[..., None] * FLAME
    core = np.clip(heat * 0.9 + near * 0.5, 0, 1.4)[..., None]
    fire = EMBER * np.clip(core, 0, 1)
    fire += (FLAME - EMBER) * np.clip(core * 1.3 - 0.45, 0, 1)
    fire += (HOTTEST - FLAME) * np.clip(core * 1.6 - 1.25, 0, 1)
    glow = fire * hole[..., None] * 0.9 + (far * 0.75 + wide * 1.15)[..., None] * EMBER

    # The glow over the gold, with as much alpha around the letters as its light needs.
    over = np.clip(colour, 0, 255) / 255 * cover[..., None]
    seen = 1 - (1 - over) * (1 - np.clip(glow / 255, 0, 1) * (1 - 0.55 * cover[..., None]))
    alpha = np.clip(np.maximum(cover, seen.max(axis=2)), 0, 1)
    colour = np.clip(255 * seen / np.maximum(alpha, 1e-3)[..., None], 0, 255)
    return Image.fromarray(np.dstack([colour, alpha * 255]).astype(np.uint8), "RGBA")


def for_client(whole):
    """The part the client shows, its glow fading out before the edges."""
    part = np.asarray(whole.crop(KEPT)).astype(float)
    h, w = part.shape[:2]
    y, x = np.mgrid[0:h, 0:w]
    edge = np.minimum(np.minimum(x, w - 1 - x), np.minimum(y, h - 1 - y))
    part[..., 3] *= np.clip(edge / 200, 0, 1)
    word = whole.width - LEFT - RIGHT
    size = (round(w * CLIENT_LETTERS / word), round(h * CLIENT_LETTERS / word))
    # Resized with its colours times its alpha, or the clear pixels' black would darken the edges.
    part[..., :3] *= part[..., 3:] / 255
    small = np.dstack([np.asarray(Image.fromarray(part[..., c].astype(np.float32)).resize(size, Image.LANCZOS)) for c in range(4)])
    small[..., 3] = np.clip(small[..., 3], 0, 255)
    small[..., :3] = np.clip(small[..., :3] * 255 / np.maximum(small[..., 3:], 1), 0, 255)
    # Clear pixels are gold too, as the smaller copies the client draws from mix them in.
    small[small[..., 3] < 3] = (*gold(0.5), 0)
    return Image.fromarray(small.round().astype(np.uint8), "RGBA")


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--hd", type=pathlib.Path, help="write the whole picture here instead")
    args = parser.parse_args()
    whole = draw()
    if args.hd:
        whole.save(args.hd)
        return
    out = ROOT / "client/assets/images/logo.png"
    out.parent.mkdir(exist_ok=True)
    for_client(whole).save(out, optimize=True)
    print(f"{out.relative_to(ROOT)}, {out.stat().st_size // 1024} KB")


if __name__ == "__main__":
    main()
