#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Render the localized world map label patches with RocknRoll One."""
import argparse
from pathlib import Path
import struct
import zlib

from PIL import ImageFont

from generate_menu_lettering import patch

# Column-major atlas order. Each entry gives the visible face bounds within
# the native cell. The three bottom prompts start after the controller glyph.
ENGLISH = (
    ((144, 19), (
        ("Map of Termina", (20, 2, 124, 15)),
        ("Great Bay Coast", (18, 2, 126, 16)),
        ("Ranch", (52, 2, 92, 13)),
        ("Gorman Track", (3, 2, 98, 13)),
        ("Milk Road", (40, 3, 105, 14)),
        ("Pirates' Fortress", (14, 2, 129, 13)),
        ("Ikana Canyon", (27, 2, 115, 16)),
        ("Town and Field", (20, 2, 122, 13)),
        ("Ancient Castle of Ikana", (2, 3, 141, 13)),
    )),
    ((130, 19), (
        ("Clock Town", (28, 2, 106, 13)),
        ("Southern Swamp", (5, 2, 125, 16)),
        ("Woodfall", (35, 2, 93, 13)),
        ("Mountain Village", (6, 2, 125, 16)),
        ("Romani Ranch", (17, 2, 112, 13)),
        ("Ikana Graveyard", (11, 2, 118, 16)),
        ("Deku Palace", (24, 2, 106, 13)),
        ("Milk Road", (4, 3, 69, 14)),
        ("Southern Swamp", (6, 2, 126, 16)),
    )),
    ((130, 19), (
        ("Termina Field", (18, 2, 109, 13)),
        ("Woods of Mystery", (4, 2, 124, 16)),
        ("Snowhead", (28, 2, 96, 13)),
        ("Goron Village", (19, 2, 108, 16)),
        ("Zora Cape", (30, 2, 98, 16)),
        ("Stone Tower", (21, 2, 106, 13)),
    )),
    ((108, 21), (
        ("Sea", (34, 3, 61, 15)),
        ("Canyon", (18, 3, 78, 18)),
        ("Mountain", (13, 3, 83, 15)),
        ("Swamp", (21, 3, 76, 18)),
    )),
    ((192, 19), (
        ("Woodfall Temple", (39, 3, 151, 17)),
        ("Snowhead Temple", (35, 3, 157, 17)),
        ("Great Bay Temple", (36, 3, 156, 17)),
        ("Stone Tower Temple", (26, 3, 165, 17)),
    )),
    ((111, 16), (
        ("Zoom Out", (4, 3, 65, 12)),
        ("Zoom In", (4, 3, 55, 12)),
        ("Select", (3, 3, 41, 13)),
    )),
)

FRENCH = (
    ((144, 19), (
        ("Termina", (45, 3, 99, 13)),
        ("Grande Baie (côte)", (10, 2, 134, 15)),
        ("Ranch", (52, 2, 92, 13)),
        ("Piste des Gorman", (3, 2, 120, 13)),
        ("Route du lait", (29, 2, 114, 13)),
        ("Forteresse des pirates", (2, 2, 142, 16)),
        ("Canyon d'Ikana", (21, 2, 123, 16)),
        ("Ville et plaine", (28, 2, 115, 16)),
        ("Château d'Ikana (vestiges)", (2, 3, 142, 15)),
    )),
    ((130, 19), (
        ("Cadranbourg", (22, 2, 107, 16)),
        ("Marais du Sud", (14, 2, 115, 13)),
        ("Boisé-les-Cascades", (3, 2, 126, 13)),
        ("Montagne (village)", (3, 2, 126, 16)),
        ("Ranch Romani", (17, 2, 112, 13)),
        ("Cimetière d'Ikana", (7, 2, 123, 13)),
        ("Palais mojo", (50, 2, 126, 16)),
        ("Route du lait", (4, 2, 89, 13)),
        ("Marais du Sud", (25, 2, 126, 13)),
    )),
    ((130, 19), (
        ("Plaine Termina", (14, 2, 114, 13)),
        ("Boisé mystérieux", (8, 2, 120, 16)),
        ("Pic des neiges", (28, 2, 122, 16)),
        ("Village goron", (18, 2, 105, 16)),
        ("Cap des Zoras", (17, 2, 111, 16)),
        ("Forteresse de pierre", (2, 2, 126, 16)),
    )),
    ((108, 21), (
        ("Océan", (24, 3, 72, 15)),
        ("Canyon", (18, 3, 78, 18)),
        ("Montagne", (11, 3, 85, 18)),
        ("Marais", (25, 3, 73, 15)),
    )),
    ((192, 19), (
        ("Temple de Boisé-les-Cascades", (1, 3, 189, 17)),
        ("Temple du Pic des neiges", (11, 3, 180, 17)),
        ("Temple de la Grande Baie", (10, 3, 181, 17)),
        ("Forteresse de pierre (temple)", (4, 3, 188, 17)),
    )),
    ((111, 16), (
        ("Dézoomer", (5, 2, 71, 12)),
        ("Zoomer", (4, 3, 51, 12)),
        ("Choisir", (3, 3, 45, 13)),
    )),
)

