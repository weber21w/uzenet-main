"""Pack original intro and all recovered victory scripts into SPI RAM."""
import json,struct
from pathlib import Path
R=Path(__file__).resolve().parents[1]

def generate(out,address,voice_clips=None):
 roster=json.loads((R/'assets/fighters.json').read_text())
 source=json.loads((R/'assets/resources/combat/presentation.json').read_text())
 cues=json.loads((R/'assets/presentation-voices.json').read_text())
 proof=json.loads((R/'assets/resources/combat/victory-variants.json').read_text())
 directory=[];records=[];base=64;counts=[]
 voices={c['source_sha256']:c['id']for c in voice_clips or []}
 def pack(s,events):
  first=len(records);frames=[];starts=[];age=0;used=set()
  for duration,pose in s['frames']:
   starts.append(len(frames))
   cuts=sorted({age,age+duration}|{t for t in events if age<t<age+duration})
   for a,b in zip(cuts,cuts[1:]):
    voice=events.get(a,255)
    if a in events:used.add(a)
    frames.append([b-a,base+pose,voice])
   age+=duration
  assert used==set(events),('Cue outside sequence',events,s)
  loop=None if s['loop']is None else starts[s['loop']]
  clone=loop is not None and any(f[2]!=255 for f in frames[loop:])
  for i,(duration,pose,voice)in enumerate(frames):
   next_id=first+i+1 if i+1<len(frames)else 65535 if loop is None else first+(len(frames)if clone else loop)
   records.append(struct.pack('<BHHB',duration,pose,next_id,voice))
  if clone:
   for i,(duration,pose,_)in enumerate(frames[loop:]):
    next_id=first+len(frames)+i+1 if loop+i+1<len(frames)else first+len(frames)
    records.append(struct.pack('<BHHB',duration,pose,next_id,255))
  return first
 for fighter in roster:
  name=fighter.get('key',fighter['name'].lower());s=source[name]['intro']
  custom=cues.get(name,{}).get('intro')
  events={v['tick']:v['event']for v in custom}if custom is not None else{0:10}
  directory.append(pack(s,events))
  wins=source[name].get('victories',[source[name]['victory']]);assert len(wins)<=7
  counts.append(proof['fighters'].get(name,{}).get('random_choices',1))
  starts=[]
  for s in wins:
   events={0:31} # One terminal cancellation, even for a silent win.
   for cue in s.get('voice_cues',[]):
    clip=voices.get(cue['clip_sha256'])
    if voice_clips is not None:assert clip is not None,(name,cue)
    events[cue['tick']]=31 if clip is None else 32+clip
    assert events[cue['tick']]<255
   starts.append(pack(s,events))
  directory.extend(starts+[starts[0]]*(7-len(starts)))
  base+=len(json.loads((R/f'assets/resources/fighters/{name}/poses.json').read_text()))
 assert len(records)<65535 and len(directory)==18*8
 blob=struct.pack('<'+'H'*len(directory),*directory)+b''.join(records)
 macros=f'#define PRESENTATION_OFFSET {address}UL\n#define PRESENTATION_STRIDE 8\n#define PRESENTATION_DIRECTORY_BYTES {len(directory)*2}\n#define PRESENTATION_RANDOM_COUNTS '+','.join(map(str,counts))+'\n#define PRESENTATION_DIRECT_VOICES 1\n'
 (out/'presentation_assets.h').write_text(macros)
 (R/'fifo_display/presentation_data.h').write_text(macros.replace(f'#define PRESENTATION_OFFSET {address}UL\n','')+'#define PRESENTATION_RECORD_BYTES 6\n#ifndef __AVR__\nstatic const uint8_t presentation_data[]={'+','.join(map(str,blob))+'};\n#endif\n')
 return blob
