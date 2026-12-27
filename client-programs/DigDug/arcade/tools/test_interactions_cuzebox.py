#!/usr/bin/env python3
"""Replay original-ROM rock/combat/life/progression/fruit fixtures in CUzeboxEx."""
import argparse
import hashlib
import json
from pathlib import Path
from cuzebox_session import launch
from native_scene_oracle import current_descriptors

root=Path(__file__).resolve().parents[2]
parser=argparse.ArgumentParser(description=__doc__)
parser.add_argument('--suite',required=True,choices=('rock','combat','life','progress','fruit'))
parser.add_argument('--elf',type=Path,default=root/'arcade/game-128k/DIGDUG-arcade-128k.elf')
parser.add_argument('--emulator',type=Path,default=root/'../../../cuzebox-ex/cuzebox')
args=parser.parse_args();suite=args.suite
build=args.elf.resolve().parent;rom=args.elf.with_suffix('.uze')
vector_path=root/f'arcade/generated/{suite}-vectors.json'
vectors=json.loads(vector_path.read_text())
expected_cases,expected_fields={'rock':(5,1280),'combat':(8,1216),'life':(5,2000),
                                'progress':(6,890),'fruit':(4,1090)}[suite]
assert len(vectors)==expected_cases and sum(len(c['fields']) for c in vectors)==expected_fields, 'Incomplete vector set'
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
result={'suite':suite,'elf_sha256':sha(args.elf),'uze_sha256':sha(rom),
        'emulator_sha256':sha(args.emulator),'vector_sha256':sha(vector_path)}
areas=[('arcade_game_state','state',54),('arcade_enemies','enemies',88),
       ('arcade_rocks','rocks',18),('arcade_inflate','inflate',8),
       ('arcade_popup','popup',5),('arcade_rock_popup','rock_popup',3),
       ('arcade_life','life',4),('arcade_progress','progress',4),('arcade_fruit','fruit',5)]
checks={'rock':('state','enemies','rocks'),'combat':('state','enemies','inflate'),
        'life':('state','enemies','rocks','life'),
        'progress':('state','enemies','rocks','inflate','life','progress','popup','rock_popup'),
        'fruit':('state','fruit')}[suite]
