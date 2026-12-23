#!/usr/bin/env python3
"""Draws the game's logo in Cinzel, with white letters and a black edge with mitered corners.

    python3 -m venv /tmp/logo && /tmp/logo/bin/pip install skia-python
    /tmp/logo/bin/python scripts/logo.py                # client/assets/images/logo.png and docs/assets/logo-letters.svg
    /tmp/logo/bin/python scripts/logo.py --hd <png>     # 3200 pixels wide, for videos
    /tmp/logo/bin/python scripts/logo.py --plain <svg>  # white letters alone, for a dark page at a small size

The edge is outside the letters, which keep the shapes of the font. Lengths are in ems.
"""

import argparse
import pathlib

import skia

ROOT = pathlib.Path(__file__).resolve().parent.parent
FONT = str(ROOT / "client/assets/fonts/Cinzel-Bold.ttf")
WORD = "nanoMMO"
EM = 1000
APART = 0.035
EDGE = 0.0425
# Extra stroke width for the plain logo, since the thin strokes vanish at 125 px.
PLAIN = 0.006
WHITE = "#f7f2e6"
BLACK = "#0b0909"
# Width of the letters and the margin around them in the client's image, in pixels.
CLIENT_LETTERS = 2000
CLIENT_ROOM = 24
HD_WIDTH, HD_LETTERS = 3200, 2923
COMMANDS = {
    skia.Path.kMove_Verb: "M",
    skia.Path.kLine_Verb: "L",
    skia.Path.kQuad_Verb: "Q",
    skia.Path.kCubic_Verb: "C",
    skia.Path.kClose_Verb: "Z",
}


def letters():
    """Outline of the word, with its bounding box at the origin."""
    font = skia.Font(skia.Typeface.MakeFromFile(FONT), EM)
    word, x = skia.Path(), 0
    for letter in WORD:
        glyph = font.textToGlyphs(letter)[0]
        outline = skia.Path(font.getPath(glyph))
        outline.offset(x, 0)
        word.addPath(outline)
        x += font.getWidths([glyph])[0] + APART * EM
    word = skia.Simplify(word)
    box = word.computeTightBounds()
    word.offset(-box.left(), -box.top())
    return word


def grown(word, by):
    """Outline grown by a number of ems on all sides."""
    pen = skia.Paint(Style=skia.Paint.kStroke_Style, StrokeWidth=2 * by * EM, StrokeJoin=skia.Paint.kMiter_Join, StrokeMiter=6)
    line = skia.Path()
    pen.getFillPath(word, line)
    return skia.Op(line, word, skia.PathOp.kUnion_PathOp)


def draw(layers, width, height, left, top, scale, out):
    surface = skia.Surface(width, height)
    canvas = surface.getCanvas()
    canvas.clear(skia.ColorTRANSPARENT)
    canvas.translate(left, top)
    canvas.scale(scale, scale)
    for path, color in layers:
        canvas.drawPath(path, skia.Paint(Color=0xFF000000 | int(color[1:], 16), AntiAlias=True))
    surface.makeImageSnapshot().save(str(out), skia.kPNG)


def write_svg(layers, out):
    box = layers[0][0].computeTightBounds()
    paths = []
    for path, color in layers:
        path = skia.Path(path)
        path.offset(-box.left(), -box.top())
        d = "".join(COMMANDS[verb] + " ".join(f"{p.x():.1f} {p.y():.1f}" for p in points[verb != skia.Path.kMove_Verb :])
                    for verb, points in path if verb != skia.Path.kDone_Verb)
        rule = ' fill-rule="evenodd"' if path.getFillType() == skia.PathFillType.kEvenOdd else ""
        paths.append(f'<path fill="{color}"{rule} d="{d}"/>')
    width, height = round(box.width() + 0.5), round(box.height() + 0.5)
    out.write_text(f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 {width} {height}">{"".join(paths)}</svg>\n')
    print(f"{out}: {width} by {height}")


def main():
    parser = argparse.ArgumentParser(description=__doc__.split("\n", 1)[0])
    parser.add_argument("--hd", type=pathlib.Path)
    parser.add_argument("--plain", type=pathlib.Path)
    args = parser.parse_args()
    word = letters()
    box = word.computeTightBounds()
    whole = [(grown(word, EDGE), BLACK), (word, WHITE)]
    if args.hd:
        scale = HD_LETTERS / box.width()
        room = (HD_WIDTH - HD_LETTERS) // 2
        draw(whole, HD_WIDTH, round(box.height() * scale) + 2 * room, room, room, scale, args.hd)
    if args.plain:
        write_svg([(grown(word, PLAIN), WHITE)], args.plain)
    if args.hd or args.plain:
        return
    scale = CLIENT_LETTERS / box.width()
    room = CLIENT_ROOM + round(EDGE * EM * scale)
    width, height = CLIENT_LETTERS + 2 * room, round(box.height() * scale) + 2 * room
    out = ROOT / "client/assets/images/logo.png"
    draw(whole, width, height, room, room, scale, out)
    print(f"{out}: {width} by {height}, its letters from {room}, {room} to {width - room}, {height - room}")
    write_svg(whole, ROOT / "docs/assets/logo-letters.svg")


if __name__ == "__main__":
    main()
