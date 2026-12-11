#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Generate 4x gameplay action labels from the Nunito Sans variable TTF."""
import argparse
from pathlib import Path
import struct
import zlib

from PIL import ImageFont

from generate_menu_lettering import patch

# Visible face bounds in each native 64x18 text pane, one box per word.
# Some localized slots contain no text. Other artwork starts below Dive/Stop.
ENGLISH = (
    (
        ("Attack", (8, 3, 55, 14)),
        ("Throw", (9, 3, 54, 14)),
        ("Cancel", (9, 3, 55, 14)),
        ("Curl", (17, 3, 46, 14)),
        ("Dive", (17, 4, 46, 14)),
    ),
    (
        ("Check", (10, 3, 53, 14)),
        ("Roll", (19, 3, 46, 14)),
        ("Put Away", ((2, 3, 24, 14), (27, 3, 62, 17))),
        ("Surface", (5, 3, 58, 14)),
        ("Stop", (16, 3, 49, 16)),
    ),
    (
        ("Barrier", (7, 3, 57, 14)),
        ("Climb", (12, 3, 52, 14)),
        ("Reel", (17, 3, 47, 14)),
        ("Swim", (13, 3, 50, 14)),
    ),
    (
        ("Return", (8, 3, 56, 14)),
        ("Drop", (15, 3, 50, 17)),
        ("Info", (18, 3, 45, 14)),
        ("Punch", (10, 3, 54, 14)),
    ),
    (
        ("Open", (13, 3, 51, 17)),
        ("Down", (12, 3, 52, 14)),
        ("Soar", (17, 3, 46, 14)),
        ("Pound", (10, 3, 55, 14)),
    ),
    (
        ("Jump", (13, 3, 52, 17)),
        ("Save", (16, 3, 49, 14)),
        ("Snap", (14, 3, 50, 16)),
        ("Hook", (14, 3, 50, 14)),
    ),
    (
        ("Select", (10, 3, 55, 14)),
        ("Speak", (10, 3, 54, 17)),
        ("Explode", (7, 3, 57, 15)),
        ("Shoot", (11, 3, 53, 14)),
    ),
    (
        ("Dive", (18, 3, 48, 14)),
        ("Next", (18, 3, 48, 14)),
        ("Dance", (11, 4, 52, 14)),
        ("Snap", (14, 3, 50, 16)),
    ),
    (
        ("Faster", (10, 3, 55, 14)),
        ("Grab", (15, 3, 50, 14)),
        ("March", (12, 3, 53, 14)),
        ("Proceed", (5, 3, 58, 14)),
    ),
)

FRENCH = (
    (
        ("Attaquer", (2, 3, 61, 16)),
        ("Jeter", (14, 3, 49, 14)),
        ("Annuler", (4, 3, 60, 14)),
        ("En boule", ((3, 3, 19, 14), (24, 3, 60, 14))),
        ("Couler", (9, 3, 55, 14)),
    ),
    (
        ("Voir", (17, 3, 47, 14)),
        ("Rouler", (8, 3, 55, 14)),
        ("Ranger", (9, 3, 54, 17)),
        ("Surface", (5, 3, 57, 14)),
        ("Flotter", (9, 3, 54, 14)),
    ),
    (
        ("Barrière", (3, 2, 61, 14)),
        ("Monter", (8, 3, 58, 14)),
        ("Ramener", (3, 3, 61, 14)),
        ("Nager", (12, 4, 52, 17)),
    ),
    (
        ("Retour", (8, 3, 56, 14)),
        ("Poser", (11, 3, 52, 14)),
        ("Info", (18, 3, 45, 14)),
        ("Poing", (10, 4, 50, 16)),
    ),
    (
        ("Ouvrir", (9, 3, 55, 14)),
        ("Descendre", (2, 3, 62, 14)),
        ("S'envoler", (2, 3, 62, 14)),
        ("Écraser", (6, 2, 56, 14)),
    ),
    (
        ("Sauter", (8, 3, 56, 14)),
        ("Sauvegarder", (1, 3, 63, 16)),
        ("Photo", (12, 3, 52, 14)),
        None,
    ),
    (
        ("Choisir", (9, 3, 56, 14)),
        ("Parler", (10, 3, 54, 14)),
        ("Exploser", (4, 3, 59, 15)),
        ("Tirer", (13, 4, 47, 14)),
    ),
    (
        ("Plonger", (4, 3, 58, 15)),
        ("Suite", (16, 3, 49, 14)),
        ("Danser", (9, 3, 54, 14)),
        None,
    ),
    (
        ("Galoper", (4, 3, 59, 16)),
        ("Saisir", (13, 3, 54, 14)),
        ("Défiler", (10, 3, 54, 14)),
        ("Proceed", (5, 3, 58, 14)),
    ),
)

