#!/usr/bin/env python3
"""Decode the two49-byte TOMB.SEQ record positions on each original disk."""
import hashlib,json,re,struct
from pathlib import Path
from applesoft_float import encode
ROOT=Path(__file__).resolve().parents[1]
def main():
 out=ROOT/'data/generated/graves';out.mkdir(parents=True,exist_ok=True);data=bytearray();records=[]
 for side in (1,2):
  source=ROOT/f'reference/extracted/side{side}/TOMB.SEQ';raw=source.read_bytes()
  data+=raw
  for slot in (0,1):
   fields=[s.decode('ascii') for s in bytes(b&127 for b in raw[slot*49:]).split(b'\r')[:4]]
   def number(s):
    m=re.match(r'^\s*([+-]?(?:\d+(?:\.\d*)?|\.\d+))',s);return float(m[1]) if m else 0
   route=int(number(fields[0]));remaining=encode(number(fields[1]));name=fields[2][:9];epitaph=fields[3][:29]
   
   records.append({'side':side,'slot':slot,'route':route,'remaining':remaining.hex(),'name':name,'epitaph':epitaph,'source_sha256':hashlib.sha256(raw).hexdigest()})
 (out/'graves.bin').write_bytes(data)
 (out/'graves_native.inc').write_text('/* Native oracle defaults only; AVR reads these bytes from the appended payload. */\nstatic const uint8_t grave_defaults[512]={'+','.join(str(b) for b in data)+'};\n')
 (out/'manifest.json').write_text(json.dumps({'record_bytes':47,'file_bytes':256,'stored_file_bytes':512,'records':records,'source':'TOMB.LIB50100 and OREGON29004/FLIP50030: independent reads from offsets0 and49; VAL numeric prefixes'},indent=2)+'\n')
 print('Original graves:',len(records),'records,',len(data),'payload bytes')
if __name__=='__main__':main()
