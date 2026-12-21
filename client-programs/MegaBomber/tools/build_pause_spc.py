#!/usr/bin/env python3
"""Extract both original pause voices, pitch changes and amplitude envelopes."""
import json,math,wave
import numpy as np
from analyze_spc import R
from spc_samples import fit
from build_midi_audio import STOCK_STEPS,RATE
spc=(R/'data/music/spc/99 Pause.spc').read_bytes()
instrument=fit(spc,32,64)
regs=list(spc[0x10100:0x10180]); rows=[]
for line in (R/'tools/spc_traces/99 Pause.csv').open():
    t,r,v=map(int,line.split(',')); rows.append((t/1024000,r,v))
result={'source':'99 Pause.spc','wave':instrument['wave'],'period':64,'voices':[]}
signals=[]
for ch in (0,2):
    raw=np.fromfile(R/f'tools/audio_reference/pause-voice{ch}.raw',dtype='<i2').reshape(-1,2).mean(axis=1)
    signals.append(raw)
peak=max(np.sqrt(np.mean(a[i:i+534]**2)) for a in signals for i in range(0,len(a)-534,534))
for ch,a in zip((0,2),signals):
    regs=list(spc[0x10100:0x10180]); cursor=0; events=[]; last_pitch=last_env=None
    voiced=np.where(abs(a)>max(16,peak*.015))[0]
    end=min(120,int(math.ceil((voiced[-1]+1)/32000*60))+2)
    for frame in range(end):
        time=(frame+.5)/60
        while cursor<len(rows) and rows[cursor][0]<=time:
            _,r,v=rows[cursor]; cursor+=1
            if r<128: regs[r]=v
        pitch=regs[ch*16+2]+((regs[ch*16+3]&63)<<8)
        freq=32000*pitch/(4096*64)
        key=min(range(24,109),key=lambda n:abs(math.log2(STOCK_STEPS[n]*RATE/65536/freq)))
        if key!=last_pitch: events.append([frame,'PC_PITCH',key]); last_pitch=key
        i=round(frame*32000/60); z=a[i:round((frame+1)*32000/60)]
        env=min(255,max(0,round(np.sqrt(np.mean(z*z))/peak*240/16)*16))
        if env!=last_env: events.append([frame,'PC_ENV_VOL',env]); last_env=env
    result['voices'].append({'channel':ch,'events':events,'end':end})
(R/'data/music/pause_spc.json').write_text(json.dumps(result,indent=2))
print([(v['channel'],v['end'],len(v['events'])) for v in result['voices']])