SPANISH = (
    (
        ("Atacar", (8, 3, 56, 14)),
        ("Lanzar", (8, 3, 56, 14)),
        ("Anular", (8, 3, 57, 14)),
        ("Rodar", (11, 3, 53, 14)),
        ("Hundirse", (2, 3, 62, 14)),
    ),
    (
        ("Mirar", (13, 3, 50, 14)),
        ("Rodar", (10, 3, 52, 14)),
        ("Guardar", (3, 3, 62, 14)),
        ("Emerger", (2, 4, 61, 17)),
        ("Parar", (13, 4, 50, 14)),
    ),
    (
        ("Barrera", (5, 3, 59, 14)),
        ("Subir", (13, 3, 51, 14)),
        ("Recoger", (2, 3, 62, 17)),
        ("Nadar", (10, 3, 53, 14)),
    ),
    (
        ("Volver", (8, 3, 54, 14)),
        ("Soltar", (10, 3, 53, 14)),
        ("Detalles", (3, 3, 60, 14)),
        ("Golpear", (4, 3, 59, 16)),
    ),
    (
        ("Abrir", (14, 3, 50, 14)),
        ("Bajar", (13, 3, 50, 17)),
        ("Volar", (12, 3, 51, 14)),
        ("Machacar", (3, 3, 61, 14)),
    ),
    (
        ("Saltar", (11, 3, 54, 14)),
        ("Guardar", (2, 3, 62, 14)),
        ("Tomar", (9, 4, 55, 14)),
        None,
    ),
    (
        ("Elegir", (11, 3, 53, 16)),
        ("Hablar", (8, 3, 55, 14)),
        ("Explotar", (3, 3, 61, 16)),
        ("Disparar", (3, 4, 62, 16)),
    ),
    (
        ("Meterse", (2, 3, 60, 14)),
        ("Siguiente", (2, 3, 62, 16)),
        ("Bailar", (11, 3, 52, 14)),
        None,
    ),
    (
        ("Galopar", (3, 3, 60, 16)),
        ("Agarrar", (4, 3, 60, 16)),
        ("Desfilar", (5, 3, 60, 14)),
        None,
    ),
)


GERMAN = (
    (
        ("Angreifen", (2, 3, 62, 17)),
        ("Werfen", (6, 3, 57, 14)),
        ("Beenden", (2, 3, 62, 14)),
        ("Einrollen", (4, 3, 60, 14)),
        ("Sinken", (8, 3, 55, 14)),
    ),
    (
        ("Ansehen", (2, 3, 61, 14)),
        ("Rollen", (10, 3, 55, 14)),
        ("Zurück", (9, 2, 54, 14)),
        ("Hoch", (14, 3, 49, 14)),
        ("Stopp", (11, 3, 53, 17)),
    ),
    (
        ("Kraftfeld", (2, 3, 61, 14)),
        ("Hinauf", (8, 3, 56, 14)),
        ("Einholen", (2, 3, 62, 14)),
        ("Schwimmen", (2, 3, 62, 14)),
    ),
    (
        ("Zurück", (7, 3, 58, 15)),
        ("Ablegen", (3, 3, 61, 17)),
        ("Info", (19, 3, 46, 14)),
        ("Schlag", (8, 3, 55, 17)),
    ),
    (
        ("Öffnen", (8, 1, 54, 14)),
        ("Hinab", (11, 2, 53, 14)),
        ("Fliegen", (9, 3, 55, 17)),
        ("Stampfen", (1, 3, 62, 16)),
    ),
    (
        ("Springen", (2, 3, 62, 17)),
        ("Speichern", (2, 3, 63, 16)),
        ("Auslöser", (3, 3, 61, 14)),
        None,
    ),
    (
        ("O.K.", (17, 3, 46, 14)),
        ("Reden", (10, 3, 55, 14)),
        ("Bumm!", (9, 3, 56, 14)),
        ("Schießen", (3, 3, 62, 14)),
    ),
    (
        ("Abtauchen", (2, 3, 62, 14)),
        ("Weiter", (10, 3, 54, 14)),
        ("Tanzen", (7, 3, 56, 14)),
        None,
    ),
    (
        ("Schneller", (2, 3, 62, 14)),
        ("Aktion", (8, 3, 55, 14)),
        ("Marsch", (8, 3, 56, 14)),
        None,
    ),
)