SPANISH = (
    ((144, 19), (
        ("Mapa de Términa", (14, 3, 129, 15)),
        ("Costa de la Gran Bahía", (2, 3, 141, 13)),
        ("Rancho", (47, 3, 96, 14)),
        ("Circuito de Gorman", (3, 2, 132, 13)),
        ("Camino Lácteo", (22, 2, 122, 13)),
        ("Fortaleza pirata", (24, 3, 120, 15)),
        ("Cañón de Ikana", (19, 2, 125, 13)),
        ("Ciudad", (49, 2, 95, 13)),
        ("Antiguo castillo de Ikana", (2, 2, 142, 16)),
    )),
    ((130, 19), (
        ("Ciudad Reloj", (22, 2, 105, 16)),
        ("Pantano del sur", (9, 2, 122, 13)),
        ("Bosque Catarata", (10, 3, 120, 15)),
        ("Pueblo de la montaña", (3, 3, 127, 13)),
        ("Rancho Romani", (13, 2, 116, 13)),
        ("Cementerio de Ikana", (3, 2, 127, 13)),
        ("Palacio deku", (23, 3, 107, 13)),
        ("Camino Lácteo", (4, 2, 104, 13)),
        ("Pantano del sur", (13, 2, 126, 13)),
    )),
    ((130, 19), (
        ("Campo de Términa", (2, 2, 126, 16)),
        ("Bosque Misterioso", (3, 2, 125, 16)),
        ("Pico Nevado", (28, 2, 111, 13)),
        ("Pueblo goron", (19, 2, 107, 16)),
        ("Cabo zora", (31, 2, 98, 13)),
        ("Torre de Piedra", (12, 2, 117, 13)),
    )),
    ((108, 21), (
        ("Océano", (19, 3, 77, 15)),
        ("Cañón", (23, 3, 73, 15)),
        ("Montaña", (15, 3, 81, 15)),
        ("Pantano", (18, 3, 80, 15)),
    )),
    ((192, 19), (
        ("Templo del Bosque Catarata", (2, 3, 189, 17)),
        ("Templo del Pico Nevado", (14, 3, 176, 17)),
        ("Templo de la Gran Bahía", (14, 3, 178, 17)),
        ("Templo de la Torre de Piedra", (2, 3, 189, 17)),
    )),
    ((111, 16), (
        ("Alejar", (3, 2, 40, 14)),
        ("Acercar", (3, 2, 52, 12)),
        ("Seleccionar", (3, 3, 75, 13)),
    )),
)


GERMAN = (
    ((144, 19), (
        ("Termina", (45, 3, 99, 13)),
        ("Schädelküste", (28, 2, 115, 13)),
        ("Ranch", (52, 2, 93, 13)),
        ("Rennbahn", (3, 2, 69, 13)),
        ("Milchstraße", (33, 2, 111, 13)),
        ("Piratenfestung", (20, 2, 121, 16)),
        ("Ikana-Canyon", (27, 2, 117, 16)),
        ("Stadt", (52, 2, 90, 13)),
        ("Ruinen von Ikana", (3, 2, 120, 13)),
    )),
    ((130, 19), (
        ("Unruh-Stadt", (23, 2, 106, 14)),
        ("Sümpfe des Vergessens", (4, 2, 126, 16)),
        ("Dämmerwald", (20, 2, 109, 13)),
        ("Bergsiedlung", (19, 2, 111, 16)),
        ("Romani-Ranch", (16, 2, 113, 13)),
        ("Friedhof von Ikana", (3, 2, 127, 13)),
        ("Deku-Palast", (24, 2, 104, 13)),
        ("Milchstraße", (4, 2, 82, 13)),
        ("Sümpfe des Vergessens", (4, 2, 126, 16)),
    )),
    ((130, 19), (
        ("Ebenen von Termina", (2, 2, 125, 13)),
        ("Wälder d. Mysterien", (2, 2, 126, 16)),
        ("Pic Hibernia", (28, 2, 110, 13)),
        ("Goronendorf", (21, 2, 106, 13)),
        ("Kap Zora", (33, 2, 97, 16)),
        ("Felsenturm", (27, 2, 101, 13)),
    )),
    ((108, 21), (
        ("Meer", (29, 3, 66, 15)),
        ("Canyon", (18, 3, 78, 18)),
        ("Berge", (27, 3, 70, 18)),
        ("Sümpfe", (19, 2, 77, 18)),
    )),
    ((192, 19), (
        ("Dämmerwald-Tempel", (25, 3, 166, 17)),
        ("Pic-Hibernia-Tempel", (27, 3, 166, 17)),
        ("Schädelbucht-Tempel", (23, 3, 168, 17)),
        ("Felsenturm-Tempel", (31, 3, 159, 17)),
    )),
    ((111, 16), (
        ("Wegzoomen", (1, 2, 75, 15)),
        ("Heranzoomen", (2, 3, 77, 13)),
        ("Wählen", (1, 3, 46, 13)),
    )),
)

