#!/usr/bin/env python3
"""Convert canonical MegaLemmings SMF0 MIDI assets to Uzebox STREAM bytes.

The runtime uses MUSIC_ENGINE=STREAM, STREAM_MUSIC_RAM=1 and a 16-byte kernel
ring. Looping is performed by the producer: the STREAM byte source wraps to the
byte offset corresponding to the MIDI S marker. No C0/C1 stream markers are
needed, which keeps buffer rollover independent of the kernel's 16-bit songPos.
"""
from __future__ import annotations

import argparse
import json
import struct
from collections import defaultdict
from dataclasses import dataclass
from fractions import Fraction
from pathlib import Path

import mido

MAGIC=b'UZMU'
VERSION=1
HEADER_SIZE=16
ENTRY_SIZE=12
FLAG_LOOP=1

SONGS=[
    ('TITLE','title-screen.mid',True),
    ('SUCCESS','success.mid',False),
    ('FAILURE','failure.mid',False),
    ('LEVEL1','level-1-can-can.mid',True),
    ('LEVEL2','level-2.mid',True),
    ('LEVEL3','level-3.mid',True),
    ('LEVEL4','level-4.mid',True),
    ('LEVEL5','level-5-dance-of-the-four-little-swans.mid',True),
    ('LEVEL6','level-6.mid',True),
    ('LEVEL7','level-7.mid',True),
    ('LEVEL9','level-9-dance-of-the-reed-flutes.mid',True),
    ('LEVEL10','level-10.mid',True),
    ('LEVEL11','level-11-ronda-alla-turca.mid',True),
    ('LEVEL12','level-12-london-bridge-is-falling-down.mid',True),
    ('LEVEL13','level-13.mid',True),
    ('LEVEL14','level-14-miniature-overture.mid',True),
    ('LEVEL15','level-15-scotland-the-brave.mid',True),
    ('LEVEL16','level-16-she-ll-be-coming-round-the-mountain-when-she-comes.mid',True),
    ('LEVEL17','level-17-don-t-dilly-dally-on-the-way.mid',True),
]
LEVEL_IDS=list(range(3,len(SONGS)))

@dataclass
class Timed:
    frame:int
    order:int
    msg:object


def frame_round(sec:Fraction)->int:
    x=sec*60
    return int(x + Fraction(1,2))


def read_timed(path:Path):
    mid=mido.MidiFile(path)
    if mid.type!=0 or len(mid.tracks)!=1:
        raise ValueError(f'{path.name}: expected SMF0/one track')
    tempo=500000
    elapsed=Fraction(0,1)
    timed=[]
    order=0
    marker_frames={}
    for msg in mid.tracks[0]:
        if msg.time:
            elapsed += Fraction(msg.time*tempo, mid.ticks_per_beat*1_000_000)
        fr=frame_round(elapsed)
        if msg.type=='set_tempo':
            tempo=msg.tempo
        elif msg.type=='marker' and msg.text in ('S','E'):
            marker_frames[msg.text]=fr
        elif msg.type in ('program_change','note_on'):
            if getattr(msg,'channel',0)>3:
                raise ValueError(f'{path.name}: channel outside 1-4 survived canonicalization')
            timed.append(Timed(fr,order,msg))
            order+=1
    if 'S' not in marker_frames or 'E' not in marker_frames:
        raise ValueError(f'{path.name}: missing S/E marker')
    if marker_frames['E'] < marker_frames['S']:
        raise ValueError(f'{path.name}: E precedes S')
    return timed,marker_frames


