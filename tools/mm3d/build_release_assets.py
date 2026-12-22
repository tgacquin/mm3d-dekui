#!/usr/bin/env python3
"""Reconstruct the frozen release baseline from user-supplied assets, without private recipes.
No game data is embedded. Inputs and every output must match the public fingerprint manifest.
"""
import argparse
import json
from pathlib import Path
import shutil
import struct
import tempfile
from release_setup import digest, safe, write
from restore_action_flips import patch as restore_actions
from stop_map_slides import patch as stop_slides
from classic_owl_text import prepare as prepare_owl
import clock_tower
import european_dialogue
import single_screen_text as text
from classic_localized_text import build as prepare_localized

RESOURCES = Path(__file__).resolve().parents[2] / 'resources/mm3d'


def floats(data, values):
    result = bytearray(data)
    for offset, value in values.items():
        struct.pack_into('<f', result, offset, value)
    return bytes(result)


def transform(name, source, original_play):
    if name == clock_tower.SCENE:
        return clock_tower.remove_intro(source)
    if name == clock_tower.ROOM:
        return clock_tower.remove_stone(source)
    if name == 'Joker.Main.Play.gar':
        return restore_actions(original_play, source)
    if name == 'Joker.Main.Play.SubMenu.gar':
        result = bytearray(stop_slides(source)[0])
        # UpQuestlist null_plate07/08 object flags: enable default visibility
        # (0x0e -> 0x0f), retaining native animation and all other flags.
        for offset in (0x9eec, 0x9f74):
            if struct.unpack_from('<H', result, offset)[0] != 14:
                raise ValueError('Unexpected notebook row visibility flags')
            struct.pack_into('<H', result, offset, 15)
        return bytes(result)
    if name == 'Joker.Main.New.gar':
        # Frozen installed HUD poses, preserving the editor's C++ float arithmetic.
        margin = struct.unpack('<f', struct.pack('<f', 240 * 16 / 9))[0]
        margin = (margin - 400) / 2
        values = {}
        for offset, x, shift in ((0x1388,0,margin),(0x13cc,373,margin),
            (0x1498,20,-margin),(0x1c4c,8,-margin),(0x1e28,8,-margin),
            (0x2994,0,-margin),(0x6ee4,0,margin)):
            values[offset] = x + shift
        values.update({0x149c:53.6, 0x2f70:-23.4, 0x2f7c:2,
                       0x6ae8:15-margin, 0x6aec:49.6})
        return floats(source, values)
    if name == 'Joker.Main.gar':
        # Installed SubMenuTitle poses predate currently saved header slider values.
        # Do not reapply defaults: that would change the captured appearance.
        values = {}
        for base, x, y in ((0xb368,-13.209999084472656,.5199999809265137),
                           (0xba0c,-13.209999084472656,.5199999809265137),
                           (0xba94,-12.949999809265137,.5199999809265137),
                           (0xbb1c,66.54999542236328,-.570000171661377)):
            values.update({base:x,base+4:y,base+12:.87,base+16:.87})
        values.update({0xc3e4:-40,0xc3f0:480,0xc414:-50,0xc420:500})
        return floats(source, values)
    if name == 'Joker.Main.gar.mm3d-header-source':
        # Historical Telop pose present in header source baseline only.
        return floats(source, {0xd03c:10,0xd054:1.3,0xd058:1.3,
                               0xd094:-40/3,0xd0a0:400+80/3,0xd0a4:24 * struct.unpack("<f", struct.pack("<f", 1.3))[0]})
    if name == 'Joker.gar':
        return floats(source, {0x590:400+80/3})
    return source  # Required clean baselines and unchanged Restoration inputs.


ENDING_THANKS = {
    'use': 'Thank you for playing DekUI!', 'eue': 'Thank you for playing DekUI!',
    'usf': 'Merci d’avoir joué à DekUI !', 'euf': 'Merci d’avoir joué à DekUI !',
    'uss': '¡Gracias por jugar a DekUI!', 'eus': '¡Gracias por jugar a DekUI!',
    'eug': 'Danke fürs Spielen von DekUI!', 'eui': 'Grazie per aver giocato a DekUI!',
}


