"""Run the original player update, retaining its shared zero-page scratch state."""
import json,sys
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'build/python'))
from py65.devices.mpu6502 import MPU
rom=list((ROOT/'build/characters/right-game.cpu').read_bytes())
ram=(ROOT/'build/tas/reference.ram').read_bytes()
prg=(ROOT/'assets/Gauntlet (USA).nes').read_bytes()[16:]
assert bytes(rom[0x8000:0xa000])==prg[8192:16384]
def player_update(tick,hero=None,repair_selector=False,slot=62,frame=None,kind=None,hp=None):
 mem=rom.copy();mem[:2048]=ram[tick*2048:(tick+1)*2048]
 if hero is not None:mem[0xa6]=hero
 if frame is not None:mem[5]=frame
 if kind is not None:mem[0x400+slot]=kind
 if hp is not None:mem[0x580+slot]=hp
 m=MPU(memory=mem);m.pc=0xc49a;m.x=0;m.sp=0xfd;calls=[]
 for _ in range(30000):
  if m.pc==0xc4b6:return dict(x=mem[0x480]*2+(mem[0x23]>>7),y=mem[0x500]*2+(mem[0x21]>>7),kind=mem[0x400+slot],hp=mem[0x580+slot],flags=mem[15],cooldown=mem[0x600],calls=calls)
  if m.pc==0x815f:
   calls.append(dict(slot=m.y,selector=mem[0x73]))
   if repair_selector:mem[0x73]=0
  m.step()
 raise AssertionError(hex(m.pc))
cases=[player_update(tick) for tick in (395,396,397)]
assert [c['x'] for c in cases]==[32,32,35]
assert all(c['kind']==0 for c in cases)
assert cases[0]['calls']==[dict(slot=62,selector=128)]
control=player_update(395,repair_selector=True)
assert (control['kind'],control['hp'])==(19,2)
heroes=[player_update(395,hero) for hero in range(4)]
assert all(c['kind']==0 and c['calls']==cases[0]['calls'] for c in heroes)
report=dict(passed=True,updates=[396,397,398],cases=cases,base_hero_contact_cases=heroes,selector_repair_control=control,scope='Real player pickup/movement/melee code through $c4b6, no drawing or combat stubs. Idle center probe leaves $73=$80, so zero-page indexing selects melee entry zero. Tests ordinary grunt contact; other scratch-state paths and generator contact are not generalized here.')
(ROOT/'build/melee398-reference.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))

walking=[dict(update=tick+1,**player_update(tick,slot=88)) for tick in (409,410,411,414,415,416)]
assert [c['y'] for c in walking]==[336,336,333,328,328,325]
assert [c['flags'] for c in walking]==[128,128,32,128,128,32]
assert walking[3]['calls']==[dict(slot=88,selector=128)] and walking[3]['kind']==0
walking_report=dict(passed=True,cases=walking,scope='Original full player updates: movement replaces melee flag $80 with walking flag $20, allowing a fresh contact attack before the previous animation would expire.')
(ROOT/'build/walking417-reference.json').write_text(json.dumps(walking_report,indent=2)+'\n')
print('Walking/contact original-ROM regression passed')

# Continuous contact keeps the melee flag until nine two-update stages expire.
# These snapshots retain original scratch state and the neighboring live grunts.
blocked=[dict(update=tick+1,**player_update(tick,slot=31)) for tick in range(658,679)]
assert [(c['update'],c['calls'][0]['slot']) for c in blocked if c['calls']]==[(659,30),(677,31)]
assert all(c['kind']==19 and c['hp']==3 for c in blocked[:18])
assert all((c['x'],c['y'])==(337,224) for c in blocked[:20])
assert (blocked[20]['x'],blocked[20]['y'])==(337,221)
assert rom[0x8b8d:0x8b95]==[2,2,2,2,1,1,1,1]
assert rom[0x8fa8:0x8fb1]==[1,3,3,3,3,3,1,1,0]
repeat_report=dict(passed=True,base_class_stage_ticks=rom[0x8b8d:0x8b91],
                  melee_cycle_ticks=18,cases=blocked,
                  scope='Original full player updates during continuous blocked contact; base-class timing table and nine-stage animation table verified against ROM.')
(ROOT/'build/melee673-reference.json').write_text(json.dumps(repeat_report,indent=2)+'\n')
print('Repeated blocked melee original-ROM regression passed')

generators=[]
for hero in range(4):
 for phase in (0,1):
  for family in (0x1c,0x1f,0x22):
   for strength in (1,2,3):
    result=player_update(700,hero,slot=25,frame=phase,kind=family+strength-1,hp=strength)
    damage=3-phase
    assert result['calls']==[dict(slot=25,selector=128)]
    assert result['kind']==(0 if strength<=damage else family+strength-damage-1)
    if strength>damage:assert result['hp']==strength-damage
    generators.append(dict(hero=hero,phase=phase,family=family,strength=strength,**result))
approach=[player_update(t,slot=25) for t in (700,701,702)]
assert [c['y'] for c in approach]==[160,160,157] and all(c['kind']==0 for c in approach)
control=player_update(700,repair_selector=True,slot=25)
assert (control['kind'],control['hp'])==(30,2)
(ROOT/'build/generator703-reference.json').write_text(json.dumps(dict(passed=True,cases=generators,updates_701_703=approach,selector_repair_control=control,scope='Full original player update; inherited solo scratch selector, four base heroes, three generator families/strengths, both video-frame parities. Upgrades and multiplayer scratch state not certified.'),indent=2)+'\n')
print('Generator melee original-ROM regression passed:',len(generators))
