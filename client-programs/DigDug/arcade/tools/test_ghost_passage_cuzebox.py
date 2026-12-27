#!/usr/bin/env python3
"""Compare/timestamp linked ghost re-entry for every tunnel-corner combination."""
import argparse
import hashlib
import json
from pathlib import Path
import re
from cuzebox_session import launch

root=Path(__file__).resolve().parents[2]
p=argparse.ArgumentParser(description=__doc__)
p.add_argument('--elf',type=Path,default=root/'arcade/game-128k/DIGDUG-arcade-128k.elf')
p.add_argument('--baseline',type=Path,default=root/'arcade/game-128k/DIGDUG-arcade-128k-iter84.elf')
p.add_argument('--emulator',type=Path,default=root/'../../../cuzebox-ex/cuzebox')
a=p.parse_args()
source=(root/'arcade/reference/digdug-decomp/src/video.rs').read_text()
table=source.split('pub const TILEADDR',1)[1].split('= [',1)[1].split('];',1)[0]
addresses=[0x8000+int(v) for v in re.findall(r'\d+',table)]
corners=[addresses.index(address) for address in (0x8230,0x8210,0x8231,0x8211)]

def check(elf):
    result=dict(elf_sha256=hashlib.sha256(elf.read_bytes()).hexdigest(),cases=[])
    with launch(a.emulator,elf.with_suffix('.uze'),elf) as s:
        s.mark_stack();s.boot_to_title()
        s.command('SET_INPUT 0 0 300')
        s.write('arcade_requested_round',[1]);s.frames(16);s.run_to('ArcadeFrame')
        assert s.memory('arcade_load_state')==[0]
        s.write('arcade_intro',[0]);s.write('arcade_life',[0,0,2,128])
        s.write('arcade_progress',[128,0,104,16]);s.write('arcade_sound_ram',[0,0]);s.write('arcade_old_pad',[0,0])
        for mask in range(16):
            s.run_to('ArcadeEnemyStep')
            g=[0]*54
            for key,value in {0:113,1:128,5:16,7:1,28:255}.items():g[key]=value
            enemies=[0]*88
            for slot in range(8):enemies[slot*11+2]=128
            enemies[:11]=[2,0,0,113,128,0,0,0,0,0,0]
            vram=[142]*1008
            for bit,cell in enumerate(corners):vram[cell]=140 if mask&(1<<bit) else 142
            s.write('arcade_game_state',g);s.write('arcade_enemies',enemies);s.write('vram',vram)
            s.command('WRITE_REG R24 0')
            registers=s.command('READ_REGS')
            s.command(f'WRITE_MEM IO 95 {registers["sreg"]&127}')
            before=s.command('READ_REGS');assert not before['sreg']&128
            after=s.step_out()
            got=s.read_many([('arcade_game_state',54),('arcade_enemies',88),('vram',1008)])
            assert got['vram']==vram,'Ghost reads changed terrain'
            assert got['arcade_enemies'][0]&2==(0 if mask==15 else 2)
            assert after['regs'][1]==0
            result['cases'].append(dict(open_corners=mask,cycles=(after['cycle']-before['cycle'])&0xffffffff,
                                        game_state=got['arcade_game_state'],enemies=got['arcade_enemies']))
            s.command(f'WRITE_MEM IO 95 {registers["sreg"]}')
        result.update(s.stack_usage())
    return result

result=check(a.elf);result['baseline']=check(a.baseline)
for old,new in zip(result['baseline']['cases'],result['cases']):
    assert old['open_corners']==new['open_corners']
    assert old['game_state']==new['game_state'] and old['enemies']==new['enemies'],new['open_corners']
    new['baseline_cycles']=old['cycles'];new['cycles_saved']=old['cycles']-new['cycles']
    assert new['cycles_saved']>0,(old['open_corners'],old['cycles'],new['cycles'])
result.update(passed=True,emulator_sha256=hashlib.sha256(a.emulator.read_bytes()).hexdigest(),
              scope='Isolated ghost re-entry at fixed player/ghost position; interrupts disabled only for cycle measurement')
(a.elf.parent/'cuex-ghost-passage.json').write_text(json.dumps(result,indent=2)+'\n')
print('AVR ghost passage: PASS (all 16 corner combinations, complete actor/globals parity, VRAM and ABI guards)')
for mask in (0,15):
    row=result['cases'][mask]
    print(f'Open-corner mask {mask}: {row["baseline_cycles"]} -> {row["cycles"]} cycles ({row["cycles_saved"]} saved)')
