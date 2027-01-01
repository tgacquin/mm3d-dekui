"""Package reviewed DekUI-specific artwork and message overrides, never a game's GMSG/GZF."""
import base64
import csv
import json
from pathlib import Path
import shutil
import sys

LANGUAGES = ('pt-BR', 'ru', 'pl', 'ar', 'zh-Hans')
DEST = Path(__file__).resolve().parents[2] / 'src/mm3d/fan'
BOSSES = ('odoruwa', 'goat', 'gujorg', 'twinmold', 'majora_mask', 'majora_avatar', 'majora_demon')


# The art kit predates the directional pictograms. Keep these overrides in
# the import step so rebuilding the pack preserves them. Arabic is stored in
# visual order, like the rest of the kit.
CONTROL_LINES = {
    'pt-BR': ('Aperte o {Stick} direito\npara mirar.',
              'Aperte {Down} para usar a\nmáscara. Aperte de novo\npara voltar ao normal.',
              'inferior direito. Aperte o\n{Stick} esquerdo para exibi-lo\nou ocultá-lo.'),
    'pl': ('Wciśnij prawą {Stick},\nby celować.',
           'Naciśnij {Down}, by założyć\nmaskę. Naciśnij ponownie,\nby ją zdjąć.',
           'prawej. Wciśnij lewą {Stick}, by\nją ukryć lub pokazać.'),
    'ru': ('Нажми правый {Stick}, чтобы\nприцелиться.',
           'Нажми {Down}, чтобы надеть\nмаску. Нажми ещё раз,\nчтобы снять её.',
           'Нажми левый {Stick}, чтобы\nскрыть или показать её.'),
    'ar': ('.ﺐﻳﻮﺼﺘﻠﻟ ﻰﻨﻤﻴﻟﺍ {Stick} ﻂﻐﺿﺍ',
           '.ﻉﺎﻨﻘﻟﺍ ﺀﺍﺪﺗﺭﻻ {Down} ﻂﻐﺿﺍ\n.ﻚﺘﻌﻴﺒﻄﻟ ﺓﺩﻮﻌﻠﻟ ﺍﺩﺪﺠﻣ ﻂﻐﺿﺍ',
           'ﻭﺃ ﺎﻫﺭﺎﻬﻇﻹ ﻯﺮﺴﻴﻟﺍ {Stick} ﻂﻐﺿﺍ\n.ﺎﻬﺋﺎﻔﺧﺇ'),
    'zh-Hans': ('按下右{Stick}取景。',
                '按{Down}戴上面具。\n再按一次即可恢复原状。',
                '按下左{Stick}即可显示或隐藏。'),
}


def control_glyphs(entries, language):
    from single_screen_text import decode, encode, markup
    aim, mask, minimap = CONTROL_LINES[language]
    for mid, line in [('0043', aim), ('09e3', aim), ('0078', mask), ('1d18', minimap)]:
        variant = 'Standard' if mid == '0078' else 'Stick click'
        tokens = decode(base64.b64decode(entries[mid][variant]))
        if mid in ('0043', '09e3'):
            start = tokens.index((41, 10) if mid == '0043' else (1,)) + 1
            end = max(i for i, t in enumerate(tokens[:tokens.index((37, 1))]) if t == (1,))
        elif mid == '0078':
            start = max(i for i, t in enumerate(tokens) if t == (2,)) + 2
            end = tokens.index((49, 0), start)
        else:
            start = tokens.index((1,), tokens.index((2,))) + 1
            end = tokens.index((49, 1), start)
        if not all(isinstance(t, str) or t == (1,) for t in tokens[start:end]):
            raise ValueError(f'Unexpected control in {language} {mid}')
        tokens[start:end] = markup(line)
        entries[mid][variant] = base64.b64encode(encode(tokens)).decode('ascii')


def regional_boss_titles(root):
    # Match the source card, including art shared by several cartridges.
    languages = ('usen', 'uses', 'usfr', 'euen', 'eues', 'eufr', 'eude', 'euit')
    needed = {(lang, name) for lang in languages for name in BOSSES}
    images = {}
    with (root / 'Boss/Cards.csv').open(encoding='utf-8-sig', newline='') as f:
        for row in csv.DictReader(f):
            lang, name = row['lang'], row['name']
            if lang not in languages:
                continue
            needed.remove((lang, name))
            key = f"{int(row['source'], 16):016x}"
            data = (root / 'Boss/Artwork' / lang / (name + '.png')).read_bytes()
            if images.setdefault(key, data) != data:
                raise ValueError(f'Conflicting boss artwork for {key}')
    if needed:
        raise ValueError(f'Missing boss titles: {sorted(needed)}')
    folder = DEST / 'boss'
    folder.mkdir(parents=True, exist_ok=True)
    for key, data in images.items():
        (folder / (key + '.png')).write_bytes(data)


def build(root):
    rows = json.loads((root / 'labels.json').read_text(encoding='utf-8'))
    messages = json.loads((root / 'Dialogue/messages.json').read_text(encoding='utf-8'))
    boxes = {}
    for row in rows:
        boxes.setdefault(row['sheet'], []).append([row[k] for k in ('x', 'y', 'w', 'h')])
    assert len(rows) == 109
    DEST.mkdir(exist_ok=True)
    regional_boss_titles(root)
    (DEST / 'cells.json').write_text(json.dumps(boxes, indent=1) + '\n')
    # The Japanese release supplies its own script. Its four dialogue pages
    # and one furigana page use the verified Japanese character order.
    japanese = DEST / 'jp'
    japanese.mkdir(exist_ok=True)
    for sheet in boxes:
        shutil.copyfile(root / 'Artwork/jp/Sheets' / (sheet + '.png'), japanese / (sheet + '.png'))
    for boss in BOSSES:
        shutil.copyfile(root / 'Boss/Artwork/jp' / (boss + '.png'), japanese / (boss + '.png'))
    for i in range(5):
        name = f'page-{i:02d}.png'
        shutil.copyfile(root / 'Artwork/jp/Glyphs' / name, japanese / name)
    for lang in LANGUAGES:
        folder = DEST / lang
        folder.mkdir(exist_ok=True)
        # Keep each feature's variants in runtime order, with no original game script.
        entries = {}
        for row in messages:
            if row['language'] != lang:
                continue
            payload = base64.b64decode(row['payload'], validate=True)
            assert len(payload) == row['length'] and 0 < len(payload) < 65536
            variants = entries.setdefault(row['id'], {})
            assert row['variant'] not in variants
            variants[row['variant']] = row['payload']
        assert sum(map(len, entries.values())) == 319
        control_glyphs(entries, lang)
        (folder / 'dialogue.json').write_text(json.dumps(entries, indent=1, sort_keys=True) + '\n')
        art = root / 'Artwork' / lang
        for sheet in boxes:
            shutil.copyfile(art / 'Sheets' / (sheet + '.png'), folder / (sheet + '.png'))
        for boss in BOSSES:
            shutil.copyfile(root / 'Boss/Artwork' / lang / (boss + '.png'), folder / (boss + '.png'))
        # Chinese glyph positions are provisional and must never replace a real font by index.
        if lang != 'zh-Hans':
            for i in range(3):
                name = f'page-{i:02d}.png'
                shutil.copyfile(art / 'Glyphs' / name, folder / name)


if __name__ == '__main__':
    build(Path(sys.argv[1]))
