#!/usr/bin/env python3
"""Check visual startup phases, title handoff and skip in official CUzeboxEx."""
import argparse,hashlib,json
from pathlib import Path
from cuzebox_session import launch
root=Path(__file__).resolve().parents[2]
p=argparse.ArgumentParser(description=__doc__)
p.add_argument('--elf',type=Path,default=root/'arcade/game-128k/DIGDUG-arcade-128k.elf')
p.add_argument('--emulator',type=Path,default=root/'../../../cuzebox-ex/cuzebox')
a=p.parse_args();b=a.elf.resolve().parent;rom=a.elf.with_suffix('.uze')
sha=lambda x:hashlib.sha256(x.read_bytes()).hexdigest()
result={'elf_sha256':sha(a.elf),'uze_sha256':sha(rom),'emulator_sha256':sha(a.emulator)}
with launch(a.emulator,rom,a.elf) as s:
    s.mark_stack();s.run_to('ArcadeBoot');s.frames(30);phases=[];captures=[]
    for phase in range(3):
        assert s.memory('arcade_intro')==[8] and s.memory('arcade_demo',3)[0]==phase
        assert s.memory('spritesOn')==[0]
        tiles=s.memory('vram',1008)
        if phase==0:assert len(set(tiles))>20
        elif phase==1:
            assert tiles[288:294]==[241,224,236,255,238,234],tiles[288:294]
            assert tiles[344:350]==[241,238,236,255,238,234]
            assert all(t==255 for n,t in enumerate(tiles) if n not in set(range(288,294))|set(range(344,350)))
        else:
            assert set(tiles)=={252,253,254,255}
            assert tiles[:5]==[252,253,253,253,252] and tiles[28:33]==[254,255,255,255,254]
        s.run_to('ProcessSprites');s.step_out();assert s.memory('free_tile_index')==[0]
        path=b/f'world-cuex-boot-{phase}.json';s.snapshot(path);captures.append(path.name)
        s.frames(2);s.command('SCREENSHOT '+str((b/f'boot-{phase}.png').resolve()))
        phases.append(phase)
        if phase<2:s.frames(58)
    s.boot_to_title(0)
    assert s.memory('spritesOn')==[1] and s.memory('namco_underruns')==[0]
    s.frames(16)
    assert s.memory('arcade_overruns')==[0] and s.memory('namco_underruns')==[0]
    result.update(s.stack_usage(),phases=phases,pixel_captures=captures,title_handoff=True)
for button in (8,4):  # Start and Select, real controller bits.
    with launch(a.emulator,rom,a.elf) as s:
        s.run_to('ArcadeBoot');s.frames(20);s.command(f'SET_INPUT 0 {button} 4');s.frames(12)
        assert s.memory('arcade_intro')[0]&128,'Skip failed or skipped into gameplay'
        assert s.memory('spritesOn')==[1]
        s.command('SET_INPUT 0 0 4');s.frames(8)
        s.command('SET_INPUT 0 8 2');s.frames(16)
        assert s.memory('arcade_intro')==[1] and s.memory('arcade_game_state',54)[7]==1
result['skip_buttons']=['Start','Select']
(b/'cuex-boot.json').write_text(json.dumps(result,indent=2)+'\n')
print('Visual boot: PASS '+json.dumps(result),flush=True)
