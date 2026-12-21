"""Replay original air-throw scripts and physics through the linked AVR code.

The source's world/camera corrections are external to character handlers.
The port retains its scaled arena policy; intrinsic physics, nodes, per-victim
attachments, release/impact timing, and tech launch tables are tested apart.
"""
import argparse,hashlib,json,struct
from pathlib import Path
from mechanics_avr_model import MechanicsAVR
from air_throw_reference import word
R=Path(__file__).resolve().parents[1];p=argparse.ArgumentParser(description=__doc__)
p.add_argument('--build',type=Path,required=True);folder=p.parse_args().build.resolve()
m=MechanicsAVR(folder);source=json.loads((R/'assets/resources/combat/air-throws.json').read_text())
roster=json.loads((R/'assets/fighters.json').read_text());cases=updates=0;max_stack=0
for name,record in source['fighters'].items():
 identity=next(i for i,f in enumerate(roster) if f.get('key',f['name'].lower())==name)
 pcs=sorted(map(int,record['nodes']));indices={pc:i for i,pc in enumerate(pcs)}
 for capture in sorted((R/'build/missing-mechanics/reference').glob('air-'+name+'-seeded-v5-*')):
  plan=json.loads((capture/'plan.json').read_text());period=plan['period']
  from import_air_throws import ORIGINAL_IDS
  victim_identity=ORIGINAL_IDS.index(plan.get('victim_original_id') or 0)
  data=(capture/'frames.bin').read_bytes();elig=(capture/'eligibility.bin').read_bytes()
  handlers=(capture/'handler.bin').read_bytes()
  assert len(data)==len(plan['cases'])*period*576
  for case in range(len(plan['cases'])):
   rows=[data[t*576:(t+1)*576] for t in range(case*period,(case+1)*period)]
   active=[t for t,r in enumerate(rows) if r[9]==4]
   if not active:continue
   first=active[0];a0=rows[first][4:260];b0=rows[first][260:516]
   variants=[(0,False),(1,True)] if capture.name.endswith('-up') else [(case&1,bool(case&1))]
   for slot,mirror in variants:
    other=slot^1;m.match(identity,slot)
    if victim_identity:
     m.val('game_player' if other==0 else 'game_opponent',victim_identity if other==0 or victim_identity>=3 else (victim_identity+2)%3)
     m.call('FighterSelect');m.call('Round');m.val('game',0,1,26)
    m.call('TauntRead',slot,10,m.sym['walk_cache']+176,2)
    bank=m.num('walk_cache',2,176);assert bank
    state=bytearray(14);h=word(a0,76)*256-int.from_bytes(a0[11:14],'little')
    vx,vy,ax,ay=struct.unpack_from('<hhhh',a0,50)
    if mirror:vx=-vx;ax=-ax
    struct.pack_into('<hhHBBBB',state,4,ax,ay,bank,indices[word(a0,26)],a0[7],a0[44],a0[30])
    m.put('game',state,103+slot*14)
    m.put('game',struct.pack('<hhhHB',h,vy,vx,4096,0),83+slot*9)
    m.val('game',20,1,slot*10+2);m.val('game',0,1,slot*10+3)
    face=(0 if a0[19]&64 else 1)^mirror;m.val('game',face,1,slot*10+4)
    m.val('game',184,2,slot*10);m.val('game',21,1,other*10+2)
    m.val('game',64,1,144)
    m.call('ThrowAdvance',slot)
    for t in range(first+1,active[-1]+2):
     row=rows[t];a=row[4:260];b=row[260:516];global_t=case*period+t
     if not b[183] and not m.num('game',1,144)&2 and m.num('game',1,other*10+2)==21:
      m.call('ThrowEscape',other,64,2)
      assert m.num('game',1,144)&2,(capture.name,case,t,'tech window')
     if elig[global_t*2+1]:
      m.call('ThrowAdvance',slot);updates+=1;max_stack=max(max_stack,m.peak)
     still=m.num('game',1,slot*10+2)==20
     assert still==(a[5]==4),(capture.name,case,slot,mirror,t,'active',a[5:8].hex())
     assert m.num('game',1,other*10+5)==word(b,62),(capture.name,case,t,'damage',m.num('game',1,other*10+5),word(b,62))
     if not still:break
     expected=[indices[word(a,26)],a[7],a[44],a[30]]
     # Grip timer is no longer read after its phase, but remains canonical.
     got=list(m.get('game',4,113+slot*14));assert got==expected,(capture.name,case,slot,mirror,t,'phase',got,expected)
     got_air=struct.unpack('<hhhHB',m.get('game',9,83+slot*9))
     expected_h=word(a,76)*256-int.from_bytes(a[11:14],'little')
     expected_v=struct.unpack_from('<hhhh',a,50)
     assert got_air[:3]==(expected_h,expected_v[1],(-1 if mirror else 1)*expected_v[0]),(capture.name,case,slot,mirror,t,'physics',got_air,expected_h,expected_v)
     acceleration=struct.unpack('<hh',m.get('game',4,107+slot*14))
     assert acceleration==((-1 if mirror else 1)*expected_v[2],expected_v[3]),(capture.name,case,t,'acceleration',acceleration,expected_v)
     node=record['nodes'][str(word(a,26))]
     assert m.call('GamePose',slot)==m.meta['fighter_registry'][identity][0]+node['pose'],(name,t,'pose')
     assert m.get('super_combat',31,slot*31).hex()==node['combat'],(name,t,'combat')
     if b[5]==6:
      assert m.num('game',1,other*10+2)==21
      attachment=node['attachments'][victim_identity]
      assert m.num('game',1,other*10+3)==attachment[3]>>2
      assert m.num('game',1,other*10+8)==bool(attachment[2]&128)
     elif m.num('game',1,other*10+2) in (7,14):
      assert m.num('game',1,113+other*14)==128
      if rows[t-1][260+5]==6:
       assert m.num('game',2,85+other*9)==int.from_bytes(b[56:58],'little'),(capture.name,case,t,'victim gravity')
    cases+=1
 print(name,'linked AVR phase/physics replays passed',flush=True)