def ending_credit(data, name):
    # The last remake staff entry has five empty four-line blocks before the
    # separate copyright entry. Fill line two of block three, keeping all cues.
    count, language = struct.unpack_from('<II', data, 8)
    raw = text.messages(data, language)[0x562f]
    tokens = text.decode(raw)
    blank = [(0x3a, 11), (1,), (1,), (1,), (2,)]
    tail = blank * 4 + blank[:-1] + [(0,)]
    if tokens[-len(tail):] != tail or 'Satoru Iwata' not in tokens[:-len(tail)]:
        raise ValueError('Unrecognized final remake credit in ' + name)
    line = len(tokens) - len(tail) + 2 * len(blank) + 2
    tokens.insert(line, ENDING_THANKS[name])
    updated = text.encode(tokens)
    result = bytearray(data)
    row = next(at for at in range(16, 16 + count * 20, 20)
               if struct.unpack_from('<H', data, at)[0] == 0x562f)
    result.extend(bytes(-len(result) % 4))
    struct.pack_into('<II', result, row + 12, len(result), len(updated))
    result.extend(updated)
    return bytes(result)


def build(original, restoration, output):
    manifest = json.loads((RESOURCES / 'setup-fingerprints.json').read_text())
    japanese = original / 'romfs/message/jp/jpj.gmsg'
    if japanese.is_file():
        manifest['files'] = [manifest['japan_code'] if e['output'] == 'code.bps' else e
                             for e in manifest['files']]
    roots = {'original': original, 'restoration': restoration}
    if output.exists():
        raise ValueError('Output exists; refusing to overwrite')
    # Validate every input before creating output. Action tracks come from original ROM too.
    sources = {}
    for entry in manifest['files']:
        data = safe(roots[entry['input_root']], entry['input']).read_bytes()
        if digest(data) != entry['input_sha256']:
            raise ValueError('Unsupported input: ' + entry['input'])
        sources[entry['output']] = data
    play = (original / 'romfs/layout/Joker.Main.Play.gar').read_bytes()
    if digest(play) != manifest['original_action_sha256']:
        raise ValueError('Unsupported original action archive')
    output.parent.mkdir(parents=True, exist_ok=True)
    stage = Path(tempfile.mkdtemp(prefix='.mm3d-assets-', dir=output.parent))
    try:
        for entry in manifest['files']:
            data = transform(Path(entry['output']).name, sources[entry['output']], play)
            if len(data) != entry['size'] or digest(data) != entry['output_sha256']:
                raise ValueError('Reconstruction mismatch: ' + entry['output'])
            write(stage, entry['output'], data)
        # Expand native message storage from the user's verified game. Runtime
        # hooks select classic wording only when the corresponding option is on.
        messages = original / 'romfs/message'
        if japanese.is_file():
            write(stage, 'romfs/message/jp/jpj.gmsg', european_dialogue.prepare(japanese.read_bytes(), 'jpj'))
        elif (messages / 'eu').is_dir():
            english, _, _ = prepare_owl((messages / 'eu/eue.gmsg').read_bytes(), language=16)
            write(stage, 'romfs/message/eu/eue.gmsg', ending_credit(english, 'eue'))
            for name in european_dialogue.LOCALES:
                filename = name + '.gmsg'
                source = ending_credit((messages/'eu'/filename).read_bytes(), name)
                data = european_dialogue.prepare(source, name)
                write(stage, 'romfs/message/eu/'+filename, data)
        else:
            english, _, _ = prepare_owl((messages / 'us/use.gmsg').read_bytes())
            localized, _ = prepare_localized(messages / 'us')
            for name, data in {'use.gmsg': english, **localized}.items():
                write(stage, 'romfs/message/us/' + name, ending_credit(data, Path(name).stem))
        stage.rename(output)
    finally:
        if stage.exists():
            shutil.rmtree(stage)
    return len(manifest['files'])


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ('original', 'restoration', 'output'):
        parser.add_argument('--'+name, type=Path, required=True)
    args = parser.parse_args()
    print('Verified assets:', build(args.original, args.restoration, args.output))
