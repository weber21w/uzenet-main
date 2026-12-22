"""Measure cadence by executing the supplied 7800 ROM's footstep routine.

A deliberately small instruction runner covers this leaf and traps its two
sound-service calls. It reads machine instructions, not the translated C.
"""
from pathlib import Path
import json
ROOT=Path(__file__).resolve().parents[1]
rom=(ROOT/'assets/Joust (USA).bin').read_bytes()
start=rom.find(bytes.fromhex('bd fc 1f f0'))+0x8000
assert start>=0x8000
results=[]
for velocity in (1,2,3,4,-1,-2,-3,-4):
 m=bytearray(65536);m[0x8000:]=rom;m[0x22bd]=velocity&255
 hits=[]
 for tick in range(600):
  pc=start;a=0;c=z=n=False;calls=[]
  def flags(v):return v==0,bool(v&128)
  for instruction in range(100):
   op=m[pc];pc+=1
   if op in (0xbd,0x9d,0xde,0xfe,0x20):
    address=m[pc]|m[pc+1]<<8;pc+=2
    if op==0xbd:a=m[address];z,n=flags(a)
    elif op==0x9d:m[address]=a
    elif op in (0xde,0xfe):m[address]=(m[address]+(1 if op==0xfe else -1))&255;z,n=flags(m[address])
    else:calls.append((address,a))
   elif op in (0xf0,0xd0,0x30,0x90):
    delta=m[pc];pc+=1
    if {0xf0:z,0xd0:not z,0x30:n,0x90:not c}[op]:pc+=delta if delta<128 else delta-256
   elif op in (0xa9,0x49,0x69,0xc9):
    v=m[pc];pc+=1
    if op==0xa9:a=v;z,n=flags(a)
    elif op==0x49:a^=v;z,n=flags(a)
    elif op==0x69:
     total=a+v+int(c);a=total&255;c=total>255;z,n=flags(a)
    else:c=a>=v;z,n=flags((a-v)&255)
   elif op==0x18:c=False
   elif op==0x60:break
   else:raise AssertionError((hex(pc-1),hex(op)))
  else:raise AssertionError('routine did not return')
  if calls:
   assert len(calls)==2 and all(sound==6 for _,sound in calls),calls
   hits.append(tick)
 gaps=sorted(set(b-a for a,b in zip(hits,hits[1:])))
 assert gaps==[{1:8,2:4,3:3,4:2}[abs(velocity)]],(velocity,gaps)
 results.append(dict(velocity=velocity,ticks_between_sounds=gaps[0],sounds_per_second=30/gaps[0],sound_events_in_20_seconds=len(hits)))
report=dict(reference='Supplied 7800 ROM machine instructions',routine_address=hex(start),gameplay_hz=30,cases=results,maximum_individual_rate_hz=15,sound_timing_changed=False)
out=ROOT/'default/native/footstep-cadence60.json';out.write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report))
