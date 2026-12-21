#!/usr/bin/env python3
"""The game's logo, drawn from Cinzel: carved gold, cracked, whose last letters blow away as dust.

    python3 -m venv /tmp/logo && /tmp/logo/bin/pip install numpy scipy pillow
    /tmp/logo/bin/python scripts/logo.py            # client/assets/images/logo.png, for the client
    /tmp/logo/bin/python scripts/logo.py --hd <png> # the whole picture, 6302 pixels wide

The letters are a height field: a ridge along the middle of each stroke, worn down at the cracks, with the
chisel's scratches on it, lit from the top left. The cracks are the borders of two sets of Voronoi cells, bent by
noise, and the wear grows to the right, where small cells fall out and turn to dust. Each random number comes from
a seed, so the picture is the same each time. Lengths are in ems (EM) or in pixels at a scale of 1, times K.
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
GOLD = np.array([(24, 9, 5), (88, 42, 14), (176, 112, 38), (238, 198, 116), (255, 250, 232)], float)
LIGHT = np.array([-0.52, -0.62, 0.59])
EMBERS = np.array([255, 108, 45.0])  # the light from below, off the login screen's embers
# The client's picture: the part of the whole it keeps, and how wide its letters are. client/ui/logo.cc has where
# the letters are in it.
KEPT = (260, 200, 6260, 1440)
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
    """How much of each pixel the word covers, with room round it for the dust, and where it starts and ends."""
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
    wear = 1 / (1 + np.exp(-3.4 * (noise(shape, EM * 0.34, rng, 2) * 0.8 + 2.6 * (x - 0.788))))
    bend = [noise(shape, EM * 0.07, rng, 4) * EM * 0.013 for _ in range(2)]
    fine = noise(shape, EM * 0.02, rng, 4)
    big, to_big, bigs = cells(shape, EM * 0.20, rng, bend)
    small, to_small, smalls = cells(shape, EM * 0.058, rng, [b * 0.6 for b in bend])
    inside = nd.distance_transform_edt(solid)
    uneven = np.clip(1 + 0.5 * noise(shape, EM * 0.09, rng, 2) + 0.15 * fine, 0, None)

    # The small cells that fell out, from the edges in where it's worn.
    each = np.arange(smalls)
    depth = nd.maximum(inside, small, each)
    worn = nd.mean(wear, small, each)
    area = nd.sum(solid, small, each)
    falls = 0.62 * worn**2.4 * np.clip(1.7 - depth / (EM * 0.045), 0.16, 1.5)
    gone = (rng.uniform(size=smalls) < falls) & (area > 0)

    # What's left: between the cracks, which run round the big cells and, where it's worn, the small ones.
    crack = EM * 0.0062 * np.clip(wear * 1.2 + 0.22, 0, 1.2) * uneven
    hair = EM * 0.0050 * np.clip(wear * 2 - 0.75, 0, 1.2) * uneven
    gap = np.minimum(to_big - crack, to_small * np.where(hair > 0, 1, 9) - hair)
    keep = solid & (gap > 0) & ~gone[small]
    keep &= inside > EM * 0.008 * np.clip(fine * 0.8 + wear * 2 - 0.9, 0, None)
    cover = nd.gaussian_filter(keep.astype(float), 0.6 * K**0.5) * np.where(solid, 1, ink)

    # Carved, then lit: each plate a little askew, dark in the cracks' lips, with the embers' light from below.
    to_crack = nd.distance_transform_edt(keep)
    height = nd.gaussian_filter(np.minimum(inside, EM * 0.075), 1.6 * K)
    height += nd.gaussian_filter(np.minimum(to_crack, EM * 0.012), 0.7 * K)
    height += K * (0.22 * noise(shape, EM * 0.05, rng, 3) + 0.10 * fine)
    close = np.random.default_rng(SEED + 100)
    height += K * 0.085 * noise(shape, EM * 0.008, close, 3)
    height += K * 0.10 * np.minimum(noise(shape, EM * 0.011, close, 3), -0.9)
    height += K * 0.055 * noise(shape, EM * 0.004, close, 2, stretch=11)
    dy, dx = np.gradient(height)
    askew = rng.normal(0, 1, (2, smalls)) * np.clip(worn * 1.5 - 0.1, 0, 1) * 0.42
    slab = rng.normal(0, 0.13, (2, bigs))
    dy += askew[0][small] + slab[0][big]
    dx += askew[1][small] + slab[1][big]
    nz = 1 / np.sqrt(dx**2 + dy**2 + 1)
    nx, ny = -dx * nz, -dy * nz
    lit = np.clip(nx * LIGHT[0] + ny * LIGHT[1] + nz * LIGHT[2], 0, 1)
    half = LIGHT + [0, 0, 1]
    half /= np.linalg.norm(half)
    shine = np.clip(nx * half[0] + ny * half[1] + nz * half[2], 0, 1) ** 26
    colour = gold(0.10 + 0.92 * lit**1.15 + 0.62 * shine + 0.022 * fine)
    colour *= (1 - 0.42 * np.exp(-to_crack / (EM * 0.0055)))[..., None]
    colour += (np.clip(ny * 0.85 + nx * 0.25, 0, 1) * (0.35 + 0.9 * wear) * 0.08)[..., None] * EMBERS

    # Chips and dust, over the letters.
    air = np.zeros((h, w, 3))
    thick = np.zeros(shape)

    def put(at, tone, much):
        air[at] = air[at] * (1 - much[..., None]) + tone * much[..., None]
        thick[at] = thick[at] * (1 - much) + much

    boxes = nd.find_objects(small + 1)
    loose = np.flatnonzero((area > 60 * K * K) & (worn > 0.30))
    odds = worn[loose] ** 2.5
    for i in rng.choice(loose, 2600, p=odds / odds.sum()):
        box = boxes[i]
        chip = ((small[box] == i) & solid[box]).astype(np.float32)
        far = rng.exponential(0.62)
        size = np.clip(rng.uniform(0.07, 0.24) * rng.uniform(0.8, 1.2) * (1 - far * 0.4), 0.05, 1.1)
        chip = nd.zoom(chip, (size * rng.uniform(0.45, 1), size), order=1)
        chip = np.clip(nd.gaussian_filter(nd.rotate(chip, rng.uniform(0, 360), order=1), 0.5) * 1.25, 0, 1)
        if min(chip.shape) < 2:
            continue
        left = int((box[1].start + box[1].stop) / 2 + EM * (far * 1.15 + rng.normal(0, 0.05)))
        rise = 0.50 * far**1.2 + 0.10 * np.sin(far * 5 + rng.normal(0, 0.5)) + rng.normal(0, 0.06)
        top = int((box[0].start + box[0].stop) / 2 - EM * rise)
        if top < 2 or left < 2 or top + chip.shape[0] >= h - 2 or left + chip.shape[1] >= w - 2:
            continue
        v, u = np.mgrid[0 : chip.shape[0], 0 : chip.shape[1]] / np.array(chip.shape).reshape(2, 1, 1) - 0.5
        turn = rng.uniform(0, 2 * np.pi)
        tone = gold(rng.beta(1.5, 1.7) - (u * np.cos(turn) + v * np.sin(turn)) * 0.45)
        at = np.s_[top : top + chip.shape[0], left : left + chip.shape[1]]
        put(at, tone, chip * np.clip(1.15 - far * 0.55, 0.25, 1))

    # Half the dust still hangs where the cells were, which keeps the letters' shape. The wind has the rest.
    dust = np.random.default_rng(SEED + 200)
    rim = (wear > 0.80) & (inside < EM * 0.012)
    count = round(46000 * K**1.15)
    y0, x0 = np.divmod(dust.choice(np.flatnonzero((solid & (gone[small] | rim)).ravel()), count), w)
    hangs = dust.uniform(size=count) < 0.52
    far = np.where(hangs, dust.exponential(0.018, count), dust.exponential(0.52, count))
    sway = dust.normal(0, 1, (2, count)) * (0.004 + 0.085 * np.sqrt(far))
    xs = x0 + EM * (far * 1.2 + sway[0])
    ys = y0 - EM * (0.50 * far**1.2 + 0.09 * np.sin(far * 5) + sway[1])
    radii = K * np.clip(dust.lognormal(-0.75, 0.45, count), 0.22, 1.9) * np.clip(1.1 - far * 0.25, 0.5, 1)
    tones = gold(0.22 + 0.78 * dust.beta(1.7, 1.5, count))
    much = np.clip(1.1 - far * 0.42, 0.12, 1)
    edge = 9 * K
    shown = (xs > edge) & (ys > edge) & (xs < w - edge) & (ys < h - edge)
    for px, py, r, tone, o in zip(xs[shown], ys[shown], radii[shown], tones[shown], much[shown]):
        reach, cx, cy = int(r * 1.6 + 1.5), int(px), int(py)
        v, u = np.mgrid[-reach : reach + 1, -reach : reach + 1]
        speck = np.clip(r + 0.5 - np.hypot(u - (px - cx), v - (py - cy)), 0, 1) * o
        put(np.s_[cy - reach : cy + reach + 1, cx - reach : cx + reach + 1], tone, speck)

    over = np.clip(colour, 0, 255) * cover[..., None] * (1 - thick[..., None]) + air
    alpha = cover + thick - cover * thick
    colour = np.clip(over / np.maximum(alpha, 1e-3)[..., None], 0, 255)
    return Image.fromarray(np.dstack([colour, alpha * 255]).astype(np.uint8), "RGBA")


def for_client(whole):
    """The part the client shows, its dust fading out before the edges."""
    part = np.asarray(whole.crop(KEPT)).astype(float)
    h, w = part.shape[:2]
    y, x = np.mgrid[0:h, 0:w]
    part[..., 3] *= np.clip(np.minimum(y / 260, (w - x) / 700), 0, 1)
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
