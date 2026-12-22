"""Small fallback recipes from the retained 7800 sound programs.

Tone/noise approximation, not TIA emulation. The game's existing sound lifetime
and cursor remain authoritative, independent of which audio backend is present.
"""
import re
from pathlib import Path
from joust_audio_codegen import asm_audio_table
ROOT=Path(__file__).resolve().parents[1]

def recipes():
    labels={};data=[]
    for line in (ROOT/'assets/disassembly.txt').read_text().splitlines():
        if m:=re.fullmatch(r'([A-Za-z_]\w*):?',line.strip()):labels[m[1]]=len(data)
        if m:=re.match(r'\s*\.byte\s+\$([0-9a-fA-F]{2})\b',line):data.append(int(m[1],16))
    tables={}
    for name,offset in labels.items():
        if m:=re.fullmatch(r'SFX_([0-9A-F]{2})_\w+(AUDF|AUDV|AUDC)',name):tables[int(m[1],16),m[2]]=offset
    source=(ROOT/'src/platform_stub.c').read_text()
    counts=[int(v,16) for v in re.findall(r'0x([0-9a-fA-F]+)u',re.search(r'SFXStepCountLUT\[SFX_COUNT\].*?\{(.*?)\}',source,re.S)[1])]
    assert len(counts)==19 and len(tables)==57
    result=[]
    for sound,count in enumerate(counts):
        active=sound;p=v=c=-1;ended=False;rows=[]
        for step in range(count):
            if ended:rows.append((0,0));continue
            p+=1;freq=data[tables[active,'AUDF']+p]
            if freq==255:ended=True;rows.append((0,0));continue
            if freq in (253,254):
                if freq==253:active=data[tables[active,'AUDF']+p+1]
                p=0;v=c=-1;freq=data[tables[active,'AUDF']]
            if not freq&128 and freq&64:rows.append((0,0));continue
            if freq&128:p+=1  # Original per-note delay; lifetime remains game-owned.
            v+=1;volume=data[tables[active,'AUDV']+v]
            if volume&128:v-=1
            c+=1;control=data[tables[active,'AUDC']+c]
            if control&128:c-=1
            control&=15;volume&=15;freq&=31
            divisor=3 if control in (12,13,15) else 31 if control==6 else 93 if control==14 else 1
            increment=max(1,min(127,round(265/((freq+1)*divisor))))
            noise=control in (1,2,3,7,8,9,10,11,15)
            rows.append((increment,(volume*3 if control else 0)|(128 if noise else 0)))
        result.append(rows)
    return result

def generate(directory):
    rows=recipes();payload=[];offsets=[]
    for row in rows:offsets.append(len(payload));payload.extend(v for pair in row for v in pair)
    text='#include <avr/pgmspace.h>\n#ifndef JOUST_AUDIO_TABLE\n#define JOUST_AUDIO_TABLE static\n#endif\n'
    text+='JOUST_AUDIO_TABLE const uint16_t JoustSynthOffsets[19] PROGMEM={'+','.join(map(str,offsets))+'};\n'
    text+='JOUST_AUDIO_TABLE const uint8_t JoustSynthLengths[19] PROGMEM={'+','.join(str(len(row)) for row in rows)+'};\n'
    text+='JOUST_AUDIO_TABLE const uint8_t JoustSynthRecipes[] PROGMEM={'+','.join(map(str,payload))+'};\n'
    (Path(directory)/'joust_synth_pack.h').write_text(text)
    (Path(directory)/'joust_synth_pack_avr.inc').write_text(
        asm_audio_table('JoustSynthOffsets',offsets,'.word')
        + asm_audio_table('JoustSynthLengths',[len(row) for row in rows])
        + asm_audio_table('JoustSynthRecipes',payload))

if __name__=='__main__':
    rows=recipes();print('recipes',len(rows),'steps',sum(map(len,rows)),'bytes',sum(map(len,rows))*2+57)
