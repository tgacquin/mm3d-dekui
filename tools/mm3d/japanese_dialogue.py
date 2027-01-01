"""UTF-16 variants for the verified Japanese cartridge, preserving native page controls."""
import hashlib
import json
import re
import struct

import classic_localized_text
from localized_prices import CAPPED
import single_screen_text as text

ORIGINAL = '462443902d16e69445ed9d3996815472f5033a772400d2eac648377f81922a48'
CLASSIC = dict(choices=('はい', 'いいえ'), pages=[
    '{Color:1}セーブ{Color:11}して ゲームを終えます。\n次に始めるとき ファイル名の横に\n光る印がつきます。',
    'そのファイルを開くと\n同じ場所、同じ時刻、同じ装備で\n冒険を再開できます。',
    '{Color:1}注意！{Color:11} 再開したあと 石像で\nセーブせずにゲームを終えると\nこの中断データは消えます。',
    'その場合 時の歌で最後に\nセーブしたときの状態で\n最初の日から始まります。',
    '{Color:1}セーブ{Color:11}して ゲームを終えますか？'])
TIMES = ('最初の日の夜', '次の日の朝', '次の日の夜', '最期の日の朝', '最期の日の夜')


def messages(data):
    if hashlib.sha256(data).hexdigest() != ORIGINAL:
        raise ValueError('Unexpected Japanese message archive')
    # 62 unused Japanese rows legitimately have offset = length = 0.
    result = {}
    for i in range(struct.unpack_from('<I', data, 8)[0]):
        mid, offset, size = struct.unpack_from('<H10xII', data, 16+i*20)
        result[mid] = data[offset:offset+size]
    return result


def render(tokens):
    return ''.join(t if isinstance(t, str) else '\x7f'+''.join(map(chr,t)) for t in tokens)


def controls(mid, source, layout, mode):
    start = 'セレクトボタン' if mode & 1 else 'スタートボタン'
    source = source.replace('スタートボタン', start)
    if not layout:
        return source
    select = 'スタート' if mode & 1 else 'セレクト'
    camera = '右の{Stick}を押して' if layout == 2 else '{ZL}で'
    menu = select+'でメニューを開き\n{L}・{R}で'
    pages = source.split('\x7f\x02')

    def change(page, value, prefix='', suffix='\x7f1'):
        old = pages[page]
        left = old.index(prefix)+len(prefix) if prefix else 0
        right = old.rindex(suffix)
        pages[page] = old[:left]+render(text.markup(value))+old[right:]

    delay = '\x7f)\n'
    if mid == 0x3e:
        change(0, menu+'マップを選ぼう。', delay)
        change(1, '{Dpad}でカーソルを動かし\nフロアを選ぼう。{B}でもどる。')
    elif mid == 0x43:
        change(0, camera+'かまえ、\n{A}で写す。', delay)
    elif mid == 0x4c:
        change(1, '{Right}でかまえ\n{A}・{X}・{Y}・{L}・{R}で演奏。\n{B}でやめる。')
    elif mid == 0x170d:
        change(0, camera+'かまえる\n{A}で写す。保存は１枚だけ', '\x7f\x01', '\x7f,')
    elif mid == 0x78:
        change(2, menu+'お面を選ぼう。')
        change(3, '{Down}でかぶる。\nもう一度押すとはずせます。')
    elif mid == 0xff:
        change(0, 'アイテムを選んで{A}で決定。\n{B}でやめる。', suffix='\x7f+')
    elif mid == 0x26b:
        change(1, menu+'アイテムを選ぶのよ。')
        change(2, '{Stick}でアイテムを選んで\n{X}か{Y}でセット。')
        change(3, 'Ⅰは{ZL}、Ⅱは{ZR}でセット。' if layout == 2 else
               'ⅠとⅡにセットするには\n{ZR}を押しながら{X}か{Y}よ。')
        change(4, '同じ操作で使えるわ。簡単でしょ？')
    elif mid == 0x270:
        change(1, menu+'コレクトを選ぶと\n持ち物を確認できるわ。')
    elif mid == 0x33f:
        change(4, '{Color:1}じけんメモ{Color:11}でじけんを選ぶと\nくわしい内容を確認できる。')
    elif mid == 0x9e3:
        change(0, '写し絵の箱は'+camera+'\nかまえ、{A}で撮ります。', '\x7f\x01', '\x7f)')
    elif mid == 0xe9b:
        change(0, 'セーブしました。')
    elif mid == 0x1bae:
        change(0, '持っているルピーと一部の\nアイテムは{Color:1}なくなります{Color:11}。', '\x7f\x01')
    elif mid == 0x1d18:
        change(1, '右下のミニマップは\n'+('左の{Stick}を押すと' if layout == 2 else
               '{ZR}と'+select+'で')+'\n表示を切りかえられるよ。')
        change(2, menu+'マップを選ぶゾナ。')
    elif mid == 0x2056:
        change(0, '前のセーブから始めたい時は\nゲームを終了して再起動し\nファイルを選んでください。')
    elif mid == 0x575b:
        change(0, '名前を入力してください', suffix='\x7f\0')
    return '\x7f\x02'.join(pages)


