#!/usr/bin/env python3
"""Verify sequence decoding, original loop lengths, and the direct RAM layout."""
from pathlib import Path
from collections import Counter
import json,re
from build_uze_bundle import MUSIC_SLOT,ASSET_BYTES
from music_format import events as music_events
from build_music import apply_menu_mix
R=Path(__file__).resolve().parents[1]
manifest=json.loads((R/'data/music/sequences/manifest.json').read_text())
offset=0
combined=(R/'data/MUSIC.DAT').read_bytes()
assert len(combined)<=MUSIC_SLOT<65536
assert ASSET_BYTES==0x1c800<(1<<16)+0xd000<(1<<16)+0xffdd<128*1024
header=(R/'data/music_stream.inc').read_text()
for label,meta in manifest.items():
    raw=(R/'data/music/sequences'/f'{label}.DAT').read_bytes()
    offset=int(re.search(rf'#define {label}_SONG_OFFSET (\d+)U',header)[1])
    size=int(re.search(rf'#define {label}_SONG_LENGTH (\d+)U',header)[1])
    packed=combined[offset:offset+size]
    profile=json.loads((R/'data/music/menu_title_envelopes.json').read_text())
    original,decoded=list(music_events(apply_menu_mix(label,raw,profile))),list(music_events(packed))
    for channel in range(5):
        select=lambda rows:[(e.frame,e.payload)for e in rows if e.payload[0]!=255 and e.payload[0]&15==channel]
        assert select(original)==select(decoded),(label,channel)
    markers=lambda rows:[(e.frame,e.payload)for e in rows if e.payload[0]==255]
    assert markers(original)==markers(decoded)
    pos=1; frame=0; starts=ends=0;drums=Counter()
    while pos<len(raw):
        status=raw[pos]; pos+=1
        if status==255:
            kind=raw[pos]; pos+=1
            if kind==47:
                assert not meta['loop'] and frame==meta['duration_frames']; break
            assert kind==6 and raw[pos]==1
            char=chr(raw[pos+1]); pos+=2
            starts+=char=='S'; ends+=char=='E'
            if char=='E': assert frame==meta['duration_frames']
        elif status&240==144:
            assert status&15<5 and raw[pos]<128 and raw[pos+1]<128
            if status&15==3 and raw[pos+1]:drums[raw[pos]]+=1
            pos+=2
        elif status&240==192:
            allowed=set(range(27,39))
            if label.startswith('STAGE_ALT'):allowed.update(range(42,47))
            if label in('STAGE','STAGE_CRITICAL'):allowed.update((52,54,55,56,57,58,59,60))
            if label=='SETUP':allowed.add(61)
            assert status&15 in (0,1,2,4) and raw[pos]in allowed; pos+=1
        elif status&240==176: pos+=2
        else: raise AssertionError(hex(status))
        frame+=raw[pos]; pos+=1
    assert (starts,ends)==((1,1) if meta['loop'] else (0,0))
    assert len(raw)==meta['bytes']
    assert meta['early_voice_replacements']['held'][0]==meta['lead_priority_promotions'], label
    if label.startswith('STAGE_ALT'):
        percussion=meta['percussion']
        assert percussion['source_mapping']=={'3':47,'4':48,'5':49,'6':50}
        assert set(drums)=={47,48,49,50,51},('missing drum timbre',label,drums)
        assert drums==Counter({int(k):v for k,v in percussion['selected_patches'].items()})
        assert percussion['voices']==1 and percussion['combined_kick_snare']==51
assert manifest['DRAW']['source']=='08 Bad Luck'
assert manifest['TITLE']['source']=='03 Bomberman is Back!'
assert not manifest['TITLE']['loop'] and manifest['TITLE']['duration_frames']==22*60
intro=(R/'intro_main.c').read_text()
mk=(R/'default/Makefile.intro').read_text()
assert 'InitMusicPlayer(patches);' in intro and 'if(!MusicStreamInit())' in intro
assert '-DSOUND_MIXER=MIXER_TYPE_INLINE -DSOUND_CHANNEL_5_ENABLE=1 -DEXTERNAL_MUSIC=1 -DENABLE_MIXER=1 -DINCLUDE_DEFAULT_WAVES=1' in mk
assert manifest['STAGE_CRITICAL']['duration_frames']<manifest['STAGE']['duration_frames']
assert manifest['STAGE_ALT_CRITICAL']['duration_frames']<manifest['STAGE_ALT']['duration_frames']
for label,end in [('PREGAME',270),('PAUSE',74)]:
    start=int(re.search(rf'#define {label}_SONG_OFFSET (\d+)U',header)[1])
    size=int(re.search(rf'#define {label}_SONG_LENGTH (\d+)U',header)[1])
    rows=list(music_events(combined[start:start+size]))
    assert rows[-1].frame==end and rows[-1].payload==b'\xff\x2f',label
    for event in rows[:-1]:
        status=event.payload[0]
        assert status&15<5
        if status&240==192:assert status&15 in(0,1,2,4)and event.payload[1]<42
        else:assert status&240 in(144,176)and all(v<128 for v in event.payload[1:])
print('PASS: all 11 music streams decode, source loops/one-shots terminate, and 128K RAM regions do not overlap')
