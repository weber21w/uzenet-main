#!/usr/bin/env python3
"""Encode FLAC music and WAV effects for the hybrid scanline mixer ABI."""
from pathlib import Path
import hashlib
import json
import math
import re
import subprocess
import wave
from adpcm_codec import encode_adpcm4_fast16, decode_adpcm4_fast16, encode_precedent, decode_precedent

ROOT = Path(__file__).resolve().parents[1]
RATE = 15720  # 262 lines per 60-Hz field, vertical sync included.
BASE = 0x10000
MUSIC_BASE = 0x20000
META_ADDR = 0xfd00
TRACK_COUNT=5

def limited_encode(raw, bits, peak):
    enc, dec = ((encode_adpcm4_fast16, decode_adpcm4_fast16) if bits == 4 else
                (lambda b: encode_precedent(b, 2), lambda b,n: decode_precedent(b, 2, n)))
    source_peak=max(abs(v-128) for v in raw) or 1
    for ceiling in range(peak, 0, -1):
        pcm=bytes(max(0,min(255,128+round((v-128)*min(1,ceiling/source_peak)))) for v in raw)
        packed=enc(pcm);decoded=dec(packed,len(pcm))
        if max(abs(v-128) for v in decoded)<=peak and all(abs(a-b)<128 for a,b in zip(decoded,decoded[1:])):
            return packed,decoded
    raise ValueError('Unable to encode audio without wrapping/clipping')

def procedural_sfx():
    """Bake the existing tiny patches; retain their waves, pitch and envelopes."""
    source=(ROOT/'DoomSounds.c').read_text()
    from build_flash_bundle import UZEBOX_ROOT
    waves=[(UZEBOX_ROOT/f'kernel/waves/sample-{i}.raw').read_bytes() for i in range(10)]
    effects=[]
    for name,body in re.findall(r'static const char (sfx_\w+)\[\] PROGMEM=\{(.*?)\};',source,re.S):
        body=re.sub(r'/\*.*?\*/','',body,flags=re.S)
        tokens=[s.strip() for s in body.split(',') if s.strip()]
        events={};tick=0;pos=0
        while pos<len(tokens):
            tick+=int(tokens[pos],0);cmd=tokens[pos+1];pos+=2
            if cmd=='PATCH_END':break
            value=int(tokens[pos],0);pos+=1
            events.setdefault(tick,[]).append((cmd,value))
        pcm=bytearray();wav=0;env=0;speed=0;note=80;phase=0.0;cut=False
        for frame in range(tick+2):
            for cmd,val in events.get(frame,[]):
                if cmd=='PC_WAVE':wav=val
                elif cmd=='PC_ENV_SPEED':speed=val
                elif cmd=='PC_ENV_VOL':env=val
                elif cmd=='PC_PITCH':note=val
                elif cmd=='PC_NOTE_CUT':cut=True
                else:raise ValueError(cmd)
            for _ in range(262):
                v=waves[wav][int(phase)&255];signed=v if v<128 else v-256
                pcm.append(128 if cut else max(0,min(255,128+round(signed*env/255))))
                phase+=256*440*2**((note-69)/12)/RATE
            env=max(0,min(255,env+speed))
        pcm.extend(b'\x80'*(-len(pcm)%8))
        effects.append((name,limited_encode(bytes(pcm),2,40)))
    if len(effects)!=13:raise ValueError('Gameplay SFX table changed')
    return effects

def pcm_file(path):
    raw=subprocess.check_output(['ffmpeg','-v','error','-i',str(path),'-vn','-ar',str(RATE),'-ac','1','-f','u8','pipe:1'])
    if not raw:raise ValueError(f'Empty audio: {path}')
    return raw+raw[-1:]*(-len(raw)%8)

def wav_preview(path,raw):
    with wave.open(str(path),'wb') as w:
        w.setnchannels(1);w.setsampwidth(1);w.setframerate(RATE);w.writeframes(raw)

