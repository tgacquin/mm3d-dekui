"""Prepare optional text from the player's European or Japanese Rev 1 archive.

Keep the original GMSG index and payload intact. Append alternate messages and a
sorted directory so the guest lookup hook can select them without reallocating.
"""
import json
import japanese_dialogue
import re
import struct

import classic_localized_text as classic
import single_screen_text as text
from double_prices import decode, encode
from localized_prices import compile_localized

LOCALES = {'euf': ('french', 64), 'eus': ('spanish', 128),
           'eug': ('german', 32), 'eui': ('italian', 256)}
CLASSIC = {
    'german': dict(
        choices=('Ja', 'Nein'),
        pages=[
            'Hier kannst du {Color:1}speichern{Color:11} und das\nSpiel beenden. Beim nächsten Start\nsteht ein leuchtendes Symbol neben\ndem Namen deiner Datei.',
            'Öffnest du die Datei wieder,\nsetzt du dein Abenteuer hier fort:\nam selben {Color:1}Ort{Color:11}, zur selben {Color:1}Zeit{Color:11}\nund mit derselben Ausrüstung.',
            '{Color:1}Achtung!{Color:11} Wenn du danach das Spiel\nbeendest, ohne an einer Statue\nzu speichern, geht dieser\nZwischenspeicherstand verloren.',
            'Dann beginnst du am Ersten Tag\nmit dem Spielstand, den du zuletzt\nmit der Hymne der Zeit\ngespeichert hast.',
            'Fortschritt {Color:1}speichern{Color:11} und\ndas Spiel {Color:1}beenden{Color:11}?'],
        returned=['Träger des heiligen Schwertes...\nDu bist an den vereinbarten Ort\nzurückgekehrt.',
                  'Willst du dein Abenteuer erneut\n{Color:1}unterbrechen{Color:11}, so sprich mit mir,\nder Statue, die du als Zeichen\nunserer Begegnung markiert hast.'],
        questions=['Zum Abend des Ersten Tages', 'Zum Morgen des Zweiten Tages',
                   'Zum Abend des Zweiten Tages', 'Zum Morgen des Letzten Tages',
                   'Zum Abend des Letzten Tages']),
    'italian': dict(
        choices=('Sì', 'No'),
        pages=[
            'Qui puoi {Color:1}salvare{Color:11} e {Color:1}uscire{Color:11} dal\ngioco. Quando sceglierai il file,\nvedrai un simbolo luminoso\naccanto al suo nome.',
            'Quando riaprirai il file,\nriprenderai da questo {Color:1}luogo{Color:11},\nin questo {Color:1}momento{Color:11} e nelle\nstesse condizioni.',
            '{Color:1}Attenzione!{Color:11} Se dopo aver ripreso\nesci senza salvare a una statua,\nperderai i progressi registrati\nin questo salvataggio temporaneo.',
            'Ripartirai dal primo giorno,\nnelle condizioni in cui eri\nquando hai salvato per l\'ultima\nvolta con la canzone del tempo.',
            'Vuoi {Color:1}salvare{Color:11} i tuoi progressi\ne {Color:1}uscire{Color:11} dal gioco?'],
        returned=['Tu che impugni la spada sacra...\nSei tornato nel luogo stabilito.',
                  'Se vuoi {Color:1}interrompere{Color:11} di nuovo\nil tuo viaggio, parla con me,\nla statua che hai segnato in\nricordo del nostro incontro.'],
        questions=['Al tramonto del primo giorno', "All'alba del secondo giorno",
                   'Al tramonto del secondo giorno', "All'alba dell'ultimo giorno",
                   "Al tramonto dell'ultimo giorno"]),
}


def classic_messages(locale):
    if locale in CLASSIC:
        spec = CLASSIC[locale]
        returned = spec['returned']
        questions = [text.markup('{Color:1}' + dest + '{Color:11}\n' +
                                 ('vorspulen?' if locale == 'german' else 'Vuoi avanzare fin qui?'))
                     for dest in spec['questions']]
    else:
        spec = classic.SPEC['usf' if locale == 'french' else 'uss']
        returned = spec['return']
        questions = []
        for dest in spec['destinations']:
            lead = "Passer à l'" if locale == 'french' and dest.startswith('aube') else spec['lead']
            questions.append([lead, (1,), (58, 1), dest, (58, 11), '?'])
    yes, no = spec['choices']
    returning = [(0x27,)] + text.markup(returned[0]) + [(0x28,), (0x31, 1), (2,), (0x27,)]
    returning += text.markup(returned[1]) + [(0x28,), (0x31, 0), (0,)]
    choices = [(1,), (58, 2), (47, 2), yes, (1,), no, (0,)]
    return [encode(classic.tokens(spec)), encode(returning)], [encode(q + choices) for q in questions]


