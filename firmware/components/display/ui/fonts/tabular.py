#!/usr/bin/env python3
"""Make the font package of each display from the variable Inter.

globals.xml names the fonts: each <bin> of a display has a font file called after the point size and the weight it
draws, and the pixel size the display draws it at. A display draws a font at one pixel size, so each font is
made for that size: the optical size is the point size, and one pixel is PIXEL font units. Every advance and every kerning value is a whole number of pixels,
because LVGL places a glyph on whole pixels only. The design sketch loads the same files, so both lay a line
out alike. A glyph is moved by a part of a pixel inside its advance until its vertical stems lie on pixel
columns.

The font converter ignores OpenType features, so the "tnum" substitution is applied to the character map
here and the substitutions are removed. Digits then share one width and a changing number does not move.

Needs fontTools and the variable Inter of Google Fonts. With --data it also writes the LVGL data of every
<bin> font of globals.xml beside its font file, with lv_font_conv 1.5.3, as the Editor does on export:

    lv_font_conv --font fonts/InterTabular-20-550.ttf --range ... --autohint-off --size 20 --bpp 8
        --format lvgl --no-compress -o fonts/font_text_data.c

The bitmaps of that data are constant, so the font says they are static, as LVGL's own fonts do.

--only-data writes that data from the font files as they are, and needs neither.
"""

import argparse
import re
import subprocess
from pathlib import Path

try:
    from fontTools import subset
    from fontTools.pens.recordingPen import DecomposingRecordingPen
    from fontTools.pens.ttGlyphPen import TTGlyphPen
    from fontTools.ttLib import TTFont
    from fontTools.ttLib.scaleUpem import scale_upem
    from fontTools.varLib import instancer
except ModuleNotFoundError:
    subset = None

PROJECT = Path(__file__).parent.parent
# Font units of one pixel. FreeType rasterises in 64ths of a pixel.
PIXEL = 64
# Where the optical size axis of Inter ends. A larger font takes this one.
OPSZ_MAX = 32
# What a screen may show: Latin 1, punctuation, arrows and geometric shapes.
CHARACTERS = [*range(0x20, 0x7F), *range(0xA0, 0x100), *range(0x2010, 0x2040), 0x20AC, *range(0x2190, 0x2200),
              0x2212, *range(0x25A0, 0x2600)]
# For the weight a font draws, the weight of the design. The font keeps the advances of that one, so a line is as
# wide as the design lays it out.
DESIGN_WEIGHT = {550: 500, 650: 600}
# A straight vertical edge at least this many pixels long belongs to a stem.
STEM_PIXELS = 3


def tabular(font):
    gsub = font["GSUB"].table
    lookups = {index for feature in gsub.FeatureList.FeatureRecord if
               feature.FeatureTag == "tnum"
               for index in feature.Feature.LookupListIndex}
    mapping = {}
    for index in lookups:
        for subtable in gsub.LookupList.Lookup[index].SubTable:
            mapping.update(getattr(subtable, "mapping", {}))
    for table in font["cmap"].tables:
        for code, glyph in table.cmap.items():
            table.cmap[code] = mapping.get(glyph, glyph)
    del font["GSUB"]


def reduce(font):
    options = subset.Options(layout_features=["kern"], notdef_outline=True, glyph_names=True, hinting=False)
    subsetter = subset.Subsetter(options)
    subsetter.populate(unicodes=CHARACTERS)
    subsetter.subset(font)


def decompose(font):
    glyphs, table = font.getGlyphSet(), font["glyf"]
    for name in font.getGlyphOrder():
        if table[name].isComposite():
            recording = DecomposingRecordingPen(glyphs)
            glyphs[name].draw(recording)
            pen = TTGlyphPen(None)
            recording.replay(pen)
            table[name] = pen.glyph()


def whole(value):
    return PIXEL * round(value / PIXEL)


def pair_values(font):
    """Every value record of the kerning."""
    if "GPOS" not in font:
        return
    for lookup in font["GPOS"].table.LookupList.Lookup:
        for subtable in lookup.SubTable:
            subtable = getattr(subtable, "ExtSubTable", subtable)
            if subtable.LookupType != 2:
                continue
            if subtable.Format == 1:
                records = [record for pairs in subtable.PairSet for record in pairs.PairValueRecord]
            else:
                records = [record for first in subtable.Class1Record for record in first.Class2Record]
            for record in records:
                yield from (value for value in (record.Value1, record.Value2) if value is not None)


def whole_advances(font, spacing):
    """Each glyph in the middle of the advance it has in spacing, rounded to pixels."""
    table, metrics, wanted = font["glyf"], font["hmtx"].metrics, spacing["hmtx"].metrics
    for name, (advance, bearing) in metrics.items():
        shift = round((wanted[name][0] - advance) / 2)
        if shift and table[name].numberOfContours > 0:
            table[name].coordinates.translate((shift, 0))
            table[name].recalcBounds(table)
        metrics[name] = (whole(wanted[name][0]), bearing + shift)
    for value in pair_values(font):
        for field in ("XAdvance", "XPlacement"):
            if getattr(value, field, None):
                setattr(value, field, whole(getattr(value, field)))