ITALIAN = (
    ((144, 19), (
        ("Mappa di Termina", (13, 2, 132, 16)),
        ("Costa della Grande Baia", (2, 3, 142, 13)),
        ("Fattoria", (46, 2, 98, 13)),
        ("Pista degli Arro", (3, 2, 106, 16)),
        ("Via del Latte", (28, 2, 114, 13)),
        ("Fortezza delle piratesse", (2, 3, 142, 15)),
        ("Canyon di Ikana", (19, 2, 125, 16)),
        ("Città e dintorni", (22, 2, 122, 13)),
        ("Antico castello di Ikana", (2, 3, 142, 13)),
    )),
    ((130, 19), (
        ("Cronopoli", (33, 2, 97, 16)),
        ("Palude", (41, 3, 90, 14)),
        ("Cascabosco", (26, 2, 104, 13)),
        ("Villaggio di montagna", (3, 3, 127, 15)),
        ("Fattoria Romanì", (11, 2, 117, 13)),
        ("Cimitero di Ikana", (9, 2, 121, 13)),
        ("Palazzo Deku", (20, 2, 109, 13)),
        ("Via del Latte", (4, 2, 90, 13)),
        ("Palude", (78, 3, 127, 14)),
    )),
    ((130, 19), (
        ("Pianure di Termina", (2, 2, 125, 13)),
        ("Bosco Arcano", (18, 3, 110, 13)),
        ("Testanevosa", (28, 2, 110, 13)),
        ("Villaggio Goron", (12, 2, 114, 16)),
        ("Capo Zora", (30, 2, 98, 16)),
        ("Fortezza di pietra", (5, 2, 122, 16)),
    )),
    ((108, 21), (
        ("Mare", (29, 3, 66, 15)),
        ("Canyon", (18, 3, 78, 18)),
        ("Montagna", (13, 3, 88, 18)),
        ("Palude", (23, 2, 74, 15)),
    )),
    ((192, 19), (
        ("Tempio di Cascabosco", (24, 3, 173, 17)),
        ("Tempio di Testanevosa", (22, 3, 175, 17)),
        ("Tempio della Grande Baia", (10, 3, 181, 17)),
        ("Tempio della fortezza di pietra", (2, 3, 190, 17)),
    )),
    ((111, 16), (
        ("Zoom -", (3, 3, 51, 13)),
        ("Zoom +", (3, 3, 51, 13)),
        ("Seleziona", (3, 3, 63, 13)),
    )),
)


PAL_FRENCH = {
    (0, 6): ("Vallée d'Ikana", (25, 2, 119, 13)),
    (1, 0): ("Bourg-Clocher", (17, 2, 114, 16)),
    (1, 2): ("Bois-Cascade", (22, 2, 108, 13)),
    (2, 1): ("Bois-mystère", (20, 2, 107, 16)),
    (2, 2): ("Pic des Neiges", (28, 2, 125, 16)),
    (2, 4): ("Cap des Zoras", (14, 2, 115, 16)),
    (3, 1): ("Vallée", (22, 2, 73, 15)),
    (4, 0): ("Temple de Bois-Cascade", (19, 3, 171, 17)),
    (4, 1): ("Temple du pic des Neiges", (11, 3, 181, 17)),
}
PAL_SPANISH = {
    (0, 3): ("Circuito Gorman", (3, 2, 112, 13)),
    (0, 5): ("Fortaleza de las Piratas", (3, 3, 141, 13)),
    (2, 4): ("Cabo Zora", (31, 2, 99, 13)),
    (4, 0): ("Templo del bosque Catarata", (2, 3, 189, 17)),
    (4, 1): ("Templo de Pico Nevado", (17, 3, 175, 17)),
}


def generate(font, columns, overrides=None):
    pixels = bytearray()
    overrides = overrides or {}
    for col, (size, labels) in enumerate(columns):
        for row, base in enumerate(labels):
            label, bounds = overrides.get((col, row), base)
            pixels.extend(patch(font, size, [(label, bounds)], 1.7))
    return struct.pack(">I", len(pixels)) + zlib.compress(pixels, 9)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("font", type=Path, nargs="?",
                        default=Path(__file__).resolve().parents[2] / "externals/rocknroll-one/latin.ttf")
    parser.add_argument("output_dir", type=Path)
    args = parser.parse_args()
    font = ImageFont.truetype(str(args.font), 512)
    for suffix, columns in (("en", ENGLISH), ("fr", FRENCH), ("es", SPANISH), ("de", GERMAN), ("it", ITALIAN)):
        (args.output_dir / f"world_map_labels_{suffix}.bin").write_bytes(generate(font, columns))
    for suffix, columns, overrides in (("eu_fr", FRENCH, PAL_FRENCH), ("eu_es", SPANISH, PAL_SPANISH)):
        (args.output_dir / f"world_map_labels_{suffix}.bin").write_bytes(generate(font, columns, overrides))
