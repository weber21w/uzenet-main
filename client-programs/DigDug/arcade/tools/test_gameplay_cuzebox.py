#!/usr/bin/env python3
"""Replay original-ROM player/enemy vectors on the linked AVR in CUzeboxEx."""
import argparse
import hashlib
import json
from pathlib import Path
from cuzebox_session import launch

root=Path(__file__).resolve().parents[2]
parser=argparse.ArgumentParser(description=__doc__)
parser.add_argument('--elf',type=Path,default=root/'arcade/game-128k/DIGDUG-arcade-128k.elf')
parser.add_argument('--emulator',type=Path,default=root/'../../../cuzebox-ex/cuzebox')
parser.add_argument('--output',type=Path,help='Separate report path for baseline timing comparisons')
parser.add_argument('--timing-details',action='store_true',help='Record per-field cycles, IRQ state and audio queue work')
args=parser.parse_args()
build=args.elf.resolve().parent
rom=args.elf.with_suffix('.uze')
result={'elf_sha256':hashlib.sha256(args.elf.read_bytes()).hexdigest(),
        'uze_sha256':hashlib.sha256(rom.read_bytes()).hexdigest(),
        'emulator_sha256':hashlib.sha256(args.emulator.read_bytes()).hexdigest()}
with launch(args.emulator,rom,args.elf) as s:
    s.mark_stack();s.boot_to_title()
    assert s.memory('arcade_spiram_ready')==[1] and s.memory('arcade_spiram_banks')==[2]

    def health():
        assert s.memory('arcade_overruns')==[0], 'Producer overrun'
        assert s.memory('namco_underruns')==[0], 'Audio underrun'

    def prepare(round):
        s.command('SET_INPUT 0 0 300')
        s.write('arcade_requested_round',[round]);s.frames(16)
        assert s.memory('arcade_load_state')==[0] and s.memory('arcade_requested_round')==[0]
        s.run_to('ArcadeFrame')
        assert s.memory('arcade_game_state',54)[7]==round
        s.write('arcade_intro',[0]);s.write('arcade_life',[0,0,2,128])
        s.write('arcade_progress',[128,0,104,16]);s.write('arcade_sound_ram',[0,0])
        s.write('arcade_old_pad',[0,0]);health()

    def compare(name,want,label,offset=0):
        actual=s.memory(name,len(want)+offset)[offset:]
        if actual!=want:
            s.snapshot(build/'gameplay-failure.json')
            n=next(n for n,(a,b) in enumerate(zip(actual,want)) if a!=b)
            raise AssertionError((label,name,n+offset,actual[n],want[n]))

    vector_paths=[root/f'arcade/generated/{kind}-vectors.json' for kind in ('player','enemy')]
    result['vector_sha256']={p.name:hashlib.sha256(p.read_bytes()).hexdigest() for p in vector_paths}
    players=json.loads(vector_paths[0].read_text());count=0
    for case in players:
        prepare(1)
        state=[0]*54
        for at,value in {0:113,1:128,2:2,3:2,5:16,7:1,11:48,12:130}.items():state[at]=value
        s.write('arcade_game_state',state)
        for index,field in enumerate(case['fields']):
            mask={0:16,2:128,4:32,6:64,8:0}[field['input']]
            s.write('joypad1_status_lo',[mask,0]);s.step_out()
            compare('arcade_game_state',field['state'],('player',case['case'],index));health()
            count+=1;s.run_to('ArcadeFrame')
        s.step_out()
    result['player_fields']=count
    print(f'PASS: {count} original-ROM player fields',flush=True)

    enemies=json.loads(vector_paths[1].read_text());count=0;max_cycles=0;timing_rows=[]
    for case in enemies:
        prepare(case['round'])
        s.write('arcade_game_state',case['initial_state'])
        s.write('arcade_enemies',case['initial_enemies'])
        s.write('arcade_rocks',[96,255,0]*6)
        for index,field in enumerate(case['fields']):
            s.write('joypad1_status_lo',[0,0])
            audio_areas=[('namco_queue_read',1),('namco_queue_write',1),('namco_countdown',1)]
            audio_before=s.read_many(audio_areas) if args.timing_details else None
            before=s.command('READ_REGS');after=s.step_out()
            cycles=(after['cycle']-before['cycle'])&0xffffffff
            max_cycles=max(max_cycles,cycles)
            if args.timing_details:
                timing_rows.append(dict(round=case['round'],field=index,cycles=cycles,
                                        sreg_before=before['sreg'],sreg_after=after['sreg'],
                                        audio_before=audio_before,audio_after=s.read_many(audio_areas)))
            compare('arcade_enemies',field['enemies'],('enemy',case['round'],index))
            compare('arcade_game_state',field['globals'],('enemy',case['round'],index),25)
            health();count+=1;s.run_to('ArcadeFrame')
        s.step_out()
    result.update(enemy_fields=count,max_enemy_frame_cycles=max_cycles)
    if args.timing_details:result['enemy_field_timings']=timing_rows
    print(f'PASS: {count} original-ROM enemy fields',flush=True)
    # Pause freezes all state covered by these isolated gameplay fixtures.
    s.run_to('ArcadeFrame')
    s.write('joypad1_status_lo',[8,0]);s.write('arcade_old_pad',[0,0]);s.step_out()
    areas=[('arcade_game_state',54),('arcade_enemies',88),('arcade_rocks',18),
           ('arcade_inflate',8),('arcade_life',4),('arcade_progress',4)]
    paused=s.read_many(areas);assert paused['arcade_game_state'][19]==1
    s.frames(74);assert s.read_many(areas)==paused;health()
    result.update(s.stack_usage(),pause_fields=74,producer_overruns=0,sound_underruns=0)
    (args.output or build/'cuex-gameplay.json').write_text(json.dumps(result,indent=2)+'\n')
    print('PASS: gameplay pause and stack '+json.dumps({k:v for k,v in result.items() if k!='enemy_field_timings'}),flush=True)
