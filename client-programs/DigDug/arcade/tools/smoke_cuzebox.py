#!/usr/bin/env python3
"""Validate the arcade SPI-RAM build in the official CUzeboxEx emulator."""
from pathlib import Path
import argparse,hashlib,json,subprocess
from cuzebox_session import launch
root=Path(__file__).resolve().parents[2]
parser=argparse.ArgumentParser(description=__doc__)
parser.add_argument('--emulator',type=Path,default=root/'../../../cuzebox-ex/cuzebox')
parser.add_argument('--elf',type=Path,default=root/'arcade/game-128k/DIGDUG-arcade-128k.elf')
parser.add_argument('--pages-mode',type=int,choices=(0,1,3,4),default=0)
parser.add_argument('--quick',action='store_true')
parser.add_argument('--replays',choices=('none','entrance','tutorial','all'),default='none',help='Slow original-ROM field replays; run scenes separately for shorter checks')
args=parser.parse_args()
build=args.elf.resolve().parent
rom=args.elf.with_suffix('.uze')
result={'emulator':'https://github.com/weber21w/cuzebox-ex',
        'emulator_sha256':hashlib.sha256(args.emulator.read_bytes()).hexdigest(),
        'elf_sha256':hashlib.sha256(args.elf.read_bytes()).hexdigest(),
        'uze_sha256':hashlib.sha256(rom.read_bytes()).hexdigest(),'spi_pages_mode':args.pages_mode}
try:result['emulator_commit']=subprocess.check_output(['git','-C',str(args.emulator.resolve().parent),'rev-parse','HEAD'],text=True).strip()
except subprocess.CalledProcessError:pass

