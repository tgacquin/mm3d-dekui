"""Render the two LapTimeSong day captions from the bundled RocknRoll One face."""
from pathlib import Path
import struct
import zlib
from PIL import Image, ImageDraw, ImageFont

ROOT = Path(__file__).resolve().parents[2]
# Original captions and ink bounds within each 192x16 pane, in atlas order.
CAPTIONS = (
    ("Dawn of the Second Day", (20, 2, 173, 15)), ("Dawn of the Final Day", (26, 2, 166, 15)),
    ("Aube du deuxième jour", (25, 2, 167, 16)), ("Aube du dernier jour", (30, 2, 162, 16)),
    ("Amanecer del segundo día", (14, 2, 178, 16)), ("Amanecer del día final", (25, 2, 167, 13)),
    ("Dämmerung des 2. Tages", (16, 2, 177, 16)), ("Dämmerung des 3. Tages", (16, 2, 177, 16)),
    ("Alba del secondo giorno", (20, 2, 171, 16)), ("Alba del terzo giorno", (29, 2, 162, 16)),
)


def generate():
    font = ImageFont.truetype(str(ROOT/'externals/rocknroll-one/latin.ttf'), 192)
    data = bytearray()
    for caption, (left, top, right, bottom) in CAPTIONS:
        x, y, r, b = font.getbbox(caption)
        mask = Image.new('L', (r-x, b-y))
        ImageDraw.Draw(mask).text((-x, -y), caption, font=font, fill=255)
        ink = mask.crop(mask.getbbox()).resize(((right-left)*4, (bottom-top)*4), Image.Resampling.LANCZOS)
        alpha = Image.new('L', (192*4, 16*4))
        alpha.paste(ink, (left*4, top*4))
        data.extend(Image.merge('LA', (Image.new('L', alpha.size, 255), alpha)).tobytes())
    return struct.pack('>I', len(data)) + zlib.compress(data, 9)


if __name__ == '__main__':
    (ROOT/'src/mm3d/double_time_labels.bin').write_bytes(generate())
