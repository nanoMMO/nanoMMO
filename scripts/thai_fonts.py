#!/usr/bin/env python3
"""Makes the client's Thai fonts from Noto Sans Thai, client/assets/fonts/NotoSansThai-*.ttf.

    curl -Lo /tmp/thai.ttf 'https://github.com/google/fonts/raw/main/ofl/notosansthai/NotoSansThai%5Bwdth,wght%5D.ttf'
    uv run --with fonttools scripts/thai_fonts.py /tmp/thai.ttf

ImGui draws a glyph per code point, without the font's layout tables. A tone mark over a vowel, and marks over a
consonant with a tall stem, need other glyphs, which the font has without a code point. They get the unassigned ones at
the end of the Thai block, U+0E5C to U+0E73, that StackThai() in client/i18n/thai.cc writes.
"""

import pathlib
import sys

from fontTools import subset
from fontTools.pens.ttGlyphPen import TTGlyphPen
from fontTools.pens.transformPen import TransformPen
from fontTools.ttLib import TTFont
from fontTools.varLib.instancer import instantiateVariableFont

FONTS = pathlib.Path(__file__).resolve().parent.parent / "client/assets/fonts"
WEIGHTS = {"Regular": 400, "SemiBold": 600}
TONES = range(0x0E48, 0x0E4D)
UPPER_VOWELS = (0x0E31, 0x0E34, 0x0E35, 0x0E36, 0x0E37, 0x0E47, 0x0E4D)
# In thousandths of an em, where the layout tables put a tone mark over a vowel on PO PLA.
TALL_SHIFT = -127


def shifted(font, name, x):
    """Adds a copy of a glyph moved by x thousandths of an em, and returns the name."""
    x = round(x * font["head"].unitsPerEm / 1000)
    pen = TTGlyphPen(None)
    font.getGlyphSet()[name].draw(TransformPen(pen, (1, 0, 0, 1, x, 0)))
    made = f"{name}.tall"
    glyph = pen.glyph()
    font["glyf"][made] = glyph
    font.setGlyphOrder(font["glyf"].glyphOrder)
    glyph.recalcBounds(font["glyf"])
    font["hmtx"][made] = (0, glyph.xMin)
    return made


def codes(font):
    """The glyph of each added code point, in the order of client/i18n/thai.cc."""
    raised = [f"uni{tone:04X}.small" for tone in TONES]
    names = raised + [f"uni{tone:04X}.narrow" for tone in TONES]
    names += [shifted(font, name, TALL_SHIFT) for name in raised]
    names += [f"uni{vowel:04X}.narrow" for vowel in UPPER_VOWELS]
    names += ["uni0E0D.less", "uni0E10.less"]
    return dict(enumerate(names, 0x0E5C))


def main():
    for style, weight in WEIGHTS.items():
        font = TTFont(sys.argv[1])
        instantiateVariableFont(font, {"wght": weight, "wdth": 100}, inplace=True)
        added = codes(font)
        for table in font["cmap"].tables:
            if table.isUnicode():
                table.cmap.update(added)
        options = subset.Options(layout_features=[], hinting=False, notdef_outline=True)
        cut = subset.Subsetter(options)
        cut.populate(unicodes=[*range(0x0E01, 0x0E3B), *range(0x0E3F, 0x0E5C), *added])
        cut.subset(font)
        path = FONTS / f"NotoSansThai-{style}.ttf"
        font.save(path)
        print(path.name, path.stat().st_size, "bytes,", len(font.getBestCmap()), "letters")


if __name__ == "__main__":
    main()
