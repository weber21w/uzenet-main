#!/usr/bin/env python3
"""Build MegaBomber's 4 MiB hybrid ADPCM asset.

Music is 16-state 4-bit adaptive ADPCM at 15,180 samples/s. SFX/voices use the
existing cycle-cheap 2-bit auxiliary decoder.  SFX/voices are stored exactly
once in a COMMON resident section; MENU and GAME contain music only.  GAME
contains both normal themes and the complete trimmed critical arrangements.
"""
from pathlib import Path
import argparse, struct, sys
sys.path.insert(0,str(Path(__file__).resolve().parent))
from adpcm_assets import (RATE,SAMPLES_PER_FRAME,SECTOR,MAX_SEG_SAMPLES,
    AUX_TAIL_SAMPLES,SOURCES,SFX_SOURCES,VOICE_SOURCES,decode_pcm,trim_edges,
    align8,find_boundary,SETUP_LOOP_START,SETUP_LOOP_END,BOMB_LOOP_START,
    BOMB_LOOP_END,EXTREME_LOOP_START,EXTREME_LOOP_END)
from adpcm_codec import encode_precedent, adpcm4_fast16_transition

HEADER=SECTOR
SPI_BASE=2<<16
SPI_LIMIT=4<<20
SPI_REQUIRED_BANKS=64

def split_raw(raw:bytes):
    raw=align8(raw,True)
    if len(raw)<=MAX_SEG_SAMPLES:return [raw]
    cuts=[0]; pos=MAX_SEG_SAMPLES
    while len(raw)-cuts[-1]>MAX_SEG_SAMPLES:
        cut=find_boundary(raw,pos,cuts[-1],len(raw))
        if cut<=cuts[-1]:cut=cuts[-1]+MAX_SEG_SAMPLES
        cuts.append(cut);pos=cut+MAX_SEG_SAMPLES
    cuts.append(len(raw))
    return [raw[cuts[i]:cuts[i+1]] for i in range(len(cuts)-1)]

def pad_sector(b):
    if len(b)%SECTOR:b+=bytes(SECTOR-(len(b)%SECTOR))

def enc2(raw):
    raw=align8(raw,True); p=encode_precedent(raw,2)
    if len(p)<2 or len(p)&1:raise SystemExit('invalid 2-bit aux clip alignment')
    return p,len(raw)

def encode4_continuous(raw):
    raw=align8(raw,True)
    delta=[[0]*16 for _ in range(16)];nxt=[[0]*16 for _ in range(16)]
    for st in range(16):
        for code in range(16):
            ns,d=adpcm4_fast16_transition(st,code);nxt[st][code]=ns;delta[st][code]=d
    accum=0x80;state=0;out=bytearray()
    for base in range(0,len(raw),2):
        packed=0
        for symbol in range(2):
            target=raw[base+symbol];best_code=0
            best_sample=(accum+delta[state][0])&0xff;best_error=abs(best_sample-target)
            for code in range(1,16):
                sample=(accum+delta[state][code])&0xff;err=abs(sample-target)
                if err<best_error:best_error=err;best_code=code;best_sample=sample
            accum=best_sample;state=nxt[state][best_code];packed|=best_code<<(symbol*4)
        out.append(packed)
    return bytes(out)

def decode4_continuous(packed,sample_count):
    accum=0x80;state=0;out=bytearray();sample=0
    for value in packed:
        byte=value
        for _ in range(2):
            if sample>=sample_count:return bytes(out)
            code=byte&15;byte>>=4
            state,d=adpcm4_fast16_transition(state,code)
            accum=(accum+d)&0xff;out.append(accum);sample+=1
    return bytes(out)

def enc4(raw):
    raw=align8(raw,True); p=encode4_continuous(raw)
    if len(p)<4 or len(p)&3:raise SystemExit('invalid 4-bit music alignment')
    return p,len(raw)