ITALIAN = (
    (
        ("Attacca", (4, 3, 60, 14)),
        ("Lancia", (9, 3, 56, 14)),
        ("Annulla", (5, 3, 59, 14)),
        ("Arrotolati", (2, 3, 62, 14)),
        ("Immergiti", (2, 3, 62, 17)),
    ),
    (
        ("Esamina", (3, 3, 61, 14)),
        ("Rotola", (9, 3, 56, 14)),
        ("Riponi", (12, 3, 53, 17)),
        ("Risali", (13, 3, 52, 14)),
        ("Fermati", (6, 4, 58, 14)),
    ),
    (
        ("Barriera", (2, 3, 61, 14)),
        ("Sali", (19, 3, 45, 14)),
        ("Avvolgi", (8, 2, 56, 17)),
        ("Nuota", (11, 3, 54, 14)),
    ),
    (
        ("Indietro", (3, 3, 60, 14)),
        ("Lascia", (9, 3, 55, 14)),
        ("Info", (19, 3, 46, 14)),
        ("Pugno", (9, 4, 54, 17)),
    ),
    (
        ("Apri", (17, 3, 47, 17)),
        ("Scendi", (8, 3, 56, 14)),
        ("Vola", (16, 3, 48, 14)),
        ("Impatto", (6, 3, 59, 17)),
    ),
    (
        ("Salta", (14, 3, 51, 14)),
        ("Salva", (13, 3, 52, 14)),
        ("Scatta", (9, 3, 56, 14)),
        ("Arpione", (4, 3, 59, 17)),
    ),
    (
        ("Conferma", (1, 3, 61, 14)),
        ("Parla", (14, 2, 51, 14)),
        ("Esplodi", (7, 3, 57, 17)),
        ("Bolla", (14, 3, 49, 14)),
    ),
    (
        ("Immergiti", (2, 3, 61, 17)),
        ("Avanti", (9, 3, 55, 14)),
        ("Balla", (14, 3, 49, 14)),
        ("Scatta", (9, 3, 56, 14)),
    ),
    (
        ("Sprona", (8, 3, 57, 17)),
        ("Afferra", (6, 3, 57, 14)),
        ("Marcia", (10, 4, 56, 14)),
        ("Avanti", (8, 3, 55, 14)),
    ),
)


# PAL shares the action tracks but has its own wording in these cells.
PAL_FRENCH = {
    (0, 0): ("Attaque", (5, 3, 59, 17)),
    (0, 2): ("Retour", (8, 3, 55, 14)),
    (1, 1): ("Roulade", (3, 3, 61, 14)),
    (5, 2): ("Cliché", (11, 3, 52, 15)),
    (8, 0): ("Galop", (12, 3, 52, 17)),
    (8, 2): ("Marche", (7, 3, 57, 14)),
    (8, 3): None,
}
PAL_SPANISH = {
    (7, 1): ("Seguir", (11, 3, 54, 17)),
    (8, 1): ("Coger", (10, 2, 53, 17)),
    (8, 2): ("Marchar", (5, 3, 60, 14)),
}


def generate(font):
    blob = bytearray()
    for rows, overrides in ((ENGLISH, {}), (FRENCH, {}), (SPANISH, {}), (GERMAN, {}),
                            (ITALIAN, {}), (FRENCH, PAL_FRENCH), (SPANISH, PAL_SPANISH)):
        for r, row in enumerate(rows):
            for c, base in enumerate(row):
                cell = overrides.get((r, c), base)
                if cell is None:
                    blob.extend(bytes(64 * 18 * 4**2 * 2))
                    continue
                label, bounds = cell
                words = label.split()
                boxes = (bounds,) if len(words) == 1 else bounds
                blob.extend(patch(font, (64, 18), zip(words, boxes, strict=True), 1.7))
    # The eight number frames share one strip across all HUD languages.
    for digit in range(1, 9):
        left = 3 if digit == 4 else 4
        right = 10 if digit == 1 else 13
        blob.extend(patch(font, (16, 16), [(str(digit), (left, 2, right, 14))], 1.7))
    return struct.pack(">I", len(blob)) + zlib.compress(blob, 9)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("font", type=Path, help="Nunito Sans variable TTF")
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    font = ImageFont.truetype(str(args.font), 512)
    font.set_variation_by_axes([900, 100, 12, 500])
    args.output.write_bytes(generate(font))
