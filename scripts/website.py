#!/usr/bin/env python3
"""Draws the look of the game's windows for the website, with the numbers of the client.

    uv run --with numpy --with pillow scripts/website.py

Writes web/public/images/wood.webp, a tile of the wood in client/shaders/slab.frag, and web/public/css/drawn.css,
which has the cut edges, the strokes and the icons of client/ui/looks/icons.cc as SVG in custom properties.
"""

import math
import pathlib
import random
import re
import urllib.parse

import numpy as np
from PIL import Image

ROOT = pathlib.Path(__file__).resolve().parent.parent
ICONS = ROOT / "client/ui/looks/icons.cc"
WOOD = ROOT / "web/public/images/wood.webp"
DRAWN = ROOT / "web/public/css/drawn.css"

# Colors of client/ui/looks/dark.h and carve.h.
INK = "#16110e"
BONE = "#ece0c6"
DUST = "#8a7762"
OCHRE = "#dba442"
WORN = "#664d39"

# The names of the client's icons that the website shows.
SHOWN = ("bag", "character", "coin", "guild", "party", "quests", "sword")

# Of the tile in points, and the pixels per point.
WIDE, HIGH, DENSITY = 1024, 768, 1.5


def noise(x, y, across, down, rng):
    """Value noise from 0 to 1 that tiles after `across` x `down` cells."""
    grid = rng.uniform(0, 1, (down, across))
    left, top = np.floor(x).astype(int), np.floor(y).astype(int)
    u, v = x - left, y - top
    u, v = u * u * (3 - 2 * u), v * v * (3 - 2 * v)
    rows, columns = (top % down, (top + 1) % down), (left % across, (left + 1) % across)
    upper = grid[rows[0], columns[0]] * (1 - u) + grid[rows[0], columns[1]] * u
    lower = grid[rows[1], columns[0]] * (1 - u) + grid[rows[1], columns[1]] * u
    return upper * (1 - v) + lower * v


def smoothstep(low, high, x):
    t = np.clip((x - low) / (high - low), 0, 1)
    return t * t * (3 - 2 * t)


def mix(a, b, share):
    return a + (b - a) * share[..., None]


def wood():
    """slab.frag at the border of a window, where the grain is strongest. The CSS veils the middle."""
    rng = np.random.default_rng(11)
    y, x = np.mgrid[0 : int(HIGH * DENSITY), 0 : int(WIDE * DENSITY)] / DENSITY
    u, v = x / WIDE, y / HIGH

    def fine(per_x, per_y):
        across, down = round(WIDE * per_x), round(HIGH * per_y)
        return noise(u * across, v * down, across, down, rng)

    def cloud(per_x, per_y):
        across, down = max(round(WIDE * per_x), 1), max(round(HIGH * per_y), 1)
        shares = [0.5**i / 1.875 for i in range(4)]
        return sum(share * noise(u * across * 2**i, v * down * 2**i, across * 2**i, down * 2**i, rng)
                   for i, share in enumerate(shares))

    char, groove_color, ridge_color = (np.array(color) for color in (
        (0.075, 0.056, 0.048), (0.034, 0.024, 0.021), (0.196, 0.142, 0.110)))
    height = 15 * cloud(0.0021, 0.0135) + 0.5 * fine(0.03, 0.4)
    ring = height % 1
    slope = np.abs(np.gradient(height, axis=0)) + np.abs(np.gradient(height, axis=1))
    soft = np.clip(slope, 0.02, 0.5)
    groove = 1 - smoothstep(0.1, 0.1 + 1.5 * soft, np.abs(ring - 0.5))
    ridge = 1 - smoothstep(0.05, 0.05 + 1.5 * soft, np.abs(ring - 0.72))
    pores = smoothstep(0.66, 0.9, fine(0.05, 1.1))
    cut = 0.45 + 0.9 * cloud(0.006, 0.006)
    color = char * (0.8 + 0.42 * cloud(0.004, 0.02))[..., None]
    color = mix(color, groove_color, np.clip(0.85 * cut * np.maximum(groove, 0.6 * pores), 0, 1))
    color = mix(color, ridge_color, np.clip(0.42 * cut * ridge, 0, 1))
    WOOD.parent.mkdir(exist_ok=True)
    Image.fromarray(np.round(255 * np.clip(color, 0, 1)).astype(np.uint8)).save(WOOD, quality=62, method=6)
    print(WOOD.relative_to(ROOT), WOOD.stat().st_size)


