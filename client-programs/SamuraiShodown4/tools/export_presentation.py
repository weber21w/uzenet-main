"""Pack roster-ordered intro/victory sequences into SPI RAM."""
import json,struct
from pathlib import Path
R=Path(__file__).resolve().parents[1]
def generate(out,address):
 roster=json.loads((R/'assets/fighters.json').read_text());source=json.loads((R/'assets/resources/combat/presentation.json').read_text())
 cues=json.loads((R/'assets/presentation-voices.json').read_text())
 directory=[];records=[];base=64
 for fighter in roster:
  name=fighter.get('key',fighter['name'].lower())
  for kind in ('intro','victory'):
   s=source[name][kind];first=len(records);directory.append(first)
   custom=cues.get(name,{}).get(kind)
   events={v['tick']:v for v in custom} if custom is not None else {0:dict(event=10 if kind=='intro' else 11)}
   assert len(events)==len(custom) if custom is not None else True
   poses=json.loads((R/f'assets/resources/fighters/{name}/poses.json').read_text())
   frames=[];starts=[];age=0;used=set()
   for duration,pose in s['frames']:
    starts.append(len(frames))
    # Split a hold at a cue without changing its pose, total duration or loop.
    cuts=sorted({age,age+duration}|{t for t in events if age<t<age+duration})
    for a,b in zip(cuts,cuts[1:]):
     event=events.get(a);voice=255
     if event is not None:
      if 'original_pose' in event:assert poses[pose]['source_original_pose']==event['original_pose'],(name,kind,a,pose,event)
      voice=event['event'];assert 0<=voice<18;used.add(a)
     frames.append([b-a,base+pose,voice])
    age+=duration
   assert used==set(events),(name,kind,'Cue outside sequence')
   loop=None if s['loop'] is None else starts[s['loop']]
   # A vocal first frame is entered once. Loop through a silent copy so wins
   # never reannounce their voice on every repetition of the same pose.
   clone=loop is not None and frames[loop][2]!=255
   for i,(duration,pose,voice) in enumerate(frames):
    next_id=first+i+1 if i+1<len(frames) else 65535 if loop is None else first+(len(frames) if clone else loop)
    records.append(struct.pack('<BHHB',duration,pose,next_id,voice))
   if clone:
    duration,pose,_=frames[loop]
    next_id=first+loop+1 if loop+1<len(frames) else first+len(frames)
    records.append(struct.pack('<BHHB',duration,pose,next_id,255))
  base+=len(json.loads((R/f'assets/resources/fighters/{name}/poses.json').read_text()))
 assert len(records)<65535
 blob=struct.pack('<'+'H'*len(directory),*directory)+b''.join(records)
 (out/'presentation_assets.h').write_text(f'#define PRESENTATION_OFFSET {address}UL\n')
 (R/'fifo_display/presentation_data.h').write_text(f'#define PRESENTATION_DIRECTORY_BYTES {len(directory)*2}\n#define PRESENTATION_RECORD_BYTES 6\n#ifndef __AVR__\nstatic const uint8_t presentation_data[]={{'+','.join(map(str,blob))+'};\n#endif\n')
 return blob
