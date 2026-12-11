#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Build the counter atlas from RocknRoll One and SariaUI artwork and the vector HUD clock (requires Pillow and CairoSVG)."""
import argparse
from io import BytesIO
import math
from pathlib import Path
import re
import struct
import zlib

import cairosvg
from PIL import Image, ImageDraw, ImageFont


def glyphs(header, channels, chars):
    source = header.read_text()
    records, runs = source.split("Runs[] = {")
    runs = bytes(map(int, re.findall(r'\d+', runs.split("};")[0])))
    result = {}
    for code, _, _, start, size in re.findall(r'\{(\d+),(\d+),(\d+),(\d+),(\d+),\d+ULL\}', records):
        char = chr(int(code))
        if char not in chars:
            continue
        data = runs[int(start):int(start) + int(size)]
        result[char] = b''.join(data[p+1:p+1+channels] * data[p] for p in range(0, len(data), channels+1))
        assert len(result[char]) == (4096 if channels == 1 else 2048 * channels)
    assert result.keys() == set(chars)
    return result


def file_name_digits():
    # Use the same bundled face as HDFont::MakeAlpha. Keep a common baseline
    # on these intermediate masks so all ten digits line up in each counter.
    font_file = Path(__file__).resolve().parents[2] / 'externals/rocknroll-one/latin.ttf'
    oversample = 4
    font = ImageFont.truetype(str(font_file), 56 * oversample)
    result = {}
    for char in '0123456789:/.,':
        mask = Image.new('L', (64 * oversample, 64 * oversample))
        ImageDraw.Draw(mask).text((8 * oversample, 52 * oversample), char,
                                  font=font, fill=255, anchor='ls')
        result[char] = mask.resize((64, 64), Image.Resampling.LANCZOS).tobytes()
    return result


