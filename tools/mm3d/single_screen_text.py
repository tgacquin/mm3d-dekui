#!/usr/bin/env python3
"""Compile reviewed English wording into guarded in-memory replacements.
Reads the user's GMSG; never changes game assets. Control operands are aligned
relative to the message, as in the game's byte-text reader.
"""
import argparse, json, re, struct
from pathlib import Path
ROOT = Path(__file__).resolve().parents[2]
SPEC = ROOT / 'resources/mm3d/text/single-screen.json'
# Commands present in the reviewed messages. Unknown commands fail closed.
ARGS = {0:0, 1:0, 2:0, 0x25:1, 0x27:0, 0x28:0, 0x29:1,
        0x2b:1, 0x31:1, 0x32:2, 0x38:0, 0x3a:1}
# The game's message-to-frame table maps ZL/ZR operands 52/53 to pictogram frames 45/46.
ICONS = {'A':1, 'B':2, 'X':3, 'Y':4, 'L':5, 'R':6, 'ZL':52, 'ZR':53, 'Dpad':0x0a,
         'Right':0x0c, 'Down':0x0d, 'Stick':0x11}

def decode(raw):
    result=[];i=0
    while i<len(raw):
        if raw[i]!=127:
            start=i
            while i<len(raw) and raw[i]!=127:i+=1
            result.append(raw[start:i].decode('utf-8'));continue
        i+=1
        if i&1:
            if raw[i]!=0:raise ValueError('Bad control alignment')
            i+=1
        command=struct.unpack_from('<H',raw,i)[0];i+=2
        if command not in ARGS:raise ValueError(f'Unsupported command {command:x}')
        n=ARGS[command];values=struct.unpack_from('<'+'H'*n,raw,i);i+=2*n
        result.append((command,*values))
        if command==0:
            if any(raw[i:]):raise ValueError('Data beyond terminator')
            break
    if not result or result[-1]!=(0,):raise ValueError('Missing end command')
    return result

def encode(tokens):
    result=bytearray()
    for token in tokens:
        if isinstance(token,str):result.extend(token.encode('utf-8'));continue
        result.append(127)
        if len(result)&1:result.append(0)
        result.extend(struct.pack('<'+'H'*len(token),*token))
    return bytes(result)

def markup(text):
    tokens=[]
    for part in re.split(r'(\{[^}]+\}|\n)',text):
        if not part:continue
        if part=='\n':tokens.append((1,))
        elif part == '{Align}':tokens.append((0x38,))
        elif part.startswith('{Color:'):tokens.append((0x3a,int(part[7:-1])))
        elif part.startswith('{'):tokens.append((0x25,ICONS[part[1:-1]]))
        else:tokens.append(part)
    return tokens

def messages(data, language=2):
    if data[:8]!=b'GMSG\x01\0\0\0':raise ValueError('Unsupported GMSG')
    count,languages=struct.unpack_from('<II',data,8)
    if languages!=language or count>20000:raise ValueError('Unexpected GMSG language')
    result={}
    for i in range(count):
        at=16+20*i;mid=struct.unpack_from('<H',data,at)[0];offset,size=struct.unpack_from('<II',data,at+12)
        if offset<16+20*count or offset+size>len(data) or offset&1 or mid in result:raise ValueError('Invalid entry')
        result[mid]=data[offset:offset+size]
    return result

def fnv(data):
    value=0xcbf29ce484222325
    for b in data:value=((value^b)*0x100000001b3)&0xffffffffffffffff
    return value