# Acquisition uses naturally entered jumps for every air-throw user. Keep
# the fixture opponent inside the original rectangle without changing the
# thrower's real jump state (sequenced jumps use G_SUPER, not G_JUMP).
for identity in (1,3,4,6,8):
 for slot in (0,1):
  for face in (0,1):
   for direction in (0,64,128):
    m.match(identity,slot,face);other=slot^1
    inputs=[16,16];inputs[slot]|=direction;m.call('GameStep',*inputs)
    for age in range(1,24):m.call('GameStep',0,0)
    assert m.num('game',1,slot*10+2)==(4 if identity==1 else 19)
    m.call('TauntRead',slot,10,m.sym['walk_cache']+176,2);bank=m.num('walk_cache',2,176)
    m.call('SequenceRead',slot,bank,m.sym['walk_cache']+64,54)
    dx=int.from_bytes(m.get('walk_cache',1,64),'little',signed=True)
    if not face:dx=-dx
    x=184+((dx*25+16)>>5)
    m.val('game',184,2,slot*10);m.val('game',x,2,other*10)
    facing=m.num('game',1,slot*10+4)
    relative=0 if not direction else 1 if (direction==128)==(facing==0) else 2
    seed=struct.unpack('<hhhhhh',m.get('walk_cache',12,82+relative*12));h=0;vx,vy,ax,ay=seed[2:]
    for age in range(seed[0],24):h+=vy;vx+=ax;vy+=ay
    dy=int.from_bytes(m.get('walk_cache',1,66),'little',signed=True)
    m.val('game',max(1,round(((h>>8)+dy)*5/7)),1,other*10+6)
    inputs=[0,0];inputs[slot]=2;m.call('GameStep',*inputs)
    assert m.num('game',1,slot*10+2)==20,(identity,slot,face,direction,'scheduled acquisition',list(m.get('game',20)))
    assert m.num('game',1,other*10+2)==21
    # Incoming damage after release can interrupt the thrower. The global
    # air-throw selector must be retired with that state transition.
    m.val('game',14,1,other*10+2)
    assert m.call('Invulnerable',m.sym['game']+slot*10)==0
    m.call('State',m.sym['game']+slot*10,5)
    assert not m.num('game',1,144)&64
    cases+=1
# Exact signed 8.8 velocity/acceleration and fractional movement, including
# Bison's increasing horizontal launch speed and both mirrored directions.
for name,record in source['fighters'].items():
 for tech in (False,True):
  for face in (0,1):
   m.match(0);vx,ax,vy,ay=[426,0,1344,-63] if tech else record['launch_velocity']
   if face:vx=-vx;ax=-ax
   h=12000;fraction=4096
   m.put('game',struct.pack('<ihhHBBBB',h,vy,vx,fraction,128,0,not tech,2),103)
   m.val('game',ax,2,87);m.val('game',ay,2,85)
   for age in range(60):
    expected_dx=(fraction+vx*25)>>13;fraction=(fraction+vx*25)&8191
    h=max(0,h+vy);vx=(vx+ax+32768)%65536-32768;vy=(vy+ay+32768)%65536-32768
    got=m.call('ReactionAdvance',m.sym['game']+103)&255
    assert got==expected_dx&255,(name,tech,face,age,'reaction displacement',got,expected_dx)
    assert struct.unpack('<ihhH',m.get('game',10,103))==(h,vy,vx,fraction)
    updates+=1
   m.call('ReactionBounce',m.sym['game']+103);assert m.num('game',1,113)==0
   cases+=1
report=dict(passed=True,cases=cases,AVR_updates=updates,maximum_function_stack_bytes=max_stack,
 original_phase_scripts_physics_and_per_victim_attachment_tables=True,both_slots_and_facings=True,
 real_game_step_acquisition=True,tech_damage_and_launch=True,only_raw_SPI_substituted=True,
 hardware_tested=False,code_sha256=hashlib.sha256((folder/'SFA2-walk.bin').read_bytes()).hexdigest())
(folder/'air-throws-avr-checks.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report))
