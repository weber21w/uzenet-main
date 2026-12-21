"""Pack UI byte pairs, keeping hot/startup text in flash and dialogue in SPI."""
import ast
from collections import Counter
from pathlib import Path
import re
import struct
from build import ROOT,BUILD


def pack():
    matches=re.findall(r'\b(TEXT|SPI_TEXT)\((\w+),\s*("(?:\\.|[^"\\])*")\)',(ROOT/'game/texts.def').read_text())
    names=[name for _,name,_ in matches];raw=[ast.literal_eval(literal).encode('ascii') for _,_,literal in matches]
    assert len(names)==len(set(names)) and all(0 not in s and max(map(len,s.split(b'\n')))<=32 for s in raw)
    streams=[list(s) for s in raw];pairs=[];depth=[0]*128
    while len(pairs)<128:
        counts=Counter(pair for s in streams for pair in zip(s,s[1:]))
        options=[(n,pair) for pair,n in counts.items() if n>3 and max(depth[c] for c in pair)<7]
        if not options:break
        _,pair=max(options,key=lambda item:(item[0],item[1]))
        token=128+len(pairs);pairs.append(pair);depth.append(1+max(depth[c] for c in pair))
        for n,s in enumerate(streams):
            out=[];i=0
            while i<len(s):
                if i+1<len(s) and (s[i],s[i+1])==pair:out.append(token);i+=2
                else:out.append(s[i]);i+=1
            streams[n]=out
    payload=bytearray();resident=bytearray();offsets=[]
    # Dialogue is drawn only after the CRC-checked gameplay bank is ready.
    # Startup, asset errors, title choices and per-frame HUD labels stay local.
    dialogue={name for storage,name,_ in matches if storage=='SPI_TEXT'}
    assert not dialogue&{'ASSET_LOAD_ERROR','A_RETRY_START_TITLE','MUSIC_LOAD_ERROR','SOLO','UZENET'}

    def expand(c):return bytes([c]) if c<128 else expand(pairs[c-128][0])+expand(pairs[c-128][1])
    for name,s,original in zip(names,streams,raw):
        assert b''.join(expand(c) for c in s)==original
        target=resident if name in dialogue else payload
        offsets.append(len(target)|(0x8000 if name in dialogue else 0))
        target.extend(s);target.append(0)
    assert len(payload)<0x8000 and len(resident)<0x8000

    header='#ifndef GAW_UI_TEXT_H\n#define GAW_UI_TEXT_H\n'
    header+='static const uint8_t ui_pairs[][2] PROGMEM={'+','.join('{'+f'{a},{b}'+'}' for a,b in pairs)+'};\n'
    header+='static const char ui_text_data[] PROGMEM={'+','.join(map(str,payload))+'};\n'
    header+='#define UI_SPI_FLAG 32768u\n'
    header+='\n'.join(f'#define UI_{name} {offset}u' for name,offset in zip(names,offsets))+'\n#endif\n'
    (BUILD/'ui_text.h').write_text(header,encoding='ascii')
    reference=bytearray(b'GAWUI2\0\0'+struct.pack('<H',len(raw)))
    font=(ROOT.parents[1]/'gfx/fonts/8x8/font-8x8.inc').read_text()
    font=bytes(int(v,16) for v in re.findall(r'0x([0-9a-f]+)',font))
    reference.extend(font[:4096])
    for offset,original in zip(offsets,raw):reference.extend(struct.pack('<HH',offset,len(original)));reference.extend(original)
    (BUILD/'ui_text_reference.bin').write_bytes(reference)
    after=len(payload)+len(pairs)*2
    print(f'UI text: {len(raw)} strings, {after} flash / {len(resident)} SPI bytes; {len(pairs)} pairs, depth {max(depth)}')
    return resident


if __name__=='__main__':pack()