def compile_messages(data,spec,stick_click=False, *, expanded=False):
    originals=messages(data,spec.get('language',2) if isinstance(spec.get('language',2),int) else 2);edited={}
    for edit in spec['edits']:
        mid=int(edit['id'],16);tokens=edited.setdefault(mid,decode(originals[mid]))
        matches=[i for i,t in enumerate(tokens) if isinstance(t,str) and edit['start'] in t]
        occurrence=edit.get('occurrence',0)
        if len(matches)<=occurrence:raise ValueError(f'Missing text: {edit}')
        start=matches[occurrence];prefix=tokens[start].split(edit['start'],1)[0]
        end=start+1
        while end<len(tokens) and not (isinstance(tokens[end],tuple) and tokens[end][0] in (0,2,0x29,0x2b,0x31)):end+=1
        tokens[start:end]=([prefix] if prefix else [])+markup(edit.get('stick_click_text',edit['text']) if stick_click else edit['text'])
    result=[]
    for mid,tokens in sorted(edited.items()):
        raw=originals[mid];out=encode(tokens)
        if not expanded and len(out)>len(raw):raise ValueError(f'{mid:04x}: replacement exceeds original allocation')
        # Dialogue flow, item fanfare/delay and page boundaries must stay native.
        flow=lambda ts:[t for t in ts if isinstance(t,tuple) and t[0] not in (1,0x25,0x3a)]
        if flow(tokens)!=flow(decode(raw)):raise ValueError(f'{mid:04x}: dialogue flow changed')
        if decode(out)!=tokens:raise ValueError('Control round trip failed')
        result.append((mid,len(raw),fnv(raw),out,tokens,raw))
    return result

def stick_rows(data,spec):
    ids={int(edit['id'],16) for edit in spec['edits'] if 'stick_click_text' in edit}
    return [row for row in compile_messages(data,spec,True) if row[0] in ids]

def variant_header(rows,name):
    generated=header(rows)
    return 'namespace MM3D::SingleScreenText {\n'+generated[generated.index('inline constexpr'):].replace(' Replacements',' '+name)

def header(rows):
    lines=['// SPDX-License-Identifier: GPL-2.0-or-later', '// Generated by tools/mm3d/single_screen_text.py. Do not edit.', '#pragma once', '#include <array>', '#include <cstdint>', '#include <string_view>', 'namespace MM3D::SingleScreenText {', 'struct Replacement {std::uint16_t id;std::uint32_t size;std::uint64_t hash;std::string_view text;std::string_view original;std::uint64_t edited_hash;};', f'inline constexpr std::array<Replacement,{len(rows)}> Replacements{{{{']
    for mid,size,h,data,_,original in rows:
        literal=''.join('\\%03o'%b for b in data)
        old=''.join('\\%03o'%b for b in original)
        edited_hash=fnv(data+bytes(size-len(data)))
        lines.append(f'    {{0x{mid:04x},{size},0x{h:016x}ULL,{{"{literal}",{len(data)}}},{{"{old}",{size}}},0x{edited_hash:016x}ULL}},')
    return '\n'.join(lines+['}};', '}',''])

def european_overrides(data):
    spec = json.loads(SPEC.read_text())
    edits = [dict(edit) for edit in spec['edits'] if edit['id'] in ('026b', '0e9b')]
    for edit in edits:
        if edit['id'] == '0e9b':
            edit['start'] = 'Your progress has been saved.'
    local = {'language': 16, 'edits': edits}
    return ('// SPDX-License-Identifier: GPL-2.0-or-later\n'
            '// Generated by tools/mm3d/single_screen_text.py --europe-overrides.\n'
            '#pragma once\n#include "mm3d/single_screen_text_data.h"\n'
            + variant_header(compile_messages(data, local), 'EuropeanEnglishOverrides')
            + variant_header(stick_rows(data, local), 'EuropeanEnglishStickOverrides'))

if __name__=='__main__':
    p=argparse.ArgumentParser();p.add_argument('gmsg',type=Path);p.add_argument('--header',type=Path);p.add_argument('--review',type=Path);p.add_argument('--europe-overrides',type=Path);a=p.parse_args()
    if a.europe_overrides:
        a.europe_overrides.write_text(european_overrides(a.gmsg.read_bytes()))
        raise SystemExit(0)
    rows=compile_messages(a.gmsg.read_bytes(),json.loads(SPEC.read_text()))
    if a.header:a.header.write_text(header(rows)+variant_header(stick_rows(a.gmsg.read_bytes(),json.loads(SPEC.read_text())),'StickReplacements'))
    if a.review:
        def show(tokens):
            return ''.join(t if isinstance(t,str) else '\n' if t[0]==1 else '\n\n' if t[0]==2 else '{'+next((k for k,v in ICONS.items() if v==t[1]),str(t[1]))+'}' if t[0]==0x25 else '' for t in tokens)
        a.review.write_text('\n\n'.join(f'{mid:04x} ({len(data)}/{size} bytes)\n{show(tokens)}' for mid,size,_,data,tokens,_ in rows)+'\n')
    print(f'Compiled {len(rows)} guarded replacements')