def number(value):
    return f"{value:.2f}".rstrip("0").rstrip(".")


def path(points, closed=True):
    return "M" + "L".join(f"{number(x)} {number(y)}" for x, y in points) + ("Z" if closed else "")


def svg(width, height, body, stretched=False):
    ratio = ' preserveAspectRatio="none"' if stretched else ""
    text = (f'<svg xmlns="http://www.w3.org/2000/svg" width="{number(width)}" height="{number(height)}" '
            f'viewBox="0 0 {number(width)} {number(height)}"{ratio}>{body}</svg>')
    return f"url(\"data:image/svg+xml,{urllib.parse.quote(text, safe=chr(32) + '/=:;,()<>-+.').replace('%22', chr(39))}\")"


def knifed(length, seed, step=15.0, depth=1.5):
    """Points along a side as Knifed() in hand.cc cuts it, the first and the last at one depth."""
    chance = random.Random(seed)
    at, points = step * chance.uniform(0.4, 1.2), [(0.0, depth)]
    while at < length - 0.35 * step:
        points.append((at, depth * (1 + chance.uniform(-1, 1))))
        at += step * chance.uniform(0.45, 1.55)
    return [*points, (length, depth)]


def edges():
    """Masks for the four sides, which repeat along them, and the worn wood on the same cuts."""
    length, thick = 512, 4
    places = {
        "top": lambda x, y: (x, y),
        "bottom": lambda x, y: (x, thick - y),
        "left": lambda x, y: (y, x),
        "right": lambda x, y: (thick - y, x),
    }
    for seed, (side, place) in enumerate(places.items(), 40):
        size = (length, thick) if side in ("top", "bottom") else (thick, length)
        cut = knifed(length, seed)
        inside = [*cut, (length, thick), (0, thick)]
        yield f"cut-{side}", svg(*size, f'<path d="{path([place(*point) for point in inside])}"/>')
        chance = random.Random(seed + 100)
        worn = ""
        for (x, y), (to_x, to_y) in zip(cut, cut[1:]):
            strength = chance.uniform(-0.5, 1.0 if side == "top" else 0.8)
            if strength > 0:
                line = path([place(x, y + 0.5), place(to_x, to_y + 0.5)], closed=False)
                worn += (f'<path d="{line}" stroke="{WORN}" stroke-width="{number(0.8 + 1.2 * strength)}" '
                         f'opacity="{number(0.35 + 0.65 * strength)}"/>')
        yield f"worn-{side}", svg(*size, worn)


def stroke(points, width):
    """The outline of a stroke whose width in points depends on the share of the way."""
    last = len(points) - 1
    sides = ([], [])
    for i, (x, y) in enumerate(points):
        before, after = points[max(i - 1, 0)], points[min(i + 1, last)]
        along = math.hypot(after[0] - before[0], after[1] - before[1])
        normal = (-(after[1] - before[1]) / along, (after[0] - before[0]) / along)
        half = width(i / last) / 2
        for side, sign in zip(sides, (1, -1)):
            side.append((x + sign * half * normal[0], y + sign * half * normal[1]))
    return path(sides[0] + sides[1][::-1])


