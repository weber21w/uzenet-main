#!/usr/bin/env python3
"""Extract the exact D430 scenery bytes and the engine's region/height tables."""
import hashlib,json
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
def main():
 raw=(ROOT/'reference/recovered/hunt_lc_d000_ffff.bin').read_bytes();blob=bytearray();entries=[]
 for i in range(7,22):
  j=0x430+2*i;p=0x430+raw[j]+256*(raw[j+1]&63);w,h=raw[p:p+2]
  assert w==6
  entries.append({'id':i-7,'offset':len(blob),'height':h,'source_address':p+0xd000})
  blob+=raw[p+2:p+2+w*h]
 corpses=[]
 for i in range(1,7):
  j=0x430+2*i;p=0x430+raw[j]+256*(raw[j+1]&63);w,h=raw[p:p+2]
  corpses.append({'id':i-1,'offset':len(blob),'width_bytes':w,'height':h,'source_address':p+0xd000})
  blob+=raw[p+2:p+2+w*h]
 out=ROOT/'data/generated/hunting';out.mkdir(exist_ok=True)
 (out/'hunt_scenery.bin').write_bytes(blob)
 s='/* Exact LC D430 scenery, images 40..54 (bank records7..21). */\n'
 s+='static const uint8_t scenery_heights[15] PROGMEM={'+','.join(str(e['height']) for e in entries)+'};\n'
 s+='static const uint16_t scenery_offsets[15] PROGMEM={'+','.join(str(e['offset']) for e in entries)+'};\n'
 s+='static const uint16_t corpse_offsets[6] PROGMEM={'+','.join(str(e['offset']) for e in corpses)+'};\n'
 s+='static const uint8_t scenery_regions[30] PROGMEM={'+','.join(str(v) for v in raw[0x104a:0x1068])+'};\n'
 (out/'hunt_scenery.inc').write_text(s)
 (out/'hunt_scenery.json').write_text(json.dumps({'source_sha256':hashlib.sha256(raw).hexdigest(),'blob_sha256':hashlib.sha256(blob).hexdigest(),'entries':entries,'corpses':corpses},indent=2)+'\n')
 print('Exact hunt scenery:',len(blob),'bytes,',len(entries),'sprites')
if __name__=='__main__':main()