def bindings(raw, mode):
    if not mode:
        return raw
    tokens = decode(raw)
    mapped = []
    for token in tokens:
        if not isinstance(token, str):
            mapped.append(token)
            continue
        names = {}
        if mode & 1:
            names.update(START='SELECT', SELECT='START')
        if mode & 2:
            names.update(ZL='L', ZR='R')
        # Native pictograms already follow the swapped shoulder atlas.
        for word in re.split(r"(\b(?:SELECT|START|ZL|ZR|R|L)\b(?!'))", token):
            if mode & 2 and word in ('L', 'R'):
                mapped.append((0x25, text.ICONS[word]))
            elif word:
                mapped.append(names.get(word, word))
    return encode(mapped)


def prepare(data, name):
    if name == 'jpj':
        locale, language = 'japanese', 1
        native = japanese_dialogue.messages(data)
    else:
        locale, language = LOCALES[name]
        native = text.messages(data, language)
    rows = {struct.unpack_from('<H', data, at)[0]: at for at in range(16, 16 + 20*len(native), 20)}
    result = bytearray(data)
    directory = []

    def add(mid, variants):
        # A variant is (metadata, flags, bytes). Identical texts share storage,
        # including vanilla, which always retains its original offset.
        at = rows[mid]
        meta, flags, offset, size = struct.unpack_from('<IIII', data, at+4)
        locations = {native[mid]: offset}
        records = []
        for metadata, attributes, raw in variants:
            if raw not in locations:
                locations[raw] = len(result)
                result.extend(raw)
            records.append((metadata, attributes, locations[raw], len(raw)))
        assert records[0] == (meta, flags, offset, size)
        result.extend(bytes(-len(result) % 4))
        directory.append((mid, at, len(result), len(records)))
        for record in records:
            result.extend(struct.pack('<4I', *record))

    if language == 1:
        japanese_dialogue.ending_credit(result, native, rows)
        japanese_dialogue.variants(data, native, rows, add)
    else:
        european_variants(data, native, rows, add, locale, language)
    start = len(result)
    assert len({row[0] for row in directory}) == len(directory)
    for record in sorted(directory):
        result.extend(struct.pack('<4I', *record))
    result.extend(struct.pack('<4I', start, len(directory), language, 0x314c4150))  # PAL1
    return bytes(result)


def european_variants(data, native, rows, add, locale, language):
    spec = json.loads((text.SPEC.parent/f'single-screen-{locale}.json').read_text(encoding='utf-8'))
    spec['language'] = language
    for edit in spec['edits']:
        if locale == 'french' and edit['id'] == '2056':
            edit['text'] = "Pour reprendre votre dernière\n{Align}sauvegarde, quittez le jeu.\n{Align}Relancez-le et chargez\n{Align}votre fichier."
        if locale == 'spanish':
            edit['start'] = edit['start'].replace('Una vez que hayas', 'Una vez hayas')
            for field in ('text', 'stick_click_text'):
                if field in edit:
                    edit[field] = edit[field].replace('Oprime', 'Pulsa').replace('oprime', 'pulsa')
    controls = [{r[0]: r[3] for r in text.compile_messages(data, spec, click, expanded=True)}
                for click in (False, True)]
    for mid in sorted(set(controls[0]) | {0x50, 0x737, 0x1796}):
        metadata, flags = struct.unpack_from('<II', data, rows[mid]+4)
        variants = [(metadata, flags, bindings(raw, mode))
                    for raw in [native[mid]] + [group.get(mid, native[mid]) for group in controls]
                    for mode in range(4)]
        add(mid, variants)
    owl, song = classic_messages(locale)
    for mid, texts in ((0xc01, owl), (0x1b8a, song)):
        meta, flags = struct.unpack_from('<II', data, rows[mid]+4)
        assert (47, 2) in decode(native[mid])
        add(mid, [(meta, flags - int(mid == 0xc01 and i == 1), raw)
                  for i, raw in enumerate([native[mid]] + texts)])

    price_spec = json.loads((text.SPEC.parent/'double-prices.json').read_text(encoding='utf-8'))
    bets = {'french': ('Combien veux-tu ', 'parier', 'Coût : {factor} fois la ', 'mise'),
            'spanish': ('¿Cuánto ', 'apostarás', 'El coste es {factor} veces tu ', 'apuesta'),
            'german': ('Wie viel möchtest du ', 'wetten', 'Kosten: {factor} × dein ', 'Einsatz'),
            'italian': ('Qual è la tua ', 'puntata', 'Costo: {factor} volte la ', 'puntata')}
    a, b, c, d = bets[locale]
    question = ' ?' if locale == 'french' else '?'
    adjustments = {'rewrites': {'3528': {a:c, b:d, question:'.'}}}
    if locale == 'german':
        adjustments['rewrites']['0a2a'] = {'zwansch (20)': '{cost}'}
    twice, thrice = [compile_localized(data, price_spec, language, factor, adjustments, expanded=True)
                     for factor in (2, 3)]
    for (mid, raw, two, meta, m2), (other, _, three, _, m3) in zip(twice, thrice):
        assert mid == other
        flags = struct.unpack_from('<I', data, rows[mid]+8)[0]
        add(mid, [(meta, flags, raw), (m2, flags, two), (m3, flags, three)])
