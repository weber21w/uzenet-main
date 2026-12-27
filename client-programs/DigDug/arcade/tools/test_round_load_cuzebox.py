#!/usr/bin/env python3
"""Compare linked loader state/HUD and isolated cycles with the previous ELF."""
from pathlib import Path
import argparse,hashlib,json
from cuzebox_session import launch
ROOT=Path(__file__).resolve().parents[2]
p=argparse.ArgumentParser(description=__doc__);p.add_argument('--elf',type=Path,default=ROOT/'arcade/game-128k/DIGDUG-arcade-128k.elf');p.add_argument('--baseline-elf',type=Path,default=ROOT/'arcade/game-128k/DIGDUG-arcade-128k-iter100.elf');p.add_argument('--emulator',type=Path,default=ROOT/'../../../cuzebox-ex/cuzebox');a=p.parse_args();sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
proof=ROOT/'arcade/generated/round-load-equivalence.json';host=json.loads(proof.read_text());assert host['passed']
probes=[(0,1,2),(1,1,255),(65535,19,3),(65536,31,7),(99999,254,0),(12345,255,4)]
areas=[('arcade_game_state',54),('arcade_enemies',88),('arcade_rocks',18),('arcade_inflate',8),('arcade_popup',5),('arcade_rock_popup',3),('arcade_life',4),('arcade_progress',4),('arcade_fruit',5),('vram',1008),('high_score',3)]
def check(elf):
 rows=[]
 with launch(a.emulator,elf.with_suffix('.uze'),elf) as s:
  for score,round,reserves in probes:
   s.command('LOAD_ROM WAIT '+str(elf.with_suffix('.uze').resolve()));s.mark_stack();s.boot_to_title();s.command('SET_INPUT 0 0 1600');s.write('arcade_requested_round',[round]);s.frames(16);s.run_to('ArcadeFrame')
   s.write('arcade_intro',[0]);g=s.memory('arcade_game_state',54);g[7]=round;g[9]=score&255;g[10]=(score>>8)&255;g[53]=(g[53]&251)|((score>>14)&4);g[13:17]=[17,34,0,0];g[19]=1;s.write('arcade_game_state',g);s.write('arcade_life',[0,99,reserves,31]);s.write('arcade_progress',[7|32|64,0,104,16])
   s.run_to('ArcadeLoadNextRound');regs=s.command('READ_REGS');s.command(f'WRITE_MEM IO 95 {regs["sreg"]&127}');before=s.command('READ_REGS');assert not before['sreg']&128
   after=s.step_out();assert after['regs'][1]==0 and not after['sreg']&128
   state=s.read_many(areas);g=state['arcade_game_state'];l=state['arcade_life'];value=g[9]+256*g[10]+(65536 if g[53]&4 else 0)
   assert value==score and l[2]==reserves and g[13:17]==[17,34,0,0]
   assert g[7]==(round+1)&255 and l[0]==(7 if round==255 else 3)
   if 'arcade_hud_pointers' in s.symbols:
    data=s.memory('arcade_hud_pointers',64);base=s.symbols['arcade_game_tiles']
    glyphs=[128+(data[n]+256*data[n+1]-base)//32 for n in range(0,64,2)]
    assert all(128<=v<256 for v in glyphs),(score,round,reserves,'Round load left invalid glyph pointers',glyphs)
    assert all(glyphs[c]==255 for c in (0,3,10,13,20,24,29,30,31))
    if round<255:assert glyphs[23]==208+min(9,reserves)
   rows.append(dict(score=score,round=round,reserves=reserves,cycles=(after['cycle']-before['cycle'])&0xffffffff,state=state))
 return rows
old=check(a.baseline_elf);new=check(a.elf);rows=[]
for before,after in zip(old,new):
 old_state=before['state'].copy();new_state=after['state'].copy()
 old_map=old_state.pop('vram');new_map=new_state.pop('vram')
 assert old_state==new_state and old_map[56:952]==new_map[56:952],(after['score'],after['round'],'native state/terrain differs')
 # UI initialization now rebuilds a fixed header; record cycle differences.
 # The round-byte overflow path keeps identical state; report its cycles too.
 rows.append(dict(score=after['score'],round=after['round'],reserves=after['reserves'],baseline_cycles=before['cycles'],cycles=after['cycles'],cycles_saved=before['cycles']-after['cycles'],state_sha256=hashlib.sha256(json.dumps(after['state'],sort_keys=True).encode()).hexdigest()))
result=dict(passed=True,elf_sha256=sha(a.elf),baseline_elf_sha256=sha(a.baseline_elf),emulator_sha256=sha(a.emulator),historical_host_equivalence_sha256=sha(proof),cases=rows,scope='Isolated linked loader; HUD placement intentionally differs; interrupts disabled for cycle/state comparison; normal runtime tested separately')
(a.elf.resolve().parent/'cuex-round-load.json').write_text(json.dumps(result,indent=2)+'\n');print('Linked round loader: PASS (6 score/round/reserve boundary cases; identical native state/terrain; fixed HUD checked separately; isolated cycle differences '+str([r['cycles_saved'] for r in rows])+' cycles)')