def bounds(mask):
    points = [(i % 64, i // 64) for i, a in enumerate(mask) if a >= 8]
    xs, ys = zip(*points)
    return min(xs), min(ys), max(xs)+1, max(ys)+1


def draw(mask, width, height, center, top, scale, source_top):
    """Center a glyph within its native atlas cell."""
    left, _, right, _ = bounds(mask)
    w, h = width*4, height*4
    alpha = bytearray(w*h)
    for y in range(h):
        for x in range(w):
            sx = (x+.5-center*4)/scale + (left+right)/2-.5
            sy = (y+.5-top*4)/scale + source_top-.5
            ix, iy = math.floor(sx), math.floor(sy)
            value = 0
            for j in (iy, iy+1):
                for i in (ix, ix+1):
                    if 0 <= i < 64 and 0 <= j < 64:
                        value += mask[j*64+i] * (1-abs(sx-i)) * (1-abs(sy-j))
            alpha[y*w+x] = round(value)
    return alpha


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('sariaui', type=Path)
    parser.add_argument('output', type=Path)
    args = parser.parse_args()
    fonts = args.sariaui / 'src/oot3d'
    face = file_name_digits()
    stamp = glyphs(fonts/'hd_system_font_data.h', 4, '0123456789/:APM.-')
    boxes = [bounds(face[c]) for c in '0123456789']
    ymin, ymax = min(b[1] for b in boxes), max(b[3] for b in boxes)
    widest = max(b[2]-b[0] for b in boxes)
    patches = bytearray()

    def put_face(sheet, x, y, w, h, face):
        pixels = bytearray([255, 0]) * len(face)
        pixels[1::2] = face
        put(sheet, x, y, w, h, pixels)

    def put(sheet, x, y, w, h, pixels):
        assert len(pixels) == w*h*16*2
        patches.extend(struct.pack('<B4H', sheet, x, y, w, h))
        patches.extend(pixels)

    # ItemIcon and MenuCollect share the ten 11x12 ammo cells.
    size = min(7*4/widest, 8*4/(ymax-ymin))
    for digit in range(10):
        put_face(3, digit*11, 0, 11, 12, draw(face[str(digit)], 11, 12, 5.5, 2, size, ymin))

    # NumAll's two counter banks. The colon is a standalone 8-pixel pane.
    for row, height, top, cap in [(30, 20, 5, 11), (50, 22, 5, 14)]:
        scale = min(9*4/widest, cap*4/(ymax-ymin))
        baseline_top = top + (cap-(ymax-ymin)*scale/4)/2
        for d in range(10):
            put_face(0, d*12, row, 12, height, draw(face[str(d)], 12, height, 6, baseline_top, scale, ymin))
        _, colon_y0, _, colon_y1 = bounds(face[':'])
        colon_top = top + (cap-(colon_y1-colon_y0)*scale/4)/2
        put_face(0, 120, row, 8, height, draw(face[':'], 8, height, 4, colon_top, scale, colon_y0))

    # EventTimer chooses these NumAll cells by locale. The comma pane sits
    # eight native pixels lower than the period pane, with its tail below the dot.
    scale = min(9*4/widest, 11*4/(ymax-ymin))
    dot_top = 12 - (bounds(face['.'])[3] - bounds(face['.'])[1])*scale/8
    for ch, x, y, pane_offset in [('.', 120, 0, 0), (',', 112, 8, 8)]:
        put_face(0, x, y, 8, 16, draw(face[ch], 8, 16, 4, dot_top-pane_offset,
                                      scale, bounds(face['.'])[1]))

    # Pictogram's number track, shared by numeric dialogue and menu clocks.
    # Center each face in the original 16x16 tile, including the selected digit.
    size = min(11*4/widest, 13*4/(ymax-ymin))
    top = (16-(ymax-ymin)*size/4)/2
    for digit in range(10):
        put_face(4, 96+16*digit, 64, 16, 16, draw(face[str(digit)], 16, 16, 8, top, size, ymin))

    # UpPlateDetail's localized mask_slash_pane00 contains the entire "/24".
    suffix = bytearray(32*16*16)
    # Match the spacing within the native label and leave room for the stroke
    # at the right edge of the stone's gray panel.
    for c, center, top, cap in [('/', 6.5, 2.5, 10), ('2', 15.5, 4, 8), ('4', 24, 4, 8)]:
        _, y0, _, y1 = bounds(face[c])
        scale = cap*4/(y1-y0)
        piece = draw(face[c], 32, 16, center, top, scale, y0)
        suffix = bytearray(map(max, suffix, piece))
    put_face(2, 264, 48, 32, 16, suffix)

    # FilePlate and UpPlateDetail select one of three 20x20 circled numbers.
    # Keep their white ring and combine it with the digit before outlining.
    for slot in range(3):
        scale = 9.5*4/(ymax-ymin)
        badge = draw(face[str(slot+1)], 20, 20, 10, 5.25, scale, ymin)
        for y in range(80):
            for x in range(80):
                distance = math.hypot(x+.5-40, y+.5-40)
                ring = round(255*max(0, min(1, 2.6-abs(distance-29.5))))
                badge[y*80+x] = max(badge[y*80+x], ring)
        put_face(2, 448+slot*20, 176, 20, 20, badge)

    for c, rgba in stamp.items():
        cell = ord(c)-32
        ia = bytearray()
        for i in range(0, len(rgba), 4):
            # The imported timestamp interpolates from a #333333 rim to a white face.
            # Remap those endpoints while keeping its original edge coverage.
            ink = round(max(0, rgba[i] - 51) * 255 / (255 - 51))
            ia.extend((ink, rgba[i+3]))
        put(1, cell%16*8, cell//16*16, 8, 16, ia)
    # Rasterize the vector proof once for the existing 4x host atlas.
    clock = Image.open(BytesIO(cairosvg.svg2png(
        url=str(Path(__file__).with_name('gameplay_clock.svg'))))).convert('LA')
    assert clock.size == (604, 44)
    put(5, 88, 80, 143, 11, clock.crop((0, 0, 572, 44)).tobytes())
    put(5, 226, 60, 8, 10, clock.crop((572, 0, 604, 40)).tobytes())

    args.output.write_bytes(struct.pack('>I', len(patches)) + zlib.compress(patches, 9))


if __name__ == '__main__':
    main()
