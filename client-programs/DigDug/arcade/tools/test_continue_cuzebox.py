#!/usr/bin/env python3
"""Check console continue entry, clock, input edges, round/lives/score and timeout."""
import argparse,hashlib,json
from pathlib import Path
from cuzebox_session import launch
ROOT=Path(__file__).resolve().parents[2]
p=argparse.ArgumentParser(description=__doc__)
p.add_argument('--elf',type=Path,default=ROOT/'arcade/game-128k/DIGDUG-arcade-128k.elf')
p.add_argument('--emulator',type=Path,default=ROOT/'../../../cuzebox-ex/cuzebox')
a=p.parse_args();build=a.elf.resolve().parent;sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
oracle=ROOT/'arcade/generated/continue-rom.json';assert json.loads(oracle.read_text())['passed']
result=dict(elf_sha256=sha(a.elf),uze_sha256=sha(a.elf.with_suffix('.uze')),emulator_sha256=sha(a.emulator),native_oracle_sha256=sha(oracle))
with launch(a.emulator,a.elf.with_suffix('.uze'),a.elf) as s:
    s.mark_stack();s.boot_to_title();captures=[];cases=[]
    def health():
        assert s.memory('arcade_overruns')==[0] and s.memory('namco_underruns')==[0]
    def clock():
        s.write_sram(s.symbols['arcade_game_state']-0x800000+13,[0]*4)
    def capture(label):
        s.run_to('ProcessSprites');s.step_out();health()
        assert s.memory('free_tile_index')[0]<=(s.symbols['sprites_tile_banks']-s.symbols['ram_tiles_restore'])//3 and s.memory('arcade_camera_y')[0]<=80
        if not label.startswith('restart-'):
            expected=8
            assert s.memory('free_tile_index')==[0] and s.memory('arcade_camera_y')==[expected]
        if s.memory('arcade_render_scene')[0]&1:
            data=s.memory('arcade_hud_pointers',64);base=s.symbols['arcade_game_tiles']
            assert all(base<=data[n]+256*data[n+1]<base+4096 for n in range(0,64,2)),'Continue damaged HUD pointers'
        path=build/f'world-cuex-continue-{label}.json';s.snapshot(path);captures.append(path.name)
    def enter(round):
        s.command('SET_INPUT 0 0 1600');s.write('arcade_requested_round',[round]);s.frames(16)
        s.run_to('ArcadeFrame');assert s.memory('arcade_load_state')==[0]
        s.write('arcade_intro',[0]);s.write('arcade_life',[7,0,0,0]);s.write('arcade_progress',[0]*4)
        g=s.memory('arcade_game_state',54);g[5]|=128;g[9:11]=[123,1];g[19]=0;s.write('arcade_game_state',g)
        s.write('arcade_old_pad',[0,0]);s.write('joypad1_status_lo',[0,0]);s.step_out()
        s.run_to('ArcadeContinueInit');s.step_out();s.run_to('ArcadeFrame')
        assert s.memory('arcade_intro')==[4] and s.memory('arcade_demo',2)==[0x17,58]
        assert int.from_bytes(bytes(s.memory('tile_table_lo',2)),'little')==s.symbols['arcade_game_tiles']
        clock();s.step_out();assert s.memory('arcade_demo',2)==[0x17,59]
        s.run_to('ArcadeFrame');clock();s.step_out();assert s.memory('arcade_demo',2)==[0x16,0]
        assert s.memory('arcade_game_state',54)[7]==round;health()
    enter(2)
    tiles=s.memory('vram',1008)
    for row,col,text in ((8,6,'TO CONTINUE GAME'),(12,9,'HOLD A OR B'),(14,6,'THEN PRESS START'),(19,5,'BEFORE TIME RUNS OUT')):
        assert tiles[row*28+col:row*28+col+len(text)]==[255 if c==' ' else 224+ord(c)-65 for c in text]
    assert tiles[24*28+13:24*28+15]==[209,214]
    capture('prompt');s.frames(600);assert s.memory('arcade_intro')==[4];capture('countdown')
    # Start must have a new edge. A held Start alone cannot resume repeatedly.
    s.run_to('ArcadeFrame');s.write('joypad1_status_lo',[8,0]);s.write('arcade_old_pad',[8,0]);s.step_out()
    assert s.memory('arcade_requested_round')==[0] and s.memory('arcade_intro')==[4]
    s.run_to('ArcadeFrame');s.write('joypad1_status_lo',[0,0]);s.write('arcade_old_pad',[0,0]);s.write('arcade_demo',[0,59]);clock();s.step_out()
    assert s.memory('arcade_load_state')==[4];s.frames(8);assert s.memory('arcade_intro')[0]&128
    capture('timeout-title')
    for round,pad in ((1,0x108),(2,0x108),(15,0x009),(16,0x108),(32,0x009),(255,0x108),(32,8),(32,4)):
        enter(round);s.run_to('ArcadeFrame');s.write('joypad1_status_lo',list(pad.to_bytes(2,'little')));s.write('arcade_old_pad',[0,0]);s.step_out();s.frames(16)
        g=s.memory('arcade_game_state',54);life=s.memory('arcade_life',4);expected=round if pad&(0x100|0x001) else 1
        assert g[7]==expected and g[9:11]==[0,0] and life[2]==2,(round,pad,g,life)
        assert s.memory('arcade_intro')==[1] and life[0]==5,'Continue must play opening/READY even above round 1'
        assert s.memory('arcade_demo',2)!=[0,59]
        assert s.memory('arcade_requested_round')==[0] and s.memory('arcade_load_state')==[0]
        health();cases.append(dict(round=round,pad=pad,result_round=expected,reserves=life[2],score=0))
        if round in (16,255) or pad in (8,4):capture(f'restart-{round}-{pad}')
    result.update(s.stack_usage(),passed=True,restart_cases=cases,pixel_captures=captures,timeout_and_title=True,held_start_ignored=True,producer_overruns=0,sound_underruns=0)
(build/'cuex-continue.json').write_text(json.dumps(result,indent=2)+'\n')
print(f'AVR continue: PASS ({len(cases)} round/button cases, countdown/timeout/held Start, opening/READY, score/lives reset, {len(captures)} captures)')
