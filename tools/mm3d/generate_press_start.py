# SPDX-License-Identifier: GPL-2.0-or-later
"""Render MenuStartup with SariaUI's authored HD Thin glyphs. Pass its hd_font_thin_data.h."""
from pathlib import Path
import argparse
import re
import struct
import zlib

from PIL import Image, ImageChops, ImageFilter

ROOT = Path(__file__).resolve().parents[2]
# Face bounds in the native 208 x 32 cell, including the German umlaut.
LABELS = (
    ("PRESS START", (27, 9, 180, 24)),
    ("APPUYEZ SUR START", (9, 10, 196, 24)),
    ("OPRIME START", (26, 9, 181, 24)),
    ("DRÜCKE START", (24, 5, 183, 24)),
    ("PREMI START", (35, 9, 173, 24)),
    ("PULSA START", (32, 9, 175, 24)),
)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("artwork", type=Path)
    args = parser.parse_args()
    header = args.artwork.read_text()
    records, encoded = header.split("Runs[] = {")
    runs = bytes(map(int, re.findall(r"\d+", encoded.split("};")[0])))
    glyphs = {" ": Image.new("L", (16, 64))}
    for code, left, width, offset, size in re.findall(
            r"\{(\d+),(\d+),(\d+),(\d+),(\d+),\d+ULL\}", records):
        code, left, width, offset, size = map(int, (code, left, width, offset, size))
        if not any(chr(code) in label for label, _ in LABELS):
            continue
        rle = runs[offset:offset + size]
        pixels = b"".join(bytes([value]) * count for count, value in zip(rle[::2], rle[1::2]))
        assert len(pixels) == 64 * 64
        glyphs[chr(code)] = Image.frombytes("L", (64, 64), pixels).crop((4*left, 0, 4*(left+width), 64))

    output = bytearray()
    for label, (left, top, right, bottom) in LABELS:
        # SariaUI's title preset uses 0.6 native pixels of tracking.
        width = sum(glyphs[c].width for c in label) + round(2.4 * (len(label)-1))
        line = Image.new("L", (width, 64))
        pen = 0
        for i, c in enumerate(label):
            glyph = glyphs[c]
            line.paste(glyph, (pen + round(2.4*i), 0))
            pen += glyph.width
        ink = line.crop(line.getbbox())
        scale = min(4*(right-left)/ink.width, 4*(bottom-top)/ink.height)
        ink = ink.resize((round(ink.width*scale), round(ink.height*scale)), Image.Resampling.LANCZOS)
        face = Image.new("L", (208*4, 32*4))
        face.paste(ink, (2*(left+right)-ink.width//2, 2*(top+bottom)-ink.height//2))
        shadow = Image.new("L", face.size)
        offset = round(4*scale)
        shadow.paste(face.point(lambda coverage: round(.8*coverage)), (offset, offset))
        glow = face.filter(ImageFilter.GaussianBlur(6))
        for effect in (False, True):
            layer = Image.new("RGBA", face.size, "white" if effect else "black")
            layer.putalpha(glow if effect else shadow)
            white = Image.new("RGBA", face.size, "white")
            white.putalpha(face)
            layer = Image.alpha_composite(layer, white)
            output.extend(Image.merge("LA", (layer.getchannel("R"), layer.getchannel("A"))).tobytes())
        # Alpha endpoints for the pressed flash. The white face stays fixed at every scale.
        wide = face.filter(ImageFilter.MaxFilter(7)).filter(ImageFilter.GaussianBlur(12))
        wide = ImageChops.lighter(glow, wide.point(lambda a: min(255, 2*a)))
        # Feather the outer edge so the strongest halo fits the native flash pane.
        edge = Image.new("L", face.size)
        edge.putdata([min(255, 32 * min(x, y, face.width-1-x, face.height-1-y))
                      for y in range(face.height) for x in range(face.width)])
        wide = ImageChops.lighter(glow, ImageChops.multiply(wide, edge))
        output.extend(face.tobytes())
        output.extend(Image.composite(Image.new("L", face.size, 255), wide, face).tobytes())
    (ROOT / "src/mm3d/press_start.bin").write_bytes(struct.pack(">I", len(output)) + zlib.compress(output, 9))


if __name__ == "__main__":
    main()