with launch(args.emulator,rom,args.elf,args.pages_mode) as s:
    s.mark_stack();s.boot_to_title()
    ready=s.memory('arcade_spiram_ready')[0]
    banks=s.memory('arcade_spiram_banks')[0]
    expected={0:(1,2),1:(0,0),3:(1,2),4:(1,4)}[args.pages_mode]
    assert (ready,banks)==expected,(ready,banks,expected)
    result.update(spi_ready=ready,spi_banks=banks,regions=s.command('MEM_REGIONS')['regions'])
    assert not ready or result['regions']['SPIRAM']==banks*65536
    assert s.memory('arcade_overruns')==[0] and s.memory('namco_underruns')==[0]
    captures=[]

    def health():
        assert s.memory('arcade_overruns')==[0],'Producer overrun'
        assert s.memory('namco_underruns')==[0],'Audio underrun'

    def capture(label):
        s.run_to('ProcessSprites');after=s.step_out()
        phase=s.memory('sync_phase')[0];pulse=s.memory('sync_pulse')[0]
        assert not phase or pulse>253-s.memory('first_render_line')[0],'Compositor missed active video'
        assert s.memory('free_tile_index')[0]<=(s.symbols['sprites_tile_banks']-s.symbols['ram_tiles_restore'])//3
        path=build/f'world-cuex-{label}.json'
        s.snapshot(path);captures.append(path.name)

    def load_round(round):
        s.command('SET_INPUT 0 0 60')
        s.write('arcade_requested_round',[round]);s.frames(16)
        assert s.memory('arcade_load_state')==[0] and s.memory('arcade_requested_round')==[0]
        assert s.memory('arcade_game_state',54)[7]==round
        health()

    def activate():
        s.run_to('ArcadeFrame')
        s.write('arcade_intro',[0]);s.write('arcade_life',[0,0,2,0])
        state=s.memory('arcade_game_state',54);state[5]&=223;s.write('arcade_game_state',state)
        s.write('arcade_sound_ram',[0,0]);s.step_out()

    if not args.quick:
        capture('title')
        seen=[];scene_captures=set()
        for waited in range(0,3500,8):
            mode=s.memory('arcade_intro')[0]
            scene=next((name for bit,name in ((16,'entrance'),(32,'tutorial'),(64,'demo'),(128,'title')) if mode&bit),None)
            if scene and (not seen or seen[-1]!=scene):seen.append(scene)
            state=s.memory('arcade_game_state',54);tick=state[0]+256*state[1]
            if scene in ('entrance','tutorial'):
                for target in (0,400,900):
                    key=f'{scene}-{target}'
                    if tick>=target and key not in scene_captures:
                        capture(key);scene_captures.add(key)
            if scene=='demo':capture('demo');break
            s.frames(8)
        assert seen==['title','entrance','tutorial','demo'],seen
        assert s.memory('arcade_game_state',54)[7]==3
        result.update(idle_scenes=seen,idle_observed_fields=waited)
        s.command('SET_INPUT 0 8 2');s.frames(16)
        assert s.memory('arcade_intro')==[1] and s.memory('arcade_game_state',54)[7]==1
        print('PASS: native title -> entrance -> tutorial -> demo; Start begins round 1',flush=True)

    cache_cases=[]
    rounds=(1,64,255) if args.quick else (1,2,12,16,63,64,127,128,191,192,255)
    for round in rounds:
        slot=((round&3)+11 if round>=16 else round-1)*1024
        states=[];maps=[];cycles=[];lookups=[]
        if ready:s.command(f'WRITE_MEM SPIRAM {slot+1008} 0')
        for attempt in range(2):
            s.command('SET_INPUT 0 0 60')
            s.write('arcade_requested_round',[round])
            before=s.run_to('ArcadeInitStage');after=s.step_out()
            cycles.append((after['cycle']-before['cycle'])&0xffffffff)
            states.append(s.memory('arcade_game_state',54));maps.append(s.memory('vram',1008))
            lookups.append(s.memory('arcade_cache_lookup')[0])
            assert states[-1][7]==round
            if ready:
                # Fixed HUD pointers replace obsolete rows0/1 after terrain load.
                first=56 if 'arcade_hud_pointers' in s.symbols else 0
                assert s.read('SPIRAM',slot,1008)[first:]==maps[-1][first:]
            s.frames(16);health()
            if not args.quick:capture(f'round-{round}-{attempt}')
        assert states[0]==states[1] and maps[0]==maps[1],round
        assert lookups==([1,2] if ready else [0,0]),(round,lookups)
        if ready:assert cycles[1]<cycles[0],(round,cycles)
        cache_cases.append(dict(round=round,lookup=lookups,cold_cycles=cycles[0],warm_cycles=cycles[1]))
    result['cache_cases']=cache_cases
    print(f'PASS: {len(rounds)} cold/warm stage pairs; banks={banks}, ready={ready}',flush=True)

    if not args.quick and args.replays!='none':
        replay_results={}
        for scene,load_state,sprite_bytes,bit,next_bit in [('entrance',7,71,16,32),('tutorial',6,70,32,64)]:
            if args.replays not in ('all',scene):continue
            vectors=json.loads((root/f'arcade/generated/{scene}-vectors.json').read_text())
            load_round(1)
            s.run_to('ArcadeFrame');s.write('arcade_intro',[130]);s.write('arcade_load_state',[load_state]);s.step_out()
            s.frames(8);s.run_to('ArcadeFrame')
            for name,key in [('arcade_game_state','state'),('arcade_enemies','sprites'),('vram','vram')]:s.write(name,vectors[key])
            s.write('free_tile_index',[0]);s.write('arcade_old_pad',[0,0])
            for field,expected in enumerate(vectors['fields']):
                s.write('joypad1_status_lo',[0,0]);s.step_out()
                areas=[('arcade_game_state',54),('arcade_enemies',sprite_bytes),('vram',1008),
                       ('arcade_overruns',1),('namco_underruns',1)]
                actual_areas=s.read_many(areas)
                for name,key,length in [('arcade_game_state','state',54),('arcade_enemies','sprites',sprite_bytes),('vram','vram',1008)]:
                    actual=actual_areas[name]
                    if actual!=expected[key]:
                        first=next(n for n,(a,b) in enumerate(zip(actual,expected[key])) if a!=b)
                        s.snapshot(build/f'{scene}-failure.json')
                        raise AssertionError((scene,field,name,first,actual[first],expected[key][first]))
                assert actual_areas['arcade_overruns']==[0] and actual_areas['namco_underruns']==[0]
                if field%100==0 or field==len(vectors['fields'])-1:capture(f'{scene}-vector-{field}')
                if field+1<len(vectors['fields']):s.run_to('ArcadeFrame')
            s.frames(16)
            assert s.memory('arcade_intro')[0]&next_bit,(scene,'handoff')
            for delay in ((16,1070) if scene=='entrance' else (16,360)):
                load_round(1)
                s.run_to('ArcadeFrame');s.write('arcade_intro',[130]);s.write('arcade_load_state',[load_state]);s.step_out()
                s.frames(delay);s.run_to('ArcadeFrame')
                assert s.memory('arcade_intro')[0]&bit
                s.write('joypad1_status_lo',[8,0]);s.write('arcade_old_pad',[0,0]);s.step_out();s.frames(16)
                assert s.memory('arcade_intro')==[1] and s.memory('arcade_game_state',54)[7]==1
            replay_results[scene]={'fields':len(vectors['fields']),'start_interrupt_cases':2}
            print(f"PASS: {scene} {len(vectors['fields'])} original-ROM AVR fields and two Start interruptions",flush=True)
        result['native_replays']=replay_results

    load_round(1);activate()
    s.run_to('ArcadeFrame');s.write('joypad1_status_lo',[8,0]);s.write('arcade_old_pad',[0,0]);s.step_out()
    paused={name:s.memory(name,length) for name,length in
            [('arcade_game_state',54),('arcade_enemies',88),('arcade_rocks',18),('arcade_life',4),('arcade_progress',4),('arcade_fruit',5)]}
    assert paused['arcade_game_state'][19]==1
    s.frames(32)
    for name,want in paused.items():assert s.memory(name,len(want))==want,('pause',name)
    s.run_to('ArcadeFrame');s.write('joypad1_status_lo',[8,0]);s.write('arcade_old_pad',[0,0]);s.step_out()
    if not args.quick:
        load_round(1);activate()
        s.write('namco_underruns',[0]);s.write('arcade_overruns',[0])
        for direction in (16,128,32,64):
            s.command(f'SET_INPUT 0 {direction} 200');s.frames(200);health()
        s.command('SET_INPUT 0 0 3000');s.frames(2000);health()
        capture('soak')
        s.command('SCREENSHOT '+str((build/'arcade-spi-cuex.png').resolve()))
        result['soak_fields']=2800
    else:result['soak_fields']=0
    result.update(s.stack_usage(),pixel_captures=captures,producer_overruns=s.memory('arcade_overruns')[0],
                  sound_underruns=s.memory('namco_underruns')[0],pause_fields=32)
    print('PASS: pause, deadlines and stack '+json.dumps(result),flush=True)
    suffix='' if args.replays=='none' else '-replays-'+args.replays
    (build/f'cuex-smoke-mode{args.pages_mode}{suffix}.json').write_text(json.dumps(result,indent=2)+'\n')
