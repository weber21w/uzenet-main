#!/usr/bin/env python3
"""Run complete production hunting logic against unarmed and armed originals."""
import ctypes as C,hashlib,json,tempfile
from pathlib import Path
from hunt_host import compile_hunt,ROOT
from verify_hunt_spawn import Animal
from verify_hunt_projectile import Shot
from verify_hunt_hunter import Hunter

def main():
 blob=(ROOT/'data/generated/runtime/UZEBLOB.BIN').read_bytes();data=(C.c_uint8*len(blob)).from_buffer_copy(blob)
 reports=[]
 with tempfile.TemporaryDirectory() as d:
  lib=compile_hunt(d);byte=C.POINTER(C.c_uint8)
  lib.start.argtypes=[byte,byte,C.c_uint16,C.c_uint8,C.c_uint8,C.c_uint16]
  lib.step.argtypes=[C.c_uint8];lib.get.argtypes=[C.POINTER(Animal),byte,C.POINTER(Shot),C.POINTER(C.c_uint16)]
  for filename in ('hunt_original.json','hunt_armed_original.json','hunt_moving_original.json'):
   game=json.loads((ROOT/'tests/fixtures'/filename).read_text());seed=game['seed'];fires=set(game.get('fire_ticks',[]));ammo=game['ticks'][0]['ammo'];inputs=dict(game.get('input_ticks',[(t,32) for t in fires]))
   lib.start(data,(C.c_uint8*5).from_buffer_copy(bytes.fromhex(seed['basic'])),seed['timer'],0,4,ammo)
   for tick in game['ticks']:
    actors=(Animal*2)();rng=(C.c_uint8*6)();shot=Shot();numbers=(C.c_uint16*3)();lib.get(actors,rng,C.byref(shot),numbers)
    context=(filename,tick['tick'])
    assert bytes(rng).hex()==tick['rng'],(context,'rng',bytes(rng).hex(),tick['rng'],list(numbers),(shot.x,shot.y,shot.active),[(a.active,a.species,a.x,a.y,a.dx,a.dy,a.move_countdown,a.retry_countdown) for a in actors],tick['score'])
    raw=bytes.fromhex(tick['actor_state_edf7_ee3d'])
    def u(address,index=0):return raw[address-0xedf7+index]
    def word(address,index=0):return int.from_bytes(bytes((u(address,index),u(address+2,index))),'little',signed=True)
    assert list(numbers)==[tick['ammo'],tick['score'],u(0xedfa)],(context,'ammo/meat/kills',list(numbers),tick['ammo'],tick['score'],u(0xedfa))
    assert shot.active==u(0xedf7)>>7,(context,'projectile status',shot.active,u(0xedf7))
    if shot.active:
     expected=(int.from_bytes(raw[0x41:0x43],'little',signed=True),int.from_bytes(raw[0x43:0x45],'little',signed=True),u(0xee3c))
     # The packed observation starts at EDF7: EE38 is offset41(hex).
     assert (shot.x,shot.y,shot.direction)==expected,(context,'projectile position',(shot.x,shot.y,shot.direction),expected)
    for i,a in enumerate(actors):
     active=u(0xee0d,i)<128;count=a.move_countdown if a.active else a.retry_countdown
     assert (bool(a.active),count)==(active,u(0xee2d,i)),(context,i,'active/count',a.active,count,active,u(0xee2d,i))
     if active:
      actual=(a.species,a.x,a.y,a.dx,a.dy,a.frame,a.move_period,a.flip)
      expected=(u(0xee0d,i),word(0xee0f,i),word(0xee13,i),word(0xee1f,i),word(0xee23,i),u(0xee29,i),u(0xee27,i),u(0xee2b,i)>>7)
      assert actual==expected,(context,i,actual,expected)
    h=Hunter();lib.get_hunter(C.byref(h))
    actual=(h.x,h.y,h.aim,h.turns,h.turn,h.walking,h.period,h.poll_count,h.move_count,h.phase,h.escape)
    expected=(int.from_bytes(raw[6:8],'little'),int.from_bytes(raw[8:10],'little'),u(0xee05),u(0xee06),C.c_int8(u(0xee07)).value,int(bool(u(0xee08)&128)),u(0xee09),u(0xee0a),u(0xee0b),u(0xee0c),u(0xedf8))
    assert actual==expected,(context,'hunter controls',actual,expected)
    if 'hgr_sha256' in tick:
     hgr=(C.c_uint8*7680)();lib.get_hgr(hgr)
     assert hashlib.sha256(bytes(hgr)).hexdigest()==tick['hgr_sha256'],(context,'HGR pixels')
    lib.step(inputs.get(tick['tick'],0))
   lib.get(actors,rng,C.byref(shot),numbers)
   assert bytes(rng).hex()==game['exit']['state'].lower(),(filename,'exit RNG')
   reports.append({'fixture':filename,'ticks':len(game['ticks']),'hgr_screens_compared':sum('hgr_sha256' in t for t in game['ticks']),'accepted_shots':len(fires),'ammo':numbers[0],'raw_meat':numbers[1],'kills':numbers[2]})
 report={'status':'PASS','runs':reports,'later_state_or_rng_injections':0,'scope':'Continuous original logical tick/controls/walking/actor/projectile/ammo/kill/RNG replay from one initial seed each; field/input timing remains separate'}
 (ROOT/'tests/results/hunt_replay_native.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
if __name__=='__main__':main()
