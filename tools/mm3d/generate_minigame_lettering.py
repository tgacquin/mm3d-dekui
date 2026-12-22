# SPDX-License-Identifier: GPL-2.0-or-later
"""Render the minigame font pages from Archivo Black. Requires Pillow, NumPy and SciPy."""
import struct
import zlib
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw, ImageFont
from scipy.ndimage import distance_transform_edt

ROOT = Path(__file__).resolve().parents[2]
FONT = ROOT / "externals/dawn-card-fonts/ArchivoBlack-Regular.ttf"
SS = 8
PERFECT_BORDER = 3.0  # Native pixels, shared by the normal and flash frames.
# Face bounds and final punctuation gap, measured in each localized native pane.
GO = [
    ("Go!", (28, 10, 102, 40), 16), ("Partez!", (6, 11, 121, 40), 5),
    ("¡Ya!", (31, 11, 98, 43), 3), ("Partez!", (4, 11, 123, 40), 15),
    ("Los!", (25, 11, 102, 40), 4), ("Via!", (28, 11, 99, 40), 4),
]
PERFECT = [
    ("Perfect!", (57, 2, 199, 29), 4), ("PARFAIT!", (43, 2, 212, 29), 5),
    ("¡Perfecto!", (59, 3, 195, 29), 4), ("PARFAIT!", (38, 2, 218, 29), 17),
    ("Perfekt!", (56, 2, 199, 29), 4), ("PERFETTO!", (34, 3, 221, 30), 4),
    ("¡PERFECTO!", (45, 3, 210, 29), 3),
]
DIGITS = [("3", (5, 10, 27, 40), "#64fa16"), ("2", (6, 10, 27, 39), "#fdc94c"),
          ("1", (6, 11, 21, 39), "#fa6a43")]


BASE_FACE = [(0.0, '#debc78'), (0.077, '#ffab4c'), (0.154, '#ffb25b'), (0.231, '#f6d197'), (0.308, '#faeac0'), (0.385, '#ffffff'), (0.462, '#f5b76d'), (0.538, '#b35e00'), (0.615, '#ef8c15'), (0.692, '#eebb77'), (0.769, '#fddba5'), (0.846, '#ffd884'), (0.923, '#ed9521'), (1.0, '#b4a86a')]
FLASH_FACE = [(0.0, '#fff6b2'), (0.065, '#fefab1'), (0.129, '#f8ffff'), (0.194, '#fdffff'), (0.258, '#fff7b3'), (0.323, '#dbfff5'), (0.387, '#ffffff'), (0.452, '#f5fbfb'), (0.516, '#f6ffff'), (0.581, '#fdffff'), (0.645, '#eef5b5'), (0.71, '#f4f9c4'), (0.774, '#f7ffff'), (0.839, '#fffdfb'), (0.903, '#c6e69b'), (0.968, '#eedd7f'), (1.0, '#ede287')]


def rgb(code):
    return np.array(tuple(bytes.fromhex(code.lstrip("#"))))


def lettering(font, text, box, gap, size, color=None, flash=False):
    left, top, right, bottom = box
    # Keep face placement fixed when tuning the outer outline.
    margin = 4.5 if color is None else 4.3
    left, top = max(left, margin), max(top, margin)
    right, bottom = min(right, size[0]-margin), min(bottom, size[1]-margin)
    # Render with a common baseline, then fit the face and terminal mark separately.
    ink = Image.new("L", (int(font.getlength(text)) + 128, 512))
    ImageDraw.Draw(ink).text((48, 32), text, font=font, fill=255, anchor="lt")
    ink = ink.crop(ink.getbbox())
    face = Image.new("L", (size[0] * SS, size[1] * SS))
    parts = [(ink, left, right)]
    if text.endswith("!"):
        cols = np.flatnonzero(np.asarray(ink).any(axis=0))
        split = np.flatnonzero(np.diff(cols) > 1)[-1]
        split_left, split_right = cols[split]+1, cols[split+1]
        mark_width = round((right-left-gap)*(ink.width-split_right) /
                           (split_left+ink.width-split_right)*SS)/SS
        parts = [(ink.crop((0, 0, split_left, ink.height)), left, right-mark_width-gap),
                 (ink.crop((split_right, 0, ink.width, ink.height)), right-mark_width, right)]
    for part, x0, x1 in parts:
        face.paste(part.resize((round(x1*SS)-round(x0*SS), round((bottom-top)*SS)),
                               Image.Resampling.LANCZOS), (round(x0*SS), round(top*SS)))
    mask = np.asarray(face) >= 128
    d = (distance_transform_edt(mask)-distance_transform_edt(~mask))/SS
    border = 3.8 if color else PERFECT_BORDER
    y = ((np.arange(d.shape[0])+.5)/SS-top)/(bottom-top)
    def gradient(stops):
        return np.stack([np.interp(y, [t for t,_ in stops], [rgb(c)[i] for _,c in stops])
                         for i in range(3)], axis=-1)[:, None, :]
    if color:
        edge = np.clip(1-np.maximum(0,d)/2, 0, 1)
        brightness = (.12*edge**2*(3-2*edge))[:,:,None]
        fill = rgb(color)*(1-brightness) + 255*brightness
        paint = np.where(mask[:,:,None], fill, rgb("0b0906"))
    else:
        outline = gradient([(0,"ffdf82" if flash else "1c160b"), (.46,"ffffdf" if flash else "8a6a3d"),
                            (.56,"ffd675" if flash else "30251b"), (1,"dfae53" if flash else "0b0906")])
        fill = gradient(FLASH_FACE if flash else BASE_FACE)
        rim = rgb("80ffff" if flash else "ffe291")
        paint = np.where(mask[:,:,None], fill, np.where((d >= (-1.25 if flash else -.55))[:,:,None], rim, outline))
    alpha = np.clip((d+border)*SS+.5, 0, 1)*255
    return Image.fromarray(np.dstack((paint, alpha)).round().astype("uint8"))


def main():
    font = ImageFont.truetype(str(FONT), 320, layout_engine=ImageFont.Layout.BASIC)
    levels = (1, 1.5, 2, 3, 4)
    blocks = []
    for perfect, styles in ((False, GO), (True, PERFECT)):
        for word, box, gap in styles:
            w,h = (256,64) if perfect else (128,128)
            panes = []
            if perfect:
                for frame in (0,1):
                    panes.append((0,frame*32,lettering(font,word,box,gap,(256,32),flash=bool(frame))))
            else:
                panes.append((0,48,lettering(font,word,box,gap,(128,48),"49b5fa")))
                for i,(digit,bounds,color) in enumerate(DIGITS):
                    panes.append((i*32,0,lettering(font,digit,bounds,0,(32,48),color)))
            for level in levels:
                page = Image.new("RGBA", (int(w*level),int(h*level)))
                for x,y,pane in panes:
                    page.paste(pane.resize((int(pane.width*level/SS),int(pane.height*level/SS)),
                                           Image.Resampling.BOX), (int(x*level),int(y*level)))
                raw = page.transpose(Image.Transpose.FLIP_TOP_BOTTOM).tobytes()
                blocks.append(struct.pack(">I", len(raw)) + zlib.compress(raw,9))
    offsets = [4*(len(blocks)+1)]
    for block in blocks:
        offsets.append(offsets[-1]+len(block))
    (ROOT/"src/mm3d/minigame_lettering.bin").write_bytes(
        b"".join(struct.pack(">I",i) for i in offsets) + b"".join(blocks))


if __name__ == "__main__":
    main()
