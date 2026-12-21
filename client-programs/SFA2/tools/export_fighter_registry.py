"""Build the fighter registry and canonical sequence-action attributes."""
import json,struct,os
from pathlib import Path
from bison_warps import add_warps
from mechanics_bank import append_taunt,append_air_throw,append_jump_seed,append_custom
R=Path(__file__).resolve().parents[1]

def alpha_bank(name,payload,combat,shots,attributes):
 alpha=json.loads((R/f'assets/resources/combat/alpha-{name}.json').read_text())
 profiles=[list(struct.unpack_from('<HH',payload,i*4)) for i in range(96)]
 frames=bytearray(payload[384:combat]);first=len(frames)//5
 records=[payload[p:p+31] for p in range(combat,shots,31)]
 remap=[]
 for raw in alpha['combat']:
  raw=bytes(raw)
  if raw not in records:records.append(raw)
  remap.append(records.index(raw))
 assert len(records)<256,(name,len(records))
 for pose,lift,dx,flags,shape in alpha['frames']:
  frames.extend(struct.pack('<BBbBB',pose,lift,dx,flags,remap[shape]))
 profiles.extend([[first+p,count] for p,count in alpha['profiles']])
 newcombat=392+len(frames);newshots=newcombat+len(records)*31
 shot_data=bytearray(payload[shots:])
 if name=='dhalsim':
  # Nine 256-entry timelines point to records within this same bank.
  for p in range(0,9*512,2):
   old=struct.unpack_from('<H',shot_data,p)[0]
   struct.pack_into('<H',shot_data,p,old+newshots-shots)
 result=b''.join(struct.pack('<HH',*p) for p in profiles)+frames+b''.join(records)+shot_data
 attrs=len(result);result+=attributes+bytes([0,48,255,0,255,1])*2
 assert len(result)<65536,(name,len(result))
 return result,newcombat,newshots,attrs
def generate(out,meta,sequence_offset,sequence_blob):
 roster=json.loads((R/'assets/fighters.json').read_text());definitions=[];banks=bytearray();pose=64
 for fighter in roster:
  name=fighter.get('key',fighter['name'].lower());n=len(json.loads((R/f'assets/resources/fighters/{name}/poses.json').read_text()))
  if os.environ.get('SFA2_FULL_ROSTER','0')!='1' and name in ('gen','rose','sodom','rolento'):
   # Preserve archive identity/pose numbering, but spend no permanent SPI RAM
   # on unavailable fighters. Native recovery can explicitly request all18.
   image=meta['fighter_projectiles'][fighter['name']]
   definitions.append([pose,0,0,0,0,0,image,fighter['engine'],fighter['voice'],fighter['high_shot_height'],fighter['low_shot_height']])
   pose+=n
   continue
  bank=frames=combat=shots=attrs=0
  cues={}
  if fighter['engine']:
   key=fighter['sequence'];s=json.loads((R/f'assets/resources/combat/{key}.json').read_text())
   payload=(R/f'assets/resources/combat/{key}.bin').read_bytes()
   assert len(s['profiles']) in (72,96), 'Unexpected sequence directory size'
   # Keep existing reaction IDs 51..71; extended moves occupy 72..95.
   # Normalize old banks here so the runtime keeps a constant frame offset.
   old_frame_offset=s['frame_offset']
   profiles=s['profiles']+[s['profiles'][0]]*(96-len(s['profiles']))
   payload=b''.join(struct.pack('<HH',*p) for p in profiles)+payload[old_frame_offset:]
   extra=384-old_frame_offset
   bank=sequence_offset+len(banks);frames,combat,shots=s['frame_offset']+extra,s['combat_offset']+extra,s['shot_offset']+extra;attrs=len(payload)
   if s.get('shot_record_bytes',19)==19:
    old=payload[shots:];assert len(old)%19==0
    payload=payload[:shots]+b''.join(old[n:n+19]+struct.pack('<hH',0,fighter['low_shot_height'] if 3<=n//19<6 else fighter['high_shot_height']) for n in range(0,len(old),19))
    attrs=len(payload)
   actions=json.loads((R/f'assets/{key}-actions.json').read_text());assert len(actions) in (72,96)
   actions.extend(dict(gain=0,cost=255,voice=255,level=0,shot=255,contacts=1) for _ in range(96-len(actions)))
   for move,action in enumerate(actions):
    assert not action['level']&16,(name,move,'Reserved voice-cue flag in source level')
    if 'voice_cues' in action:
     row=bytearray();entries=action['voice_cues'];assert 1<=len(entries)<=2
     previous=0
     for cue in entries:
      assert previous<cue['age']<=255 and 0<=cue['event']<23
      first,count=profiles[move];assert cue['age']<=count
      cue_pose=payload[384+(first+cue['age']-1)*5]
      poses=json.loads((R/f'assets/resources/fighters/{name}/poses.json').read_text())
      assert poses[cue_pose]['source_original_pose']==cue['original_pose'],(name,move,cue_pose,cue)
      row.extend([cue['age'],cue['event']]);previous=cue['age']
     action['level']|=16;cues[move]=row+bytes([0,255])*(2-len(entries))
   attributes=bytes(v[k] for v in actions for k in ('gain','cost','voice','level','shot','contacts'))
  else:
   # Ryu/Ken retain their original normal/special engine; this bank supplies
   # only the shared Alpha Counter playback path.
   payload=bytes(384);combat=shots=384;attributes=bytes(96*6)
  bank=sequence_offset+len(banks)
  payload,combat,shots,attrs=alpha_bank(name,payload,combat,shots,attributes)
  if cues:
   payload+=b''.join(cues.get(move,bytes([0,255,0,255])) for move in range(98))
   assert len(payload)<65536,(name,len(payload))
  if name=='m-bison':payload=add_warps(payload,combat,attrs)
  payload=append_jump_seed(name,append_air_throw(name,append_taunt(name,payload,attrs),attrs),attrs)
  payload=append_custom(name,payload,attrs)
  frames=392;banks.extend(payload)
  image=meta['fighter_projectiles'][fighter['name']]
  values=[pose,bank,frames,combat,shots,attrs,image,fighter['engine'],fighter['voice'],fighter['high_shot_height'],fighter['low_shot_height']]
  definitions.append(values);pose+=n
 packed=b''.join(struct.pack('<HIHHHHIBBBB',*d) for d in definitions)
 native='#ifndef __AVR__\nstatic const FighterDefinition fighter_definitions[]={'+','.join('{'+','.join(map(str,d))+'}' for d in definitions)+'};\nstatic const uint8_t sequence_bank_data[]={'+','.join(map(str,banks))+'};\n#endif\n#define FIGHTER_SEQUENCE_BASE '+str(sequence_offset)+'UL\n#define FIGHTER_COUNT '+str(len(roster))+'\n'
 (R/'fifo_display/fighter_registry_data.h').write_text(native)
 return bytes(banks),packed,definitions