def price(mid, source, meta, factor, spec):
    key = f'{mid:04x}'

    def scale(n):
        return min(n*factor, 500) if mid in CAPPED and n <= 500 else n*factor

    def amount(match):
        n = int(match[0])
        if key in spec['special_literals']:
            n = {90: 100-10*factor, 10: 10*factor}.get(n, n)
        else:
            n = scale(n)
        return ''.join(chr(ord('０')+int(c)) for c in str(n))

    if key in spec['metadata_ids']:
        for bit in (0, 10, 20):
            n = (meta >> bit) & 1023
            if n == 1023:
                continue
            if scale(n) >= 1023:
                raise ValueError('Japanese price exceeds metadata capacity')
            meta = (meta & ~(1023 << bit)) | (scale(n) << bit)
    if mid == 0x3528:
        source = source[:4]+'料金はかけ金の'+('２' if factor == 2 else '３')+'倍です。'+source[source.index('\x7f\x01'):]
    else:
        source = re.sub('[０-９]+(?=ルピー)', amount, source)
        # Map offers use manual full-width spaces before their price column.
        if 0x1d11 <= mid <= 0x1d16:
            source = source.replace('　'*6, '　'*5)
    return source, meta


def ending_credit(result, native, rows):
    # The Japanese credit uses seven blank three-line blocks after the producer.
    entry = native[0x562f].decode('utf-16le')
    pages = entry.split('\x7f\x02')
    blank = '\x7f:\x0b\x7f\x01\x7f\x01'
    if 'Satoru Iwata' not in pages[0] or pages[1:-1] != [blank]*6 or pages[-1] != blank+'\x7f\0':
        raise ValueError('Unexpected Japanese ending credit')
    pages[4] = blank[:-2] + 'DekUIで遊んでくれてありがとう！' + blank[-2:]
    payload = '\x7f\x02'.join(pages).encode('utf-16le')
    struct.pack_into('<II', result, rows[0x562f]+12, len(result), len(payload))
    result.extend(payload)
    result.extend(bytes(-len(result) % 4))


def variants(data, native, rows, add):
    spec = json.loads((text.SPEC.parent/'double-prices.json').read_text(encoding='utf-8'))
    ids = {int(k,16) for field in ('literal_ids','metadata_ids','special_literals') for k in spec[field]}
    prompts = {0x3e,0x43,0x4c,0x50,0x78,0xff,0x26b,0x270,0x33f,0x737,0x9e3,0xe9b,
               0x170d,0x1796,0x1bae,0x1d18,0x2056,0x575b}
    for mid in sorted(ids | prompts | {0xc01,0x1b8a}):
        meta, flags = struct.unpack_from('<II', data, rows[mid]+4)
        source = native[mid].decode('utf-16le')
        records = [(meta,flags,native[mid])]
        if mid in ids:
            for factor in (2,3):
                value, updated = price(mid,source,meta,factor,spec)
                records.append((updated,flags,value.encode('utf-16le')))
        elif mid in prompts:
            for i in range(1,12):
                value = controls(mid,source,i//4,i%4)
                records.append((meta,flags,value.encode('utf-16le')))
        elif mid == 0xc01:
            owl = render(classic_localized_text.tokens(CLASSIC))
            resume = render([(39,), '聖なる剣を持つ者よ…', (1,), '約束の場所へよくもどった。',
                             (40,), (49,1), (2,), (39,), 'また冒険を中断したい時は', (1,),
                             'この石像に話しかけるがよい。', (40,), (49,0), (0,)])
            records.extend([(meta,flags-1,owl.encode('utf-16le')), (meta,flags,resume.encode('utf-16le'))])
        else:
            # Japanese has three rows. The original choice block uses the last two.
            choices = source[source.index('\x7f\x01'):]
            for dest in TIMES:
                value = render(text.markup('{Color:1}'+dest+'{Color:11}まで時を進めますか？'))
                records.append((meta,flags,(value+choices).encode('utf-16le')))
        add(mid, records)
