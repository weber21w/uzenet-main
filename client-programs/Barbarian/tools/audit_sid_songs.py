"""Inventory all supplied subsongs without guessing that every entry is music."""
from pathlib import Path
import json,collections
from extract_sid import capture
R=Path(__file__).resolve().parents[1];out=R/'build/sid/catalog';out.mkdir(parents=True,exist_ok=True)
catalog=[]
for song in range(1,13):
    d=capture(R/'resources/misc/Barbarian.sid',song,3200)
    regs=[0]*25;waves=collections.Counter();changed=0;last=0
    for _,r,v in d['init_writes']:regs[r]=v
    for frame,f in enumerate(d['frames']):
        for _,r,v in f['writes']:
            if regs[r]!=v:changed+=1;last=frame
            regs[r]=v
        for b in (0,7,14):waves[regs[b+4]&0xfe]+=1
    entry=dict(song=song,seconds=d['seconds'],last_register_change_seconds=last*d['frames'][0]['cycles']/d['clock_hz'],
               changes=changed,waveforms=dict(waves),periods=d['periods'])
    catalog.append(entry);print(json.dumps(entry),flush=True)
    (out/f'song-{song:02d}.json').write_text(json.dumps(d,separators=(',',':')))
(out/'index.json').write_text(json.dumps(catalog,indent=2)+'\n')