def append_aux(sec,raw):
    p,n=enc2(raw);o=len(sec);sec+=p
    return (o,len(p)//2,n,p[0],p[1])

def append_music_segment(sec,raw):
    p,n=enc4(raw);o=len(sec);sec+=p
    return (o,len(p)//4,n,p[0],p[1],p[2],p[3])

def append_track(sec,parts,loop_from=-1):
    rec=[]
    for raw in parts:
        for seg in split_raw(raw):rec.append(append_music_segment(sec,seg))
    return {'segments':rec,'loop_from':loop_from}

def seam_ok(raw):
    # Large tracks are split into independently reset <=30 s segments. For the
    # full-track loop, centered source endpoints are the relevant cheap guard.
    if len(raw)>MAX_SEG_SAMPLES:
        return abs(raw[-1]-raw[0])<=32
    p,n=enc4(raw);d=decode4_continuous(p,n)
    return abs(d[-1]-d[0])<=32

def main():
    ap=argparse.ArgumentParser()
    ap.add_argument('--data-dir',type=Path,required=True)
    ap.add_argument('--sfx-dir',type=Path,required=True)
    ap.add_argument('--voice-dir',type=Path,required=True)
    ap.add_argument('--output',type=Path,required=True)
    ap.add_argument('--header',type=Path,required=True)
    a=ap.parse_args()
    pcm={k:decode_pcm(a.data_dir/v) for k,v in SOURCES.items()}
    sfx_pcm={k:trim_edges(decode_pcm(a.sfx_dir/f),True,AUX_TAIL_SAMPLES) for k,f in SFX_SOURCES}
    voice_pcm={k:trim_edges(decode_pcm(a.voice_dir/f),True,AUX_TAIL_SAMPLES) for k,f in VOICE_SOURCES}
    if SETUP_LOOP_END>len(pcm['setup']) or BOMB_LOOP_END>len(pcm['bomb']) or EXTREME_LOOP_END>len(pcm['extreme']):
        raise SystemExit('recovered loop point outside resampled source')

    title=align8(trim_edges(pcm['title'],True),True)
    setup=align8(pcm['setup'][SETUP_LOOP_START:SETUP_LOOP_END],False)
    pregame=align8(trim_edges(pcm['pregame'],True),True)
    trophy=align8(trim_edges(pcm['trophy'],True),True)
    draw=align8(trim_edges(pcm['draw'],True),True)
    winner=align8(pcm['winner'],False)
    bomb_intro=align8(pcm['bomb'][:BOMB_LOOP_START],False)
    bomb_loop=align8(pcm['bomb'][BOMB_LOOP_START:BOMB_LOOP_END],False)
    extreme=align8(pcm['extreme'][EXTREME_LOOP_START:EXTREME_LOOP_END],False)

    # 4 MiB UzeNet 3.0 target: keep the complete critical arrangements rather
    # than the former 14-second excerpts. They loop from their beginning, so
    # battle1-critical's drum pickup intentionally repeats only on a full-track
    # wrap (well beyond an ordinary critical-phase round duration).
    bombcrit=align8(trim_edges(pcm['bomb_critical'],False),False)
    extcrit=align8(trim_edges(pcm['extreme_critical'],False),False)

    for name,body in [('SETUP',setup),('BOMB',bomb_loop),('EXTREME',extreme),
                      ('BOMB_CRITICAL',bombcrit),('EXTREME_CRITICAL',extcrit),('WINNER',winner)]:
        if not seam_ok(body):raise SystemExit(f'{name} 4-bit loop seam too large')

    # COMMON is resident once for both MENU and GAME. Offsets in ClipDef are
    # always relative to this fixed SPI base, eliminating the old duplicate.
    common=bytearray(); menu=bytearray(); game=bytearray(); aux={};voice={}
    for key,_ in SFX_SOURCES: aux[key]=append_aux(common,sfx_pcm[key])
    sfx_used=len(common)
    for key,_ in VOICE_SOURCES: voice[key]=append_aux(common,voice_pcm[key])
    common_used=len(common);voice_used=common_used-sfx_used
    pad_sector(common)
    if len(common)-common_used<8:common+=bytes(SECTOR)
    common[-8:]=b'MB4COM8!'

    mt={}
    mt['TITLE']=append_track(menu,[title],-1)
    mt['SETUP']=append_track(menu,[setup],0)
    mt['PREGAME']=append_track(menu,[pregame],-1)
    mt['TROPHY']=append_track(menu,[trophy],-1)
    mt['DRAW']=append_track(menu,[draw],-1)
    mt['WINNER']=append_track(menu,[winner],0)
    menu_used=len(menu);pad_sector(menu)
    if len(menu)-menu_used<8:menu+=bytes(SECTOR)
    menu[-8:]=b'MB4MNU8!'

    gt={}
    intro=[]
    for seg in split_raw(bomb_intro):intro.append(append_music_segment(game,seg))
    loop_from=len(intro)
    loop=[]
    for seg in split_raw(bomb_loop):loop.append(append_music_segment(game,seg))
    gt['BOMB']={'segments':intro+loop,'loop_from':loop_from}
    gt['BOMB_CRITICAL']=append_track(game,[bombcrit],0)
    gt['EXTREME']=append_track(game,[extreme],0)
    gt['EXTREME_CRITICAL']=append_track(game,[extcrit],0)
    game_used=len(game);pad_sector(game)
    if len(game)-game_used<8:game+=bytes(SECTOR)
    game[-8:]=b'MB4GAM8!'

    common_source=HEADER
    menu_source=common_source+len(common)
    game_source=menu_source+len(menu)
    total=game_source+len(game)
    resident=len(common)+len(menu)+len(game)
    if SPI_BASE+resident>SPI_LIMIT:
        raise SystemExit(f'4 MiB SPI RAM overflow by {SPI_BASE+resident-SPI_LIMIT} bytes')

    h=bytearray(HEADER);h[:8]=b'MB4ADPC8'
    struct.pack_into('<H',h,8,RATE)
    struct.pack_into('<II',h,12,common_source,len(common))
    struct.pack_into('<II',h,20,menu_source,len(menu))
    struct.pack_into('<II',h,28,game_source,len(game))
    struct.pack_into('<III',h,36,common_used,menu_used,game_used)
    struct.pack_into('<HH',h,48,len(SFX_SOURCES),len(VOICE_SOURCES))
    a.output.write_bytes(h+common+menu+game)

    L=['/* Generated by tools/build_adpcm4_music.py. */',
       '#define MB_ADPCM4_FORMAT 8U',f'#define MB_ADPCM4_SAMPLE_RATE {RATE}U',f'#define MB_ADPCM4_SAMPLES_PER_FRAME {SAMPLES_PER_FRAME}U',
       f'#define MB_ADPCM4_SPI_REQUIRED_BANKS {SPI_REQUIRED_BANKS}U',
       f'#define MB_ADPCM4_FILE_BYTES {total}UL',f'#define MB_ADPCM4_RESIDENT_BYTES {resident}UL',
       f'#define MB_ADPCM4_COMMON_SOURCE_OFFSET {common_source}UL',f'#define MB_ADPCM4_COMMON_BYTES {len(common)}UL',f'#define MB_ADPCM4_COMMON_USED_BYTES {common_used}UL',
       f'#define MB_ADPCM4_MENU_SOURCE_OFFSET {menu_source}UL',f'#define MB_ADPCM4_MENU_BYTES {len(menu)}UL',f'#define MB_ADPCM4_MENU_USED_BYTES {menu_used}UL',
       f'#define MB_ADPCM4_GAME_SOURCE_OFFSET {game_source}UL',f'#define MB_ADPCM4_GAME_BYTES {len(game)}UL',f'#define MB_ADPCM4_GAME_USED_BYTES {game_used}UL',
       f'#define MB_ADPCM4_COMMON_AUDIO_BYTES {common_used}UL',f'#define MB_ADPCM4_COMMON_SFX_BYTES {sfx_used}UL',f'#define MB_ADPCM4_COMMON_VOICE_BYTES {voice_used}UL',
       f'#define MB_ADPCM4_SFX_COUNT {len(SFX_SOURCES)}U',f'#define MB_ADPCM4_VOICE_COUNT {len(VOICE_SOURCES)}U']
    def emit_aux(prefix,r):
        o,pairs,samples,f0,f1=r;L.extend([f'#define MB_ADPCM4_{prefix}_OFFSET {o}UL',f'#define MB_ADPCM4_{prefix}_PAIRS {pairs}U',f'#define MB_ADPCM4_{prefix}_SAMPLES {samples}UL',f'#define MB_ADPCM4_{prefix}_FIRST0 0x{f0:02X}U',f'#define MB_ADPCM4_{prefix}_FIRST1 0x{f1:02X}U'])
    for k,_ in SFX_SOURCES:emit_aux('SFX_'+k,aux[k])
    for k,_ in VOICE_SOURCES:emit_aux('VOICE_'+k,voice[k])
    def emit_track(prefix,t):
        rec=t['segments'];lf=t['loop_from'];L.append(f'#define MB_ADPCM4_{prefix}_SEG_COUNT {len(rec)}U');L.append(f'#define MB_ADPCM4_{prefix}_LOOP_FROM {255 if lf<0 else lf}U')
        vals=[]
        for o,q,n,f0,f1,f2,f3 in rec:vals.append(f'{{{o}UL,{q}U,0x{f0:02X}U,0x{f1:02X}U,0x{f2:02X}U,0x{f3:02X}U}}')
        L.append(f'#define MB_ADPCM4_{prefix}_SEGMENT_INIT {{ '+', '.join(vals)+' }');L.append(f'#define MB_ADPCM4_{prefix}_TOTAL_SAMPLES {sum(x[2] for x in rec)}UL')
    for k in ['TITLE','SETUP','PREGAME','TROPHY','DRAW','WINNER']:emit_track(k,mt[k])
    for k in ['BOMB','BOMB_CRITICAL','EXTREME','EXTREME_CRITICAL']:emit_track(k,gt[k])
    # Small direct cache probes; no cache format/version protocol is introduced.
    title0=mt['TITLE']['segments'][0]; game0=gt['BOMB']['segments'][0]
    L.extend([f'#define MB_ADPCM4_MENU_FIRST0 0x{title0[3]:02X}U',f'#define MB_ADPCM4_MENU_FIRST1 0x{title0[4]:02X}U',
              f'#define MB_ADPCM4_GAME_FIRST0 0x{game0[3]:02X}U',f'#define MB_ADPCM4_GAME_FIRST1 0x{game0[4]:02X}U'])
    a.header.write_text('\n'.join(L)+'\n')

    print(f'{a.output}: {total} bytes, 4-bit music/2-bit aux @ {RATE} Hz')
    print(f'  COMMON {common_used}/{len(common)} (SFX {sfx_used}, voices {voice_used})')
    print(f'  MENU   {menu_used}/{len(menu)}; INTRO preloads COMMON+MENU+GAME before MAP0')
    print(f'  GAME   {game_used}/{len(game)}; deferred until match start')
    print(f'  critical: battle0 {len(bombcrit)/RATE:.2f}s, battle1 {len(extcrit)/RATE:.2f}s; full-track loop from start')
    print(f'  resident {resident} bytes ({resident/1024:.1f} KiB), SPI end 0x{SPI_BASE+resident:06X}, free in 4 MiB {SPI_LIMIT-(SPI_BASE+resident)} bytes')

if __name__=='__main__':main()