def whole_lines(font, pixels):
    """Ascent and descent in whole pixels, so that the baseline of a line as tall as the font is on a pixel."""
    em = pixels * PIXEL
    ascent, descent = font["hhea"].ascent, -font["hhea"].descent
    baseline = round(((em - ascent - descent) / 2 + ascent) / PIXEL)
    ascent = whole(ascent)
    descent = em + ascent - 2 * baseline * PIXEL
    font["hhea"].ascent, font["hhea"].descent, font["hhea"].lineGap = ascent, -descent, 0
    os2 = font["OS/2"]
    os2.sTypoAscender, os2.sTypoDescender, os2.sTypoLineGap = ascent, -descent, 0
    os2.usWinAscent, os2.usWinDescent = max(os2.usWinAscent, ascent), max(os2.usWinDescent, descent)


def stems(glyph, table):
    """The vertical edges of a glyph as (x, length)."""
    coordinates, ends, flags = glyph.getCoordinates(table)
    edges, start = [], 0
    for end in ends:
        points = range(start, end + 1)
        for index in points:
            following = start if index == end else index + 1
            if flags[index] & 1 and flags[following] & 1:
                (x0, y0), (x1, y1) = coordinates[index], coordinates[following]
                if abs(x0 - x1) <= 1 and abs(y0 - y1) >= STEM_PIXELS * PIXEL:
                    edges.append(((x0 + x1) / 2, abs(y0 - y1)))
        start = end + 1
    return edges


def off_pixel(x):
    return abs((x + PIXEL / 2) % PIXEL - PIXEL / 2)


def fit_stems(font):
    """Move each glyph by less than half a pixel so that its vertical edges lie on pixel columns.

    A stem is seldom a whole number of pixels wide. The root prefers one sharp edge to two soft ones.
    """
    table, metrics = font["glyf"], font["hmtx"].metrics
    for name in font.getGlyphOrder():
        glyph = table[name]
        if glyph.numberOfContours <= 0:
            continue
        edges = stems(glyph, table)
        if not edges:
            continue
        shift = min(range(-PIXEL // 2, PIXEL // 2),
                    key=lambda move: (sum(length * off_pixel(x + move) ** 0.5 for x, length in edges), abs(move)))
        if shift:
            glyph.coordinates.translate((shift, 0))
            glyph.recalcBounds(table)
            advance, bearing = metrics[name]
            metrics[name] = (advance, bearing + shift)


def instance(source, size, axis, pixels):
    # Without a time stamp of its own, the same source makes the same file.
    font = instancer.instantiateVariableFont(TTFont(source, recalcTimestamp=False),
                                             {"opsz": min(size, OPSZ_MAX), "wght": axis})
    tabular(font)
    reduce(font)
    decompose(font)
    scale_upem(font, pixels * PIXEL)
    return font


def make(source, size, weight, spacing, pixels):
    font = instance(source, size, weight, pixels)
    whole_advances(font, instance(source, size, spacing, pixels))
    whole_lines(font, pixels)
    fit_stems(font)
    return font


def fonts():
    """The attributes of every <bin> font of globals.xml."""
    for tag in re.findall(r"<bin [^>]*>", (PROJECT / "globals.xml").read_text()):
        yield dict(re.findall(r'(\w+)="([^"]*)"', tag))


def data():
    """The LVGL data of every font, beside the font file it is made from."""
    for field in fonts():
        symbols = ["--symbols", field["symbols"]] if "symbols" in field else []
        target = Path(field["src_path"]).with_name(f"{field['name']}_data.c")
        subprocess.run(["lv_font_conv", "--font", field["src_path"], "--range", field["range"], *symbols,
                        "--autohint-off", "--size", field["size"], "--bpp", field["bpp"], "--format", "lvgl",
                        "--no-compress", "-o", target], cwd=PROJECT, check=True)
        font = (PROJECT / target).read_text()
        assert font.count("    .dsc = &font_dsc,") == 1, f"{target}: lv_font_conv writes another font descriptor"
        (PROJECT / target).write_text(font.replace("    .dsc = &font_dsc,", "    .static_bitmap = 1,\n    .dsc = &font_dsc,"))
        print(target)


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--source", type=Path,
                        default=Path("/Library/Fonts/Inter-VariableFont_opsz,wght.ttf"))
    parser.add_argument("--data", action="store_true", help="also write the LVGL data files")
    parser.add_argument("--only-data", action="store_true", help="write the LVGL data files and no font file")
    args = parser.parse_args()
    if args.only_data:
        return data()
    if not subset:
        raise SystemExit("tabular.py needs fontTools: python3 -m venv venv && venv/bin/pip install fonttools, "
                         "then run it with venv/bin/python")
    for field in fonts():
        size, weight = map(int, re.fullmatch(r".*/InterTabular-(\d+)-(\d+)\.ttf", field["src_path"]).groups())
        (PROJECT / field["src_path"]).parent.mkdir(exist_ok=True)
        make(args.source, size, weight, DESIGN_WEIGHT[weight], int(field["size"])).save(PROJECT / field["src_path"])
        print(field["src_path"])
    if args.data:
        data()


if __name__ == "__main__":
    main()
