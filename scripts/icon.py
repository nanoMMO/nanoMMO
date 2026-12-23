#!/usr/bin/env python3
"""Draws the icons of the macOS and Windows clients, the N of the logo in white on black. Needs a Mac for iconutil.

    python3 -m venv /tmp/logo && /tmp/logo/bin/pip install skia-python
    /tmp/logo/bin/python scripts/icon.py

macOS rounds no corners by itself, so the tile has the margin and the radius of Apple's icon grid.
"""

import pathlib
import struct
import subprocess
import tempfile

import skia

ROOT = pathlib.Path(__file__).resolve().parent.parent
FONT = str(ROOT / "client/assets/fonts/Cinzel-Bold.ttf")
WHITE, BLACK, RIM = 0xFFF7F2E6, 0xFF14110F, 0xFF3A332C
ICO_SIZES = (16, 24, 32, 48, 64, 128, 256)


def drawn(size, margin):
    """PNG of the icon. The margin and the letter are fractions of the size."""
    surface = skia.Surface(size, size)
    canvas = surface.getCanvas()
    canvas.clear(skia.ColorTRANSPARENT)
    canvas.scale(size, size)
    side = 1 - 2 * margin
    tile = skia.RRect.MakeRectXY(skia.Rect.MakeXYWH(margin, margin, side, side), 0.225 * side, 0.225 * side)
    canvas.drawRRect(tile, skia.Paint(Color=BLACK, AntiAlias=True))
    rim = skia.RRect(tile)
    rim.inset(0.008 * side, 0.008 * side)
    canvas.drawRRect(rim, skia.Paint(Color=RIM, AntiAlias=True, Style=skia.Paint.kStroke_Style, StrokeWidth=0.016 * side))
    font = skia.Font(skia.Typeface.MakeFromFile(FONT), 1000)
    letter = skia.Path(font.getPath(font.textToGlyphs("N")[0]))
    box = letter.computeTightBounds()
    scale = 0.62 * side / box.width()
    canvas.translate(0.5, 0.5)
    canvas.scale(scale, scale)
    canvas.translate(-box.centerX(), -box.centerY())
    # The thin strokes of the font vanish at 16 pixels.
    canvas.drawPath(letter, skia.Paint(Color=WHITE, AntiAlias=True, Style=skia.Paint.kStrokeAndFill_Style,
                                       StrokeWidth=max(6, 420 / size * 2)))
    return bytes(surface.makeImageSnapshot().encodeToData(skia.kPNG, 100))


def write_icns(out):
    with tempfile.TemporaryDirectory() as folder:
        icons = pathlib.Path(folder) / "nanoMMO.iconset"
        icons.mkdir()
        for size in (16, 32, 128, 256, 512):
            (icons / f"icon_{size}x{size}.png").write_bytes(drawn(size, 0.098))
            (icons / f"icon_{size}x{size}@2x.png").write_bytes(drawn(2 * size, 0.098))
        subprocess.run(["iconutil", "--convert", "icns", "--output", str(out), str(icons)], check=True)


def write_ico(out):
    pictures = [drawn(size, 0) for size in ICO_SIZES]
    header = struct.pack("<HHH", 0, 1, len(pictures))
    at = len(header) + 16 * len(pictures)
    entries = b""
    for size, picture in zip(ICO_SIZES, pictures):
        entries += struct.pack("<BBBBHHII", size % 256, size % 256, 0, 0, 1, 32, len(picture), at)
        at += len(picture)
    out.write_bytes(header + entries + b"".join(pictures))


if __name__ == "__main__":
    write_icns(ROOT / "client/ports/macos/nanoMMO.icns")
    write_ico(ROOT / "client/ports/windows/nanoMMO.ico")
