#!/usr/bin/env python3
"""Check title/attract cycling and original-ROM demo command tapes in CUzeboxEx."""
import argparse
import hashlib
import json
from pathlib import Path
from cuzebox_session import launch
root=Path(__file__).resolve().parents[2]
parser=argparse.ArgumentParser(description=__doc__)
parser.add_argument('--elf',type=Path,default=root/'arcade/game-128k/DIGDUG-arcade-128k.elf')
parser.add_argument('--emulator',type=Path,default=root/'../../../cuzebox-ex/cuzebox')
args=parser.parse_args();build=args.elf.resolve().parent;rom=args.elf.with_suffix('.uze')
vector_path=root/'arcade/generated/frontend-vectors.json';vectors=json.loads(vector_path.read_text())
assert {c['alternate'] for c in vectors}=={0,2} and all(len(c['fields'])>=64 for c in vectors)
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
result={'elf_sha256':sha(args.elf),'uze_sha256':sha(rom),'emulator_sha256':sha(args.emulator),
        'vector_sha256':sha(vector_path)}
with launch(args.emulator,rom,args.elf) as s:
    s.mark_stack();s.boot_to_title();captures=[]
    def state():return s.memory('arcade_game_state',54)
    def bank():return int.from_bytes(bytes(s.memory('tile_table_lo',2)),'little')
    def health():
        assert s.memory('arcade_overruns')==[0] and s.memory('namco_underruns')==[0],('health',s.memory('arcade_overruns'),s.memory('namco_underruns'))
    def prepare():
        s.command('SET_INPUT 0 0 1600');s.write('arcade_requested_round',[1]);s.frames(16)
        assert s.memory('arcade_load_state')==[0] and s.memory('arcade_requested_round')==[0]
        s.run_to('ArcadeFrame');s.write('arcade_intro',[0]);s.write('arcade_life',[0,0,2,0])
        a=state();a[5]&=223;s.write('arcade_game_state',a);s.write('arcade_sound_ram',[0,0]);health()
    def capture(label):
        s.run_to('ProcessSprites');s.step_out()
        phase=s.memory('sync_phase')[0];pulse=s.memory('sync_pulse')[0]
        assert not phase or pulse>253-s.memory('first_render_line')[0]
        assert s.memory('free_tile_index')[0]<=56
        path=build/f'world-cuex-frontend-{label}.json';s.snapshot(path);captures.append(path.name)
    def start():
        s.run_to('ArcadeFrame');s.write('joypad1_status_lo',[8,0]);s.write('arcade_old_pad',[0,0]);s.step_out();s.frames(16)
        assert s.memory('arcade_intro')==[1] and s.memory('arcade_life',4)[2]==2 and state()[7]==1
    def start_to_title():
        s.run_to('ArcadeFrame');s.write('joypad1_status_lo',[8,0]);s.write('arcade_old_pad',[0,0]);s.step_out();s.frames(16)
        assert (s.memory('arcade_intro')[0]&128) and s.memory('arcade_load_state')==[0]

    prepare();s.write('arcade_load_state',[4]);s.step_out();s.frames(8)
    assert s.memory('arcade_intro')[0]&128 and s.memory('arcade_camera_y')==[8]
    assert bank()==s.symbols['arcade_title_tiles']
    capture('title');assert s.memory('free_tile_index')==[0]
    s.frames(260);assert s.memory('arcade_intro')[0]&16
    tutorial=False
    for waited in range(0,2400,8):
        mode=s.memory('arcade_intro')[0];tutorial|=bool(mode&32)
        if mode&64:break
        s.frames(8)
    assert tutorial and s.memory('arcade_intro')[0]&64
    a=state();assert a[7]==3 and a[53]&3==2 and a[28]==124
    result.update(idle_sequence_observed_fields=waited,tutorial_seen_before_demo=tutorial)
    ticks=0
    for alternate in (0,2):
        prepare();s.write('arcade_intro',[128|alternate]);s.write('arcade_load_state',[5]);s.step_out()
        case=next(c for c in vectors if c['alternate']==alternate)
        for index in range(64):
            s.run_to('ArcadeDemoStep');s.step_out()
            assert s.memory('arcade_demo',3)==case['fields'][index][:3],(alternate,index)
            ticks+=1;health()
        capture(f'demo-{alternate}');assert bank()==s.symbols['arcade_game_tiles']
        assert state()[9:11]==[0,0]
        start_to_title()
        start()
    prepare();s.write('arcade_intro',[130]);s.write('arcade_load_state',[5]);s.step_out()
    cycle_fields=0
    for block in range(750):
        s.frames(8);cycle_fields+=8
        if s.memory('arcade_intro')==[128] and s.memory('arcade_load_state')==[0]:break
    assert s.memory('arcade_intro')==[128] and state()[9:11]==[0,0]
    start()
    prepare();s.write('arcade_life',[7,0,0,0]);a=state();a[5]|=128;s.write('arcade_game_state',a)
    s.step_out();s.frames(16);assert s.memory('arcade_intro')==[4]
    assert bank()==s.symbols['arcade_game_tiles']
    s.frames(1030);assert s.memory('arcade_intro')[0]&128
    health()
    result.update(s.stack_usage(),native_demo_input_ticks=ticks,natural_demo_cycle_fields=cycle_fields,
                  start_during_demo_cases=2,start_from_title_cases=1,completed_game_over_continue_timeout_title_cases=1,
                  title_ram_cells=0,pixel_captures=captures,producer_overruns=0,sound_underruns=0)
    (build/'cuex-frontend.json').write_text(json.dumps(result,indent=2)+'\n')
    print('PASS: '+json.dumps(result),flush=True)