def enc_note(ch:int,vel:int,note:int)->bytes:
    vol=max(0,min(63,(vel+1)//2))
    return bytes((((ch&7)<<5)|(vol&31), (note&127)|(0x80 if vol&32 else 0)))


def enc_program(ch:int,p:int)->bytes:
    return bytes((0xA0|(ch&7),p&255))


def enc_wait(frames:int)->bytes:
    out=bytearray()
    while frames:
        if frames<=7:
            out.append(0xC3|((frames-1)<<2)); frames=0
        else:
            n=min(frames,255)
            out.extend((0xDF,n)); frames-=n
    return bytes(out)


def reduce_frame(msgs, active_notes, program_state):
    """Reduce canonical MIDI to the four monophonic Uzebox tracks.

    New note-ons replace the old note directly, so a preceding note-off on the
    same frame is redundant. Noise note-offs are unnecessary because noise
    patches self-terminate. Tonal note-offs are retained only when they end the
    currently selected monophonic note and no replacement note starts.
    """
    by_ch=defaultdict(list)
    progs={}
    for t in msgs:
        m=t.msg
        if m.type=='program_change':
            progs[m.channel]=m.program
        else:
            by_ch[m.channel].append(m)
    out=[]
    for ch in sorted(progs):
        p=progs[ch]
        if program_state[ch]!=p:
            out.append(enc_program(ch,p))
            program_state[ch]=p
    for ch in range(4):
        ev=by_ch.get(ch,())
        if not ev: continue
        positive=[m for m in ev if m.velocity>0]
        if ch==3:
            if positive:
                m=positive[-1]
                out.append(enc_note(ch,m.velocity,m.note))
            continue
        if positive:
            m=positive[-1]
            out.append(enc_note(ch,m.velocity,m.note))
            active_notes[ch]=m.note
        else:
            # Only cut if the current monophonic note is among the note-offs.
            offs={m.note for m in ev if m.velocity==0}
            if active_notes[ch] is not None and active_notes[ch] in offs:
                out.append(enc_note(ch,0,active_notes[ch]))
                active_notes[ch]=None
    return out


def convert(path:Path, looping:bool):
    timed,marks=read_timed(path)
    sframe,eframe=marks['S'],marks['E']
    groups=defaultdict(list)
    for t in timed:
        # For looping songs E is an exclusive boundary. The cleaned level
        # sources commonly contain a zero-length copy of the first loop chord
        # immediately before E; producer-side wrapping supplies that chord.
        if looping and t.frame>=eframe:
            continue
        if not looping and t.frame>eframe:
            continue
        groups[t.frame].append(t)
    frames=sorted(groups)
    out=bytearray()
    active=[None,None,None,None]
    prog=[0,0,0,0]  # InitMusicPlayer defaults every track to patch 0.
    loop_off=None
    prev_frame=0
    burst_sizes=[]
    burst=0

    # An initial rest is represented before the first event. If S occurs in a
    # rest, loop_off is the command immediately following the wait to S.
    all_frames=sorted(set(frames+[sframe]))
    first=True
    for fr in all_frames:
        if fr<0: continue
        if not first:
            d=fr-prev_frame
            if d:
                w=enc_wait(d); out.extend(w); burst_sizes.append(burst+len(w)); burst=0
        elif fr>0:
            w=enc_wait(fr); out.extend(w); burst_sizes.append(len(w)); burst=0
        first=False
        prev_frame=fr
        if fr==sframe and loop_off is None:
            loop_off=len(out)
        if fr in groups:
            pieces=reduce_frame(groups[fr],active,prog)
            for piece in pieces:
                out.extend(piece); burst+=len(piece)

    if loop_off is None:
        # S may be after the final retained event.
        if sframe>prev_frame:
            w=enc_wait(sframe-prev_frame); out.extend(w); burst_sizes.append(burst+len(w)); burst=0
        loop_off=len(out)
        prev_frame=sframe

    if looping:
        if eframe>prev_frame:
            w=enc_wait(eframe-prev_frame); out.extend(w); burst_sizes.append(burst+len(w)); burst=0
        # No STREAM loop marker: the SD producer wraps from byte length back to
        # loop_off, allowing bytes from the next iteration to be prefetched.
    else:
        if eframe>prev_frame:
            w=enc_wait(eframe-prev_frame); out.extend(w); burst_sizes.append(burst+len(w)); burst=0
        # RAM STREAM checks for at least two buffered bytes before every
        # command. Pad after Song End so C2 can still be consumed when it is
        # the final meaningful byte in a one-shot stream.
        out.extend((0xC2,0xC2)); burst+=2
        burst_sizes.append(burst)
    if not out:
        raise ValueError(f'{path.name}: empty stream')
    if len(out)>65535 or loop_off>65535:
        raise ValueError(f'{path.name}: stream exceeds u16 directory fields')
    # A 16-byte circular ring has 15 usable bytes. The kernel checks for at
    # least two bytes before each command. We report, rather than forbid,
    # bursts >15 because a producer refill on the next display frame causes a
    # safe one-frame stretch instead of an over-read. Conversion normally keeps
    # bursts much smaller through monophonic reduction.
    return bytes(out),loop_off,max(burst_sizes or [burst]),sframe,eframe


def level_pack_end(blob:bytes)->int:
    if len(blob)<32 or blob[:4]!=b'UZLP':
        raise ValueError('MEGALEMM.DAT is not a UZLP level pack')
    ver,hsize,esize,count=struct.unpack_from('<HHHH',blob,4)
    valid=(ver in (6,7,8,9,10,12) and esize==144) or (ver==13 and esize==240) or (ver==14 and esize==256) or (ver==15 and esize==258)
    if not valid or hsize!=32:
        raise ValueError(f'expected legacy UZLP 32/144, v13 32/240, v14 32/256, or v15 32/258, got v{ver}/{hsize}/{esize}')
    end=32+esize*count
    for i in range(count):
        e=32+i*esize
        for stream in range(4):
            off,ln=struct.unpack_from('<II',blob,e+112+stream*8)
            end=max(end,off+ln)
    if end>len(blob): raise ValueError('truncated UZLP stream')
    return end


def write_header(path:Path,pack_offset:int):
    lines=['#ifndef MEGALEMMINGS_MUSIC_DATA_H','#define MEGALEMMINGS_MUSIC_DATA_H','',
           f'#define MEGALEMMINGS_MUSIC_PACK_OFFSET {pack_offset}UL',
           f'#define MEGALEMMINGS_MUSIC_COUNT {len(SONGS)}u','', 'enum {']
    for i,(sym,_,_) in enumerate(SONGS):
        lines.append(f'    MEGALEMMINGS_MUSIC_{sym}={i},')
    lines += ['};','',f'#define MEGALEMMINGS_LEVEL_MUSIC_COUNT {len(LEVEL_IDS)}u','', '#endif','']
    path.write_text('\n'.join(lines))


def main():
    ap=argparse.ArgumentParser()
    root=Path(__file__).resolve().parents[1]
    ap.add_argument('--data',type=Path,default=root/'default/MEGALEMM.DAT')
    ap.add_argument('--midi-dir',type=Path,default=root/'data/midi')
    ap.add_argument('--out-dir',type=Path,default=root/'data/music')
    ap.add_argument('--header',type=Path,default=root/'music_data.h')
    args=ap.parse_args()
    original=args.data.read_bytes()
    base_end=level_pack_end(original)
    base=original[:base_end]
    args.out_dir.mkdir(parents=True,exist_ok=True)

    built=[]
    for idx,(sym,name,looping) in enumerate(SONGS):
        stream,loop_off,burst,sf,ef=convert(args.midi_dir/name,looping)
        (args.out_dir/(Path(name).stem+'.uzs')).write_bytes(stream)
        built.append(dict(id=idx,symbol=sym,file=name,stream=stream,loop=loop_off,
                          flags=FLAG_LOOP if looping else 0,max_burst=burst,
                          start_frame=sf,end_frame=ef))

    dir_size=ENTRY_SIZE*len(built)
    data_rel=HEADER_SIZE+dir_size
    header=struct.pack('<4sBBBBII',MAGIC,VERSION,HEADER_SIZE,ENTRY_SIZE,len(built),HEADER_SIZE,data_rel)
    directory=bytearray(); payload=bytearray()
    for ent in built:
        off=base_end+data_rel+len(payload)
        stream=ent['stream']
        directory.extend(struct.pack('<IHHBBH',off,len(stream),ent['loop'],ent['flags'],ent['id'],0))
        payload.extend(stream)
        ent['offset']=off
        ent['length']=len(stream)
    args.data.write_bytes(base+header+directory+payload)
    write_header(args.header,base_end)
    manifest={
        'format':'UZMU v1 Uzebox STREAM music pack',
        'pack_offset':base_end,'header_size':HEADER_SIZE,'entry_size':ENTRY_SIZE,
        'kernel_song_buffer_bytes':16,'usable_ring_bytes':15,
        'producer_loops':True,
        'level_song_ids':LEVEL_IDS,
        'songs':[{k:v for k,v in e.items() if k!='stream'} for e in built],
        'total_stream_bytes':sum(e['length'] for e in built),
        'pack_bytes':HEADER_SIZE+dir_size+len(payload),
    }
    (args.out_dir/'manifest.json').write_text(json.dumps(manifest,indent=2)+'\n')
    print(f"UZMU v1: {len(built)} songs, {manifest['total_stream_bytes']} stream bytes, "
          f"{manifest['pack_bytes']} packed bytes @ UZLP+{base_end}")
    for e in built:
        print(f"  {e['id']:2d} {e['symbol']:<8} {e['length']:5d} bytes loop={e['loop']:5d} maxburst={e['max_burst']:2d}")

if __name__=='__main__': main()