def strokes():
    chance = random.Random(5)
    drift = [chance.uniform(-1, 1) for _ in range(13)]
    # DrawTabCut() in dark.cc, wide on the left.
    tab = [(100 * i / 12, 4.5 + 0.8 * drift[i] - 1.5 * i / 12) for i in range(13)]
    yield "stroke-tab", svg(100, 8, f'<path fill="{OCHRE}" d="{stroke(tab, lambda s: 3.4 * (1 - s) ** 0.45 + 0.4)}"/>',
                            stretched=True)
    # Under a button and a field.
    for name, color in (("stroke-line", BONE), ("stroke-lit", OCHRE)):
        line = [(100 * i / 12, 2.5 + 0.5 * drift[-i]) for i in range(13)]
        shape = stroke(line, lambda s: 2.2 * max(math.sin(s * math.pi), 0) ** 0.55 + 0.1)
        yield name, svg(100, 5, f'<path fill="{color}" d="{shape}"/>', stretched=True)
    # DrawMainBlock() in slab.cc, whose hatching starts at the left and at the foot.
    way = (math.cos(-0.7), math.sin(-0.7))

    def hatch(x, y):
        length = 15 * chance.uniform(0.55, 1.25)
        points = [(x + length * s * way[0], y + length * s * way[1]) for s in (0, 0.6, 1)]
        return f'<path d="{stroke(points, lambda s: 2.2 * (1 - s * s) + 0.05)}"/>'

    gap = 6.5
    side = "".join(hatch(-1, i * gap / way[0]) for i in range(1, 7))
    yield "hatch-side", svg(16, 6 * gap / way[0], f'<g fill="{INK}">{side}</g>')
    foot = "".join(hatch(i * gap / -way[1], 17) for i in range(13))
    yield "hatch-foot", svg(12 * gap / -way[1], 16, f'<g fill="{INK}">{foot}</g>')
    arrow = stroke([(2, 3), (7, 8.5), (12, 3)], lambda s: 2.2)
    yield "arrow", svg(14, 11, f'<path fill="{BONE}" d="{arrow}"/>')


def icons():
    """The marks of an icon as DrawIcon() draws them, with even lines. The coin is gold, as in the bag."""
    text = ICONS.read_text(encoding="utf-8")
    solid = ("kBody", "kOther", "kOver", "kOtherOver", "kHole")
    shapes = {"kOther": DUST, "kOtherOver": DUST, "kHole": INK}
    lines = {"kScore": INK, "kNick": INK, "kRing": INK}
    for name in SHOWN:
        found = re.search(rf'\{{"{name}",\s*\{{(\{{k.*?\}})\}}\}}', text, re.DOTALL)
        if not found:
            raise SystemExit(f"{ICONS.name} has no icon called {name}")
        body, ink = "", {"coin": OCHRE}.get(name, BONE)
        for kind, quoted, rest in re.findall(r'\{(k\w+),\s*((?:"[^"]*"\s*)+)([^}]*)\}', found.group(1)):
            d = "".join(re.findall(r'"([^"]*)"', quoted))
            width = re.match(r",\s*([\d.]+)f", rest)
            if kind in solid:
                gap = f' stroke="{INK}" stroke-width="9" paint-order="stroke"' if kind.endswith("Over") else ""
                body += f'<path fill="{shapes.get(kind, ink)}"{gap} d="{d}"/>'
            else:
                body += (f'<path fill="none" stroke="{lines.get(kind, ink)}" stroke-width="{width.group(1)}" '
                         f'stroke-linecap="round" d="{d}"/>')
        yield f"icon-{name}", svg(100, 100, body)


def main():
    wood()
    properties = [*edges(), *strokes(), *icons()]
    DRAWN.parent.mkdir(exist_ok=True)
    rows = "".join(f"  --{name}: {value};\n" for name, value in properties)
    DRAWN.write_text(f"/* Written by scripts/website.py. */\n:root {{\n{rows}}}\n", encoding="utf-8")
    print(DRAWN.relative_to(ROOT), DRAWN.stat().st_size)


main()
