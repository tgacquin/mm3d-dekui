# SPDX-License-Identifier: GPL-2.0-or-later
"""Build the final-hours HUD digit strip from the bundled Archivo Black (Pillow)."""
from pathlib import Path
from math import isqrt
import struct
import zlib

from PIL import Image, ImageChops, ImageDraw, ImageFont

ROOT = Path(__file__).resolve().parents[2]
FONT = ROOT / "externals/dawn-card-fonts/ArchivoBlack-Regular.ttf"
GLYPHS = "0123456789:"
SCALES = (1, 1.5, 2, 3, 4)
SS = 24
# The HUD material supplies the yellow tint (roughly one third blue).
# These are the preview's gold / highlight / gold stops before that tint.
STOPS = ((.0, (234, 200, 165)), (.10, (234, 200, 165)), (.32, (255, 255, 255)),
         (.48, (255, 255, 255)), (1., (234, 183, 133)))


def gradient(y):
    t = max(0., min(1., (y - 2.5) / 10))
    for (a, left), (b, right) in zip(STOPS, STOPS[1:]):
        if t <= b:
            return tuple(round(l + (r - l) * (t - a) / (b - a)) for l, r in zip(left, right))


def make_cell(font, ch, sx, sy, baseline):
    colon = ch == ":"
    width = 4 if colon else 8
    left, top, right, bottom = font.getbbox(ch, anchor="ls")
    glyph = Image.new("L", (right-left, bottom-top))
    ImageDraw.Draw(glyph).text((-left, -top), ch, font=font, fill=255, anchor="ls")
    glyph = glyph.crop(glyph.getbbox())
    if colon:
        # The original colon pane sits one pixel above the digit panes.
        baseline = 8 - (top+bottom)*sy/2
    # Draw in display coordinates, including the margins for the outline.
    layer = Image.new("L", ((width+4)*SS, 16*SS))
    glyph = glyph.resize((round(glyph.width*sx*SS), round(glyph.height*sy*SS)), Image.Resampling.LANCZOS)
    x = (layer.width-glyph.width)//2
    y = round((baseline+top*sy)*SS)
    layer.paste(glyph, (x, y))
    # A round outline one display pixel wide, followed by a 1.2px downward shadow.
    small = layer.resize((layer.width//3, layer.height//3), Image.Resampling.LANCZOS)
    radius = SS//3
    outline = small.copy()
    for dy in range(-radius, radius+1):
        extent = isqrt(radius**2-dy**2)
        for dx in range(-extent, extent+1):
            outline = ImageChops.lighter(outline, ImageChops.offset(small, dx, dy))
    outline = outline.resize(layer.size, Image.Resampling.BICUBIC)
    shadow = Image.new("RGBA", layer.size)
    shadow.paste((0, 0, 0, 255), (0, round(1.2*SS), layer.width, layer.height+round(1.2*SS)), outline)
    border = Image.new("RGBA", layer.size, (8, 6, 0))
    border.putalpha(outline)
    shadow.alpha_composite(border)
    face = Image.new("RGBA", layer.size)
    draw = ImageDraw.Draw(face)
    for row in range(layer.height):
        draw.line((0, row, layer.width, row), fill=gradient((row+.5)/SS-int(colon)))
    face.putalpha(layer)
    shadow.alpha_composite(face)
    # Keep the complete outline in its pane, accounting for the half-texel UV
    # inset on either side. Every digit retains the game's original advance.
    ink = glyph.width + 2*SS
    span = min(width*SS, ink)
    band = shadow.crop(((layer.width-ink)//2, 0, (layer.width-ink)//2+ink, layer.height))
    band = band.resize((round(span*(width-1)/width), layer.height), Image.Resampling.LANCZOS)
    cell = Image.new("RGBA", (width*SS, layer.height))
    cell.paste(band, ((cell.width-band.width)//2, 0))
    return cell


def main():
    font = ImageFont.truetype(str(FONT), 1000)
    bounds = [font.getmask(d).getbbox() for d in GLYPHS[:10]]
    sx = 5.9*1.13/max(r-l for l, _, r, _ in bounds)
    _, top, _, bottom = font.getbbox("0", anchor="ls")
    sy = 11.7/(bottom-top)
    baseline = 8-(top+bottom)*sy/2
    cells = [make_cell(font, c, sx, sy, baseline) for c in GLYPHS]
    data = bytearray()
    for scale in SCALES:
        strip = Image.new("RGBA", (int(84*scale), int(16*scale)))
        for i, cell in enumerate(cells):
            size = (int(cell.width/SS*scale), strip.height)
            strip.paste(cell.resize(size, Image.Resampling.BOX), (int(8*i*scale), 0))
        data.extend(strip.tobytes())
    output = ROOT / "src/mm3d/final_hours.bin"
    output.write_bytes(struct.pack(">I", len(data)) + zlib.compress(data, 9))


if __name__ == "__main__":
    main()
