#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Generate the pictograph and map labels with their shared silver outline."""
from pathlib import Path
import struct
import zlib

from PIL import ImageFont

from generate_menu_lettering import patch


# Native face bounds within gra_text_no_picture, in sheet variant order.
LABELS = (
    ("No Picture", (26, 4, 119, 18)),
    ("Aucune photo", (10, 4, 133, 22)),
    ("Sin luminografías", (4, 4, 140, 22)),
    ("Aucun cliché", (15, 4, 128, 18)),
    ("Kein Bild", (33, 4, 110, 18)),
    ("Nessuna immagine", (3, 6, 140, 21)),
)


if __name__ == "__main__":
    root = Path(__file__).resolve().parents[2]
    font = ImageFont.truetype(str(root / "externals/rocknroll-one/latin.ttf"), 512)
    # The map renderer supplies the face and outline masks. The pictograph
    # uses black ink inside a silver (#ccc) border.
    silver_to_black = bytes(round(204 * (1 - ink / 255)) for ink in range(256))
    def write_labels(name, size, labels):
        data = bytearray()
        for label in labels:
            tile = bytearray(patch(font, size, [label], 1.7))
            tile[::2] = tile[::2].translate(silver_to_black)
            data.extend(tile)
        (root / "src/mm3d" / name).write_bytes(struct.pack(">I", len(data)) + zlib.compress(data, 9))

    write_labels("no_picture.bin", (144, 24), LABELS)
    # Original 96x24 action-sheet cell. Both French editions use a question mark.
    write_labels("no_map.bin", (96, 24), (
        ("No Map", (15, 3, 83, 21)), ("?", (42, 3, 51, 18)),
        ("Sin mapa", (7, 3, 89, 21)), ("Keine Karte", (2, 3, 94, 18)),
        ("Nessuna mappa", (2, 4, 94, 21)),
    ))