def encode_track(path,out):
    key=hashlib.sha256(path.read_bytes()+Path(__file__).read_bytes()).hexdigest()
    info=out/(path.stem+'.json');packed_path=out/(path.stem+'.ad4')
    if info.exists() and packed_path.exists():
        m=json.loads(info.read_text())
        if m.get('source_key')==key and hashlib.sha256(packed_path.read_bytes()).hexdigest()==m['sha256']:
            return packed_path.read_bytes(),m
    raw=pcm_file(path);cuts=[0]
    while len(raw)-cuts[-1]>26*RATE:
        mid=cuts[-1]+25*RATE
        candidates=range((mid-RATE//2+7)&~7,min(len(raw)-8,(mid+RATE//2)&~7),8)
        cuts.append(min(candidates,key=lambda i:sum(abs(v-128) for v in raw[i-16:i+16])))
    cuts.append(len(raw));image=bytearray();segments=[];preview=bytearray()
    for a,b in zip(cuts,cuts[1:]):
        packed,decoded=limited_encode(raw[a:b],4,64)
        quads=len(packed)//4
        if not 1<=quads<=65535:raise ValueError('Music quad counter overflow')
        segments.append(dict(offset=len(image),quads=quads,samples=len(decoded),first=list(packed[:4])))
        image.extend(packed);preview.extend(decoded)
    if not 1<=len(segments)<=50:raise ValueError('Music descriptor sector overflow')
    descriptor=bytearray(b'DMT2'+bytes([len(segments),0,0,0]))
    import struct
    for s in segments:descriptor.extend(struct.pack('<IH4B',s['offset'],s['quads'],*s['first']))
    descriptor.extend(b'\0'*(512-len(descriptor)))
    image.extend(b'\0'*(-len(image)%512));image=bytes(descriptor+image)
    if MUSIC_BASE+len(image)-512>4*1024*1024:raise ValueError('Selected track exceeds 4 MiB RAM')
    m=dict(name=path.stem.upper(),source_key=key,segments=segments,bytes=len(image),
           seconds=len(preview)/RATE,sha256=hashlib.sha256(image).hexdigest())
    packed_path.write_bytes(image);info.write_text(json.dumps(m,indent=2)+'\n')
    wav_preview(out/(path.stem+'_adpcm_preview.wav'),preview)
    print(f"Encoded {path.name}: {m['seconds']:.2f}s, {len(segments)} segments",flush=True)
    return image,m

def build(start_sector):
    out=ROOT/'audio/generated';out.mkdir(parents=True,exist_ok=True)
    fallback=procedural_sfx()
    names=['ssg.wav','ssg-open.wav','ssg-load.wav','ssg-close.wav','pistol.wav','rocket launch.wav','explode.wav','plasma.wav',None,
           'item.wav','door-open.wav','pain.wav','death1.wav','door-close.wav','teleport.wav','death2.wav',
           'weapon-pickup.wav','switch-on.wav','switch-off.wav','platform-start.wav','platform-stop.wav','player-umf.wav','jump.wav']
    image=bytearray();sfx=[]
    for i,name in enumerate(names):
        if name:
            packed,decoded=limited_encode(pcm_file(ROOT/'data'/name),2,48)
            source=name
        else:
            source=fallback[i][0];packed,decoded=fallback[i][1]
        sfx.append(dict(name=source,offset=len(image),pairs=len(packed)//2,first=list(packed[:2])))
        image.extend(packed);wav_preview(out/f'sfx_{i:02}.wav',decoded)
    image.extend(b'\0'*(-len(image)%512))
    if len(image)>META_ADDR:raise ValueError('SFX overlaps music descriptors / FAT cursor')
    sfx_bytes=len(image);tracks=[]
    for n in range(1,TRACK_COUNT+1):
        packed,m=encode_track(ROOT/f'data/e1m{n}.flac',out)
        m['sector']=start_sector+len(image)//512;m['sectors']=len(packed)//512
        tracks.append(m);image.extend(packed)
    metadata=dict(sample_rate=RATE,tracks=tracks,sfx=sfx,sfx_bytes=sfx_bytes,bytes=len(image),
                  spi_base=BASE,music_base=MUSIC_BASE,sha256=hashlib.sha256(image).hexdigest())
    header='/* Generated by tools/build_doom_adpcm.py. */\n#pragma once\n#include <avr/pgmspace.h>\n'
    header+=f'#define DOOM_ADPCM_SPI_BASE {BASE}UL\n#define DOOM_ADPCM_MUSIC_BASE {MUSIC_BASE}UL\n'
    header+=f'#define DOOM_ADPCM_META_ADDR {META_ADDR}u\n#define DOOM_ADPCM_TRACK_COUNT {TRACK_COUNT}u\n'
    header+=f'#define DOOM_ADPCM_SECTOR {start_sector}u\n#define DOOM_ADPCM_SECTORS {sfx_bytes//512}u\n'
    header+=f'#define DOOM_ADPCM_SFX_COUNT {len(sfx)}u\n'
    header+='#define DOOM_ADPCM_SFX '+','.join('{'+str(s['offset'])+'UL,'+str(s['pairs'])+'u,{'+','.join(map(str,s['first']))+'}}' for s in sfx)+'\n'
    for field in ('sector','sectors'):
        header+=f'static const uint16_t doom_adpcm_track_{field}[{TRACK_COUNT}] PROGMEM={{'+','.join(str(t[field])+'u' for t in tracks)+'};\n'
    p=out/'doom_adpcm_assets.h'
    if not p.exists() or p.read_text()!=header:p.write_text(header)
    (out/'doom.ad4').write_bytes(image);(out/'manifest.json').write_text(json.dumps(metadata,indent=2)+'\n')
    print(f'ADPCM: {sfx_bytes} bytes SFX in bank 1, {TRACK_COUNT} selectable tracks on SD',flush=True)
    return bytes(image),metadata
