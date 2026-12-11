#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Build static Latin font instances for the dawn-card renderer (fontTools)."""
import argparse
from io import BytesIO
from pathlib import Path
import struct
import zlib
from fontTools import subset
from fontTools.ttLib import TTFont
from fontTools.varLib.instancer import instantiateVariableFont

def instances(path, weights):
    font = TTFont(path, recalcTimestamp=False)
    options = subset.Options()
    options.layout_features = ['kern']
    options.name_IDs += [13, 14]  # Preserve license and license URL in each face.
    sub = subset.Subsetter(options=options)
    sub.populate(text=''.join(chr(i) for i in range(32,127))+'äèéí')
    sub.subset(font)
    for weight in weights:
        axes = {a.axisTag: a.defaultValue for a in font['fvar'].axes}
        axes['wght'] = weight
        face = instantiateVariableFont(font,axes)
        stream = BytesIO()
        face.save(stream)
        yield stream.getvalue()

if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ('nunito','noto','stix','alegreya','output'):
        parser.add_argument(name,type=Path)
    args = parser.parse_args()
    faces = [face for path,minimum in ((args.nunito,600),(args.noto,600),(args.stix,400),(args.alegreya,400))
             for face in instances(path,range(minimum,minimum+301,25))]
    offset = 4*(len(faces)+1)
    offsets = [offset]
    for face in faces:
        offsets.append(offsets[-1]+len(face))
    raw = struct.pack('<'+'I'*len(offsets),*offsets)+b''.join(faces)
    args.output.write_bytes(struct.pack('>I',len(raw))+zlib.compress(raw,9))
