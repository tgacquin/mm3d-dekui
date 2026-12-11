#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Generate the 4x menu label patches from Nunito Sans and Noto Sans variable TTFs (Pillow, NumPy, SciPy)."""
import argparse
from pathlib import Path
import struct
import zlib

import numpy as np
from PIL import Image, ImageChops, ImageDraw, ImageFont
from scipy.ndimage import distance_transform_edt

# Bounds from the approved lettering proof. The M and A share their feet.
# The s and t move together to close the outlined gap after the numeral.
NOTES = [(12,11,41,51),(45,22,73,51),(75,21,103,52),(109,21,138,51),(144,13,163,52),
         (186,12,218,51),(225,21,254,52),(257,13,276,52),(279,21,307,52),(312,22,338,52)]
MASKS = [(25,25,80,85),(73,25,129,85),(139,22,180,85),(188,25,233,85),(241,22,279,85)]
DAY = [(24.5,27,65.5,116),(84.5,49,140.5,115),(149.5,34,190.5,115)]
SS = 16
HD = 4
# The selected 80% proof applies to the left-hand green banner titles.
HEADER_OUTLINE = 2.25 * 0.80

def ink(font, text):
    box = font.getbbox(text)
    image = Image.new('L', (box[2]-box[0], box[3]-box[1]))
    ImageDraw.Draw(image).text((-box[0], -box[1]), text, font=font, fill=255)
    return image.crop(image.getbbox())

def patch(font, size, runs, radius):
    # Composite the complete face first so a border can never cross a white join.
    face = Image.new('L', (size[0]*SS, size[1]*SS))
    for text, (left, top, right, bottom) in runs:
        x, y, r, b = [round(c*SS) for c in (left, top, right, bottom)]
        glyph = ink(font, text).resize((r-x, b-y), Image.Resampling.LANCZOS)
        face.paste(ImageChops.lighter(face.crop((x,y,r,b)), glyph), (x,y))
    distance = distance_transform_edt(np.asarray(face) < 128)
    coverage = Image.fromarray(np.uint8(np.clip(radius*SS + .5-distance, 0, 1)*255))
    target = (size[0]*HD, size[1]*HD)
    alpha = np.asarray(coverage.resize(target, Image.Resampling.BOX), dtype='float32')
    white = np.asarray(face.resize(target, Image.Resampling.BOX), dtype='float32')
    # Store straight-alpha luminance plus coverage, as expected by the native material.
    intensity = np.where(alpha > 0, 255 * np.minimum(white / np.maximum(alpha, 1), 1), 0)
    return np.stack((np.rint(intensity),alpha),axis=-1).astype('uint8').tobytes()

def fitted(text, boxes, reference, target):
    x,y,w,h = target
    left,top,right,bottom = reference
    def place(box):
        a,b,c,d = box
        return (x+(a-left)*w/(right-left), y+(b-top)*h/(bottom-top),
                x+(c-left)*w/(right-left), y+(d-top)*h/(bottom-top))
    return [(ch,place(box)) for ch,box in zip(text.replace(' ',''),boxes,strict=True)]

