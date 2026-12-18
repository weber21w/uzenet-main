#!/usr/bin/env python3
"""Check procedural motor tiers, packed loop records, priority and hysteresis."""
from __future__ import annotations

import re
import struct
import subprocess
import sys
import tempfile
import wave
from pathlib import Path

ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'tools'))
from adpcm_codec import decode_precedent

def need(test:bool,msg:str)->None:
    if not test: raise SystemExit('FAIL '+msg)
    print('PASS '+msg)

rate=15720
tiers=(('low',126),('medium',189),('high',252))
raws=[]
for name,hz in tiers:
    raw=(ROOT/'assets'/f'engine-{name}.raw').read_bytes()
    need(len(raw)==rate,'engine '+name+' loop has one second of source-rate PCM')
    need(raw[0]==raw[-1],'engine '+name+' raw loop closes at the same amplitude')
    crossings=sum((raw[i]>=128)!=(raw[i-1]>=128) for i in range(1,len(raw)))
    need(abs(crossings-2*hz)<=2,f'engine {name} fundamental is {hz} Hz')
    with wave.open(str(ROOT/'audio'/f'engine-{name}_source.wav'),'rb') as w:
        need(w.getframerate()==rate and w.getnchannels()==1 and w.getsampwidth()==2,
             'engine '+name+' source preview format')
    raws.append(raw)

with tempfile.TemporaryDirectory(prefix='rcproam_motor_') as td:
    raw_dir=Path(td)/'raw'; preview_dir=Path(td)/'preview'
    subprocess.check_call([sys.executable,str(ROOT/'tools/synthesize_motor_loops.py'),
                           '--raw-dir',str(raw_dir),'--preview-dir',str(preview_dir)],
                          stdout=subprocess.DEVNULL)
    need(all((raw_dir/f'engine-{name}.raw').read_bytes()==raw
             for (name,_),raw in zip(tiers,raws)),
         'square-wave motor generation is deterministic')

hdr=(ROOT/'audio/title_adpcm4.h').read_text()
image=(ROOT/'audio/title.ad4').read_bytes()
count=int(re.search(r'^#define M18_ADPCM_SFX_COUNT (\d+)U$',hdr,re.M).group(1))
need(count==8 and image[36]==8,'audio package contains skid, impact, three motor loops lap, finish and countdown SFX')
init=re.search(r'#define M18_ADPCM_SFX_INIT\s+(.*?)\s+#define M18_ADPCM_SFX_FIRST_INIT',hdr,re.S).group(1)
records=[]
for off,pairs,samples in re.findall(r'\{(\d+)UL,(\d+)U,(\d+)UL\}',init):
    off,pairs,samples=map(int,(off,pairs,samples))
    need(pairs*8>=samples,f'SFX record {len(records)} has valid 2-bit ADPCM framing')
    decoded=decode_precedent(image[off:off+pairs*2],2,samples)
    need(len(decoded)==samples,f'SFX record {len(records)} decodes to its declared sample count')
    records.append((off,pairs,samples,decoded))
firsts=[(int(a,16),int(b,16)) for a,b in re.findall(r'\{0x([0-9a-fA-F]{2}),0x([0-9a-fA-F]{2})\}',re.search(r'M18_ADPCM_SFX_FIRST_INIT (.*)',hdr).group(1))]
need(len(firsts)==count and all(image[off:off+2]==bytes(firsts[i]) for i,(off,_,_,_) in enumerate(records)),
     'all SFX descriptor first pairs match the audio payload')
for i,(name,_) in enumerate(tiers,start=2):
    off,pairs,samples,decoded=records[i]
    with wave.open(str(ROOT/'audio'/f'engine-{name}_2bit_preview.wav'),'rb') as w:
        preview=w.readframes(w.getnframes())
        need(w.getframerate()==15180 and w.getnchannels()==1 and w.getsampwidth()==1,
             'engine '+name+' packed preview format')
    need(preview==decoded,f'engine {name} preview matches the packed ADPCM record')
    with wave.open(str(ROOT/'audio'/f'engine-{name}_game_preview.wav'),'rb') as w:
        game_preview=w.readframes(w.getnframes())
        need(w.getframerate()==15180 and w.getnchannels()==1 and w.getsampwidth()==1,
             'engine '+name+' game-volume preview format')
    expected=bytes(max(0,min(255,128+round((sample-128)*48/255))) for sample in decoded)
    need(game_preview==expected,f'engine {name} preview uses runtime volume 48/255')

app=(ROOT/'RcProAm.c').read_text(); runtime=(ROOT/'audio/m18_adpcm_audio.c').read_text()
api=(ROOT/'audio/m18_adpcm_audio.h').read_text()
need(all(f'M18_AUDIO_SFX_ENGINE_{n.upper()}' in api for n in ('low','medium','high')),
     'three engine SFX IDs are declared')
need('if(speed>=36u)' in app and 'if(speed>=58u)' in app and
     'if(speed<=30u)' in app and 'if(speed<=50u)' in app,
     'speed tier transitions use separate upshift/downshift thresholds')
need('arm_sfx(id,255u,0u)' in runtime and 'arm_sfx(engine_requested_tier,48u,1u)' in runtime,
     'player SFX use full volume and engine uses a quiet shared lane')
need('sfx_lane_busy() && !sfx_is_engine' in runtime and
     'player skid and impact sounds own this lane' in runtime,
     'SFX busy/override logic gives effects priority and resumes the engine')
need(len(image)<=4*1024*1024,'combined music/SFX image fits in 4 MiB SPI RAM')
print('PASS Pass231 procedural motor audio')
