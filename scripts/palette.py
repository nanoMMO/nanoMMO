#!/usr/bin/env python3
"""Draws the colors of the game as pictures for docs/design.md.

  python3 scripts/palette.py update   writes docs/screens/palette/
  python3 scripts/palette.py check    fails when a picture there is out of date

The colors come from data/ and from the headers of the interface. The lint stage
of the Dockerfile runs the check.
"""

import re
import sys
from xml.sax.saxutils import escape

from po import ROOT, Error, field, read_text_format

OUT = "docs/screens/palette"
WORLD = "data/world.txtpb"
FACTIONS = "data/factions.txtpb"

HOURS = [("day", "Day"), ("dusk", "Dusk"), ("night", "Night")]
SKY = [("zenith", "Zenith"), ("horizon", "Horizon"),
       ("sunlight", "Sunlight"), ("ambient", "Ambient")]
GROUND = [("sand", "Sand"), ("grass", "Grass"), ("rock", "Rock"), ("snow", "Peaks")]
INKS = ["paper", "key", "ground", "earth", "foliage", "shadow", "accent", "sky"]

# The interface's constants, by header, with the names the docs use.
INTERFACE = [
    ("Wood and paper", "client/ui/looks/carve.h",
     [("kInk", "Ink"), ("kUncut", "Uncut wood"), ("kWaiting", "Waiting"),
      ("kBone", "Bone"), ("kSheet", "Cream")]),
    ("Accents", "client/ui/looks/carve.h",
     [("kRed", "Red"), ("kOchre", "Mustard"), ("kGreen", "Green")]),
    ("Names over heads", "client/ui/looks/palette.h",
     [("kOurSide", "Our side"), ("kTheirSide", "Their side"),
      ("kMonsterName", "Monsters"), ("kNpcName", "NPCs")]),
    ("Numbers", "client/ui/looks/palette.h",
     [("kHurt", "Damage taken"), ("kHealed", "Healing")]),
]

MARGIN = 20
LABEL = 150
WIDE = 96
TALL = 44
ROW = TALL + 38


def of_shares(value, where):
    """#RRGGBB of a color given as three shares from 0 to 1."""
    if len(value) != 3:
        raise Error(f"{where}: expected red, green and blue, got {value!r}")
    return "#" + "".join(f"{round(255 * min(float(c), 1.0)):02X}" for c in value)


def of_number(value):
    """#RRGGBB of 0xRRGGBBAA."""
    return f"#{int(value, 0) >> 8:06X}"


def land_rows(biome):
    name = field(biome, "name")
    rows = [("Ground", [(label, of_number(field(biome, key))) for key, label in GROUND])]
    for hour, label in HOURS:
        sky = field(biome, hour)
        if sky:
            rows.append((f"Sky, {label.lower()}",
                         [(part, of_shares(field(sky, key), f"{name} {hour} {key}"))
                          for key, part in SKY if field(sky, key)]))
    printed = [("Hues", field(biome, "hues"))]
    printed += [(f"Inks, {label.lower()}", field(field(biome, hour, []), "inks"))
                for hour, label in HOURS]
    for label, inks in printed:
        if inks:
            rows.append((label, [(ink.capitalize(), of_shares(field(inks, ink), f"{name} {ink}"))
                                 for ink in INKS]))
    return rows


def interface_rows():
    rows = []
    for label, header, names in INTERFACE:
        text = (ROOT / header).read_text(encoding="utf-8")
        found = dict(re.findall(r"ImU32 (k\w+) = IM_COL32\((\d+, \d+, \d+), \d+\);", text))
        swatches = []
        for constant, name in names:
            if constant not in found:
                raise Error(f"{header}: no color {constant}")
            red, green, blue = (int(c) for c in found[constant].split(","))
            swatches.append((name, f"#{red:02X}{green:02X}{blue:02X}"))
        rows.append((label, swatches))
    return rows


def drawn(title, rows):
    across = max(len(swatches) for _, swatches in rows)
    width = 2 * MARGIN + LABEL + across * WIDE
    height = 2 * MARGIN + 34 + len(rows) * ROW
    out = [
        f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 {width} {height}" '
        f'width="{width}" height="{height}" font-family="sans-serif" fill="#ECE0C6">',
        f"<title>{escape(title)}</title>",
        f'<rect width="{width}" height="{height}" rx="8" fill="#16110E"/>',
        f'<text x="{MARGIN}" y="{MARGIN + 16}" font-size="18" font-weight="bold">'
        f"{escape(title)}</text>",
    ]
    for i, (label, swatches) in enumerate(rows):
        top = MARGIN + 34 + i * ROW
        out.append(f'<text x="{MARGIN}" y="{top + TALL / 2 + 5:g}" font-size="14">'
                   f"{escape(label)}</text>")
        for j, (name, color) in enumerate(swatches):
            left = MARGIN + LABEL + j * WIDE
            out += [
                f'<rect x="{left}" y="{top}" width="{WIDE - 8}" height="{TALL}" rx="3" '
                f'fill="{color}" stroke="#4E4036"/>',
                f'<text x="{left}" y="{top + TALL + 14}" font-size="11">{escape(name)}</text>',
                f'<text x="{left}" y="{top + TALL + 27}" font-size="10" fill="#96806A" '
                f'font-family="monospace">{color}</text>',
            ]
    return "\n".join([*out, "</svg>", ""])


def pictures():
    """The name of each picture and the SVG."""
    world = read_text_format(WORLD)
    biomes = {field(value, "name"): value for key, value in world if key == "biomes"}
    out = {}
    for land in (value for key, value in world if key == "lands"):
        name = field(land, "name")
        biome = biomes.get(field(land, "biome"))
        if biome is None:
            raise Error(f"{WORLD}: {name} has no biome")
        out[name.lower().replace(" ", "-")] = drawn(name, land_rows(biome))
    factions = [value for key, value in read_text_format(FACTIONS) if key == "factions"]
    out["factions"] = drawn("Factions", [
        ("Cloth and names", [(field(f, "name"), of_number(field(f, "color")))
                             for f in factions])])
    out["interface"] = drawn("Interface", interface_rows())
    return out


def main():
    mode = sys.argv[1] if len(sys.argv) == 2 else ""
    if mode not in ("update", "check"):
        sys.exit(__doc__)
    folder = ROOT / OUT
    wanted = {folder / f"{name}.svg": svg for name, svg in pictures().items()}
    if mode == "update":
        folder.mkdir(parents=True, exist_ok=True)
        for path, svg in wanted.items():
            path.write_text(svg, encoding="utf-8")
        return
    stale = [path for path, svg in wanted.items()
             if not path.exists() or path.read_text(encoding="utf-8") != svg]
    stale += sorted(set(folder.glob("*.svg")) - set(wanted))
    if stale:
        names = ", ".join(str(path.relative_to(ROOT)) for path in stale)
        raise Error(f"out of date, run scripts/palette.py update: {names}")


if __name__ == "__main__":
    try:
        main()
    except (Error, OSError) as error:
        sys.exit(f"palette.py: {error}")