def generate(header_font, number_font):
    en = [
        fitted('MASKS',MASKS,(25,22,279,85),(3,3,41,10)),
        fitted('1st',DAY,(21,27,194,116),(7,6,28,14)),
        fitted('Event Notes',NOTES,(12,11,338,52),(3,5,101,14)),
    ]
    fr = [[('Masques',(3,3,54,14))],[('1',(11,6,19,20)),('er',(20,5,38,15))],
          [('Historique',(3,5,89,21))]]
    es = [[('Máscaras',(3,2,62,12))],[('1.',(11,6,27,20)),('º',(28,5,34,12))],
          [('Lista de eventos',(2,5,114,19))]]
    de = [[("Masken", (5, 4, 53, 13))], [("1.", (11, 6, 26, 20))], [("Fälle", (3, 5, 41, 18))]]
    it = [[("Maschere", (3, 3, 62, 12))], [("1", (11, 6, 18, 20)), ("°", (22, 5, 27, 12))], [("Diario eventi", (3, 5, 104, 19))]]
    # SubMenuTitle uses its own title atlas and a separate three-cell day strip.
    # Coordinates are the native white-ink bounds within each pane.
    titles = (
        [('Items',(3,5,48,19)), ('Masks',(3,5,54,19)), ('Gear',(3,5,43,19)),
         ('Map',(3,5,37,21)), ('Schedule',(3,5,79,19)), ('Song of Double Time',(2,6,141,21)),
         ('Visions', (2, 5, 63, 18)), ('Options', (3, 5, 68, 21)),
         ('Soar to where?', (3, 5, 131, 19)), ('Alarm', (3, 5, 51, 18))],
        [('Inventaire',(4,5,87,19)), ('Masques',(3,5,76,21)), ('Statut quête',(4,4,108,21)),
         ('Carte',(2,5,47,19)), ('Horaires',(4,5,74,19)), ('Chant du temps accéléré',(2,6,141,21)),
         ('Visions', (3, 5, 64, 19)), ('Options', (4, 5, 69, 21)),
         ('Où voulez-vous aller?', (2, 5, 137, 19)), ('Rappel', (4, 5, 60, 21))],
        [('Inventario',(4,5,89,19)), ('Máscaras',(3,5,81,19)), ('Equipo',(4,5,61,21)),
         ('Mapa',(3,5,48,21)), ('Horario',(3,5,64,19)), ('Canción del doble tiempo',(2,7,142,21)),
         ('Visiones', (3, 5, 74, 19)), ('Opciones', (4, 5, 81, 21)),
         ('¿Adónde quieres volar?', (2, 6, 141, 21)), ('Alarma', (3, 5, 62, 18))],
        [
            ("Inventar", (4, 5, 73, 18)),
            ("Masken", (3, 5, 66, 19)),
            ("Status", (4, 5, 58, 19)),
            ("Karte", (3, 5, 47, 19)),
            ("Zeitplan", (3, 5, 71, 21)),
            ("Thema der Zeit im Wind", (2, 7, 141, 19)),
            ("Visionen", (2, 5, 74, 19)),
            ("Optionen", (3, 5, 79, 21)),
            ("Ziel wählen", (3, 5, 98, 19)),
            ("Wecker", (3, 5, 64, 19)),
        ],
        [
            ("Strumenti", (4, 5, 86, 19)),
            ("Maschere", (3, 5, 82, 19)),
            ("Inventario", (4, 5, 89, 19)),
            ("Mappa", (3, 5, 59, 21)),
            ("Programmi", (4, 5, 93, 21)),
            ("Canzone del tempo accelerato", (2, 8, 141, 20)),
            ("Visioni", (3, 5, 60, 19)),
            ("Opzioni", (4, 5, 66, 21)),
            ("Dove vuoi volare?", (3, 5, 138, 19)),
            ("Sveglia", (4, 5, 64, 21)),
        ],
    )
    days = (
        [fitted('1st',DAY,(21,27,194,116),(6,6,28,14)),
         [('2nd',(4,5,38,20))], [('Final',(2,6,39,21))]],
        [[('1',(6,6,14,20)),('er',(16,5,36,15))],
         [('2',(4,6,17,20)),('e',(18,5,27,15))],
         [('3',(4,6,16,21)),('e',(17,5,26,15))]],
        [[('1.',(6,6,22,20)),('º',(23,5,29,12))],
         [('2.',(8,6,24,20)),('º',(25,5,31,12))], [('Final',(2,6,39,21))]],
        [[("1.", (17, 6, 32, 20))], [("2.", (17, 5, 32, 20))], [("3.", (17, 6, 32, 21))]],
        [[("1", (3, 6, 10, 20)), ("°", (14, 5, 19, 12))], [("2", (5, 5, 15, 20)), ("°", (18, 5, 23, 12))], [("3", (7, 5, 17, 21)), ("°", (20, 5, 25, 12))]],
    )
    blob = bytearray()
    for language, headings, ordinals in zip((en,fr,es,de,it), titles, days, strict=True):
        mask, first_day, event_notes = language
        blob.extend(patch(header_font,(64,16),mask,2))
        blob.extend(patch(number_font,(44,24),first_day,1.9))
        blob.extend(patch(header_font,(116,24),event_notes,HEADER_OUTLINE))
        for index, heading in enumerate(headings):
            # The schedule tile shares its left 28 pixels with a notebook icon.
            width = 116 if index == 4 else 144
            blob.extend(patch(header_font,(width,24),[heading],HEADER_OUTLINE))
        for ordinal in ordinals:
            blob.extend(patch(number_font,(42,24),ordinal,1.9))
    # SubMenuTitle's four digit panes use 12x24 cells; the colon uses 8x20.
    # Fit each glyph to its visible native bounds. Isolate each outline at
    # the cell edge so that advancing the clock never picks up a neighbor.
    clock = np.zeros((22*HD,128*HD,2), dtype=np.uint8)
    bounds = [(3,5,10,19),(3,5,8,18),(3,5,10,18),(3,5,10,19),(2,5,10,18),
              (3,5,11,19),(2,5,11,19),(3,5,10,18),(2,5,11,19),(2,5,10,19),(2,9,5,18)]
    for index, (char, box) in enumerate(zip('0123456789:',bounds,strict=True)):
        width = 8 if char == ':' else 12
        tile = patch(number_font,(width,22),[(char,box)],1.9)
        start = 12*index*HD
        clock[:,start:start+width*HD] = np.frombuffer(tile,np.uint8).reshape(22*HD,width*HD,2)
    blob.extend(clock.tobytes())
    # File-select day two and three have separate native placements in German and Italian.
    for runs in (
        [('2.', (10, 5, 25, 20))],
        [('3.', (11, 6, 27, 20))],
        [('2', (9, 5, 19, 20)), ('°', (20, 5, 25, 12))],
        [('3', (7, 5, 17, 21)), ('°', (18, 5, 24, 12))],
    ):
        blob.extend(patch(number_font,(44,24),runs,1.9))
    return struct.pack('>I',len(blob))+zlib.compress(blob,9)

if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('header_font',type=Path,help='Nunito Sans variable TTF')
    parser.add_argument('number_font',type=Path,help='Noto Sans variable TTF')
    parser.add_argument('output',type=Path)
    args = parser.parse_args()
    header_font = ImageFont.truetype(str(args.header_font),512)
    header_font.set_variation_by_axes([900,100,12,500])
    number_font = ImageFont.truetype(str(args.number_font),512)
    number_font.set_variation_by_axes([900,100])
    args.output.write_bytes(generate(header_font,number_font))