with launch(args.emulator,rom,args.elf) as s:
    capacity=(s.symbols['sprites_tile_banks']-s.symbols['ram_tiles_restore'])//3
    s.mark_stack();s.boot_to_title()
    assert s.memory('arcade_spiram_ready')==[1] and s.memory('arcade_spiram_banks')==[2]
    captures=[];count=0;pause_fields=0;loads=0;capture_hold_fields=0

    def health():
        assert s.memory('arcade_overruns')==[0], 'Producer overrun'
        assert s.memory('namco_underruns')==[0], 'Audio underrun'

    def capture(label):
        s.run_to('ProcessSprites');s.step_out()
        phase=s.memory('sync_phase')[0];pulse=s.memory('sync_pulse')[0]
        assert not phase or pulse>253-s.memory('first_render_line')[0],'Compositor missed active video'
        assert s.memory('free_tile_index')[0]<=capacity
        path=build/f'world-cuex-{suite}-{label}.json';s.snapshot(path);captures.append(path.name)

    def prepare(round):
        s.command('SET_INPUT 0 0 1600')
        s.write('arcade_requested_round',[round]);s.frames(16)
        assert s.memory('arcade_load_state')==[0] and s.memory('arcade_requested_round')==[0]
        s.run_to('ArcadeFrame');assert s.memory('arcade_game_state',54)[7]==round
        s.write('arcade_intro',[0]);s.write('arcade_life',[0,0,2,128 if suite in ('rock','combat') else 0])
        state=s.memory('arcade_game_state',54);state[5]&=223;s.write('arcade_game_state',state)
        s.write('arcade_sound_ram',[0,0]);s.write('arcade_old_pad',[0,0])
        if suite in ('rock','combat','life'):s.write('arcade_progress',[128,0,104,16])
        health()

    def compare(expected,case,field):
        selected=[(name,key,length) for name,key,length in areas if key in checks]
        actual=s.read_many([(name,length) for name,key,length in selected]+
                           [('arcade_overruns',1),('namco_underruns',1)])
        for name,key,length in selected:
            assert len(expected[key])==length
            for n,(a,b) in enumerate(zip(actual[name],expected[key])):
                # Rock-only vectors predate the harpoon timer/cancel latch.
                if suite=='rock' and key=='state' and n in (20,21):continue
                if a!=b:
                    s.snapshot(build/f'{suite}-failure.json')
                    raise AssertionError((suite,case,field,name,n,a,b))
        assert actual['arcade_overruns']==[0] and actual['namco_underruns']==[0]
        return actual['arcade_game_state']

    def patches(values):
        if not values:return
        restored=s.memory('ram_tiles_restore',3*s.memory('free_tile_index')[0])
        base=s.symbols['vram']-0x800000
        for cell,value in values:
            address=(base+cell)&4095;s.write_sram(address,[value])
            # Fixtures edit terrain before RestoreBackground. Keep any saved
            # backing cell consistent with the edit rather than restoring it away.
            for n in range(0,len(restored),3):
                if ((restored[n]+256*restored[n+1])&4095)==address:
                    s.write_sram(s.symbols['ram_tiles_restore']-0x800000+n+2,[value])

    def pause(label,old_pad=0,hooked=False,capture_pause=False,at_entry=False):
        if not at_entry:s.run_to('ArcadeFrame')
        s.write('joypad1_status_lo',[8|old_pad,0]);s.write('arcade_old_pad',[old_pad,0]);s.step_out()
        held=s.read_many([(name,length) for name,key,length in areas])
        assert held['arcade_game_state'][19]==1
        if hooked:assert held['arcade_game_state'][23]&2
        if capture_pause:capture(label)
        s.frames(39)
        assert s.read_many([(name,length) for name,key,length in areas])==held,('pause',suite,label)
        s.write('arcade_old_pad',[old_pad,0]);health()

    def score(state):return state[9]+256*state[10]+(65536 if state[53]&4 else 0)

    for case in vectors:
        prepare(case.get('round',1))
        for name,key,length in areas:
            if key in case:
                assert len(case[key])==length;s.write(name,case[key])
        if suite in ('life','fruit'):s.write('arcade_inflate',[0]*8)
        s.write('vram',case['vram']);s.write('free_tile_index',[0]);s.write('arcade_old_pad',[0,0])
        resume=0;rock_paused=False
        for index,expected in enumerate(case['fields']):
            at_entry=False
            patches(expected.get('patches',[]))
            if suite=='life' and case['case']==3:s.write('arcade_sound_ram',[0]*4)
            if suite=='progress':
                # Keep the old presentation-flag isolation; native round-clear
                # now reads the actual word coordinates, compared below.
                f=s.memory('arcade_fruit',5);f[4]&=~4;s.write('arcade_fruit',f)
                if expected['score_patch']:
                    state=s.memory('arcade_game_state',54);value=expected['score_patch']
                    state[9]=value&255;state[10]=value>>8;s.write('arcade_game_state',state)
                sound=s.memory('arcade_sound_ram',9);sound[7]=expected['busy7'];sound[8]=expected['busy8']
                s.write('arcade_sound_ram',sound)
            pad=expected.get('pad',0)|resume;resume=0
            # These routine fixtures supply an already-decoded native edge,
            # bypassing the 51xx's physical-button debounce. Arm the
            # integration filter from that edge; the INP replay tests the real
            # decoder timing independently without this fixture override.
            old=s.memory('arcade_old_pad',2);old_pad=old[0]|(old[1]<<8)
            rising=bool(pad&257) and not bool(old_pad&257)
            # A decoded edge has a previous held sample and a released stable
            # state. A continuing hold has both levels set.
            levels=(64|(0 if rising else 128)) if pad&257 else 0
            s.write('arcade_old_pad',[old_pad&255,((old_pad>>8)&63)|levels])
            s.write('joypad1_status_lo',[pad&255,pad>>8]);s.step_out()
            state=compare(expected,case['case'],index);count+=1
            label=f"{case['case']}-{index}"
            if suite=='rock' and case['case']==2 and state[24]&1 and not rock_paused:
                pause('crushed-pause',capture_pause=True);resume=8;rock_paused=True;pause_fields+=39
            if suite=='combat':
                if case['case']<4 and index in (5,30,60,85):capture(label)
                if case['case']==0 and index==30:
                    pause('hooked-pause',old_pad=1,hooked=True,capture_pause=True);resume=8;pause_fields+=39
            if suite=='life':
                if case['case']==0 and index in (340,341):
                    descriptors=current_descriptors(s)
                    descriptor_count=len(descriptors)//4
                    letters=sum(bool(descriptors[n*4+3]&64) for n in range(descriptor_count))
                    assert letters==(5 if index==340 else 0),('READY boundary',index,letters)
                if index in (10,90,150,225,260,350) or case['case']==0 and index in (180,340,341):
                    capture(label)
                    hold=state.copy();hold[19]=1;s.write('arcade_game_state',hold);s.frames(2)
                    s.run_to('ArcadeFrame');s.write('arcade_game_state',state);at_entry=True;capture_hold_fields+=2
                if case['case']==0 and index==90:
                    pause('dying-pause',at_entry=at_entry);resume=8;at_entry=False;pause_fields+=39
            if suite=='progress':
                if index in (5,30,60,100) or expected['progress'][0]&64:capture(label)
                if case['case']==4 and index==140:
                    pause('hurry-pause');resume=8;pause_fields+=39
            if suite=='fruit':
                if index in (0,1,2,5,65,68,590,600):capture(label)
                if case['case']==2 and index==100:
                    pause('fruit-pause');s.run_to('ArcadeFrame');resume=8;at_entry=True;pause_fields+=39
            if index+1<len(case['fields']) and not at_entry:s.run_to('ArcadeFrame')
        if suite=='rock':
            s.run_to('ArcadeFrame');s.step_out();capture(f"case-{case['case']}")
        if suite=='combat':s.run_to('ArcadeFrame');s.step_out()
        if suite=='life':
            if not at_entry:s.run_to('ArcadeFrame')
            s.step_out()
            if case['case']==3:
                s.run_to('ArcadeFrame');sound=[0]*155;sound[3]=1;s.write('arcade_sound_ram',sound)
                s.write('arcade_life',[6,56,0,0]);s.write('joypad1_status_lo',[0,0]);s.step_out()
                assert s.memory('arcade_life',4)[1]==56,'Game-over countdown ignored sound'
                s.frames(600)
                assert s.memory('arcade_life',4)[0]==7 and s.memory('arcade_sound_ram',4)[3]==0
                s.run_to('ArcadeFrame');s.write('joypad1_status_lo',[8,0]);s.write('arcade_old_pad',[0,0]);s.step_out();s.frames(16)
                assert s.memory('arcade_life',4)[2]==2 and s.memory('arcade_game_state',54)[7]==1
                result['gameover_sound_wait_fields']=601
        if suite=='progress' and expected['progress'][0]&64:
            old_score=score(expected['state']);s.frames(16)
            state=s.memory('arcade_game_state',54);life=s.memory('arcade_life',4);progress=s.memory('arcade_progress',4)
            assert state[7]==case['round']+1 and score(state)==old_score
            assert life[2]==expected['life'][2]-1 and progress[0]&3==expected['progress'][0]&3
            assert life[0]==5 and 90<=life[1]<=120
            s.frames(130);assert s.memory('arcade_life',4)[0]==0;loads+=1
        if suite=='fruit' and case['case']==0:assert s.memory('arcade_life',4)[2]==3,'Fruit bonus reserve missing'
        health();print(f"PASS: {suite} case {case['case']}, {len(case['fields'])} original-ROM fields",flush=True)

    if suite=='life':
        prepare(1);state=s.memory('arcade_game_state',54);state[1]=224;state[19]=1;s.write('arcade_game_state',state);s.step_out()
        capture('reserve-hud');s.frames(2);tiles=s.memory('vram',1008)
        if 'arcade_hud_pointers' in s.symbols:
            data=s.memory('arcade_hud_pointers',64);base=s.symbols['arcade_game_tiles']
            glyphs=[128+(data[n]+256*data[n+1]-base)//32 for n in range(0,64,2)]
            assert glyphs[21:24]==[218,219,210],('reserve HUD',glyphs)
        else:
            assert tiles[34*28:34*28+4]==[218,219,218,219] and tiles[35*28:35*28+4]==[220,221,220,221]
    if suite=='progress':
        assert loads==3
        prepare(1);s.command('SET_INPUT 0 16 1000')
        state=s.memory('arcade_game_state',54);state[9]=210;state[10]=4;s.write('arcade_game_state',state)
        enemies=s.memory('arcade_enemies',88)
        for n in range(8):enemies[n*11+2]=128;enemies[n*11+3]=enemies[n*11+4]=0;enemies[n*11+8]=32
        s.write('arcade_enemies',enemies);s.write('arcade_rocks',[96,255,0]*6)
        s.write('joypad1_status_lo',[16,0]);s.step_out()
        assert s.memory('arcade_progress',4)[0]&32 and s.memory('arcade_sound_ram',9)[8]!=0
        assert s.memory('arcade_sound_ram',18)[17]==0,'Walking music during clear jingle'
        fields=0
        for block in range(80):
            s.frames(8);fields+=8
            if s.memory('arcade_game_state',54)[7]==2 and s.memory('arcade_load_state')==[0]:break
        state=s.memory('arcade_game_state',54)
        assert state[7]==2 and state[9:11]==[210,4] and s.memory('arcade_life',4)[2]==2
        capture('natural-next-round');result.update(automatic_round_loads=loads,natural_round_sound_fields=fields)
    if suite=='fruit':
        s.write('arcade_requested_round',[1]);s.command('SET_INPUT 0 0 1600');s.frames(16)
        assert s.memory('arcade_intro')==[1] and s.memory('arcade_life',4)[:2]==[5,120] and s.memory('arcade_sound_ram',2)[1]!=0
        fields=0
        for block in range(100):
            s.frames(8);fields+=8
            if s.memory('arcade_intro')==[0]:break
            assert s.memory('arcade_life',4)[1]==120,'READY timer ran during opening tune'
        assert s.memory('arcade_intro')==[0] and s.memory('arcade_life',4)[0]==5
        capture('intro-ready');s.frames(130);assert s.memory('arcade_life',4)[0]==0
        if 'arcade_hud_pointers' in s.symbols:
            data=s.memory('arcade_hud_pointers',64);base=s.symbols['arcade_game_tiles']
            hud=[128+(data[n]+256*data[n+1]-base)//32 for n in range(0,64,2)]
            assert hud[1:3]==[209,239] and hud[11:13]==[231,232],('1P/HI pointer labels',hud)
            assert hud[21:23]==[218,219] and hud[25]==241 and hud[27:29]==[208,209],('Lives/round pointer labels',hud)
        else:
            hud=s.memory('vram',56)
            assert hud[3:6]==[209,244,239] and hud[9:19]==[231,232,230,231,250,242,226,238,241,228]
        result.update(opening_tune_polled_fields=fields,ready_countdown_fields=130)
    health()
    assert count==sum(len(c['fields']) for c in vectors)
    assert pause_fields==39,('incomplete pause coverage',suite,pause_fields)
    result.update(s.stack_usage(),native_fields=count,pause_fields=pause_fields,
                  capture_hold_fields=capture_hold_fields,pixel_captures=captures,producer_overruns=0,sound_underruns=0)
    (build/f'cuex-{suite}.json').write_text(json.dumps(result,indent=2)+'\n')
    print('PASS: '+json.dumps(result),flush=True)
