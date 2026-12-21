"""Cross into the bundled Moldorm image, fight and return with cleared state."""
from pathlib import Path
import json
import time

ROOT=Path(__file__).resolve().parents[1]


def rejection(api,s):
    def write(name,values):
        api.command(f'WRITE_MEM SRAM {s[name]} '+' '.join(map(str,values)))
    def run_to(name):
        api.command(f'RUN_TO {s[name]//2}')
        for _ in range(500):
            state=api.command('RUN_STATUS')
            if state['paused'] and not state['run_target_active']:return
            time.sleep(.005)
        raise TimeoutError(name)
    api.command('WRITE_MEM SPIRAM 69456 239 0 0 31 0 0')
    api.command('SET_INPUT 0 10 2');api.frames(8)
    run_to('opening_prepare_end')
    api.command('SET_INPUT 0 136 3');run_to('opening_prepare_begin')
    write('world_room',[9]);api.frames(120)
    api.command('SET_INPUT 0 10 2');api.frames(8)
    write('actors',[72,8,1,5,0,0])
    api.command('SET_INPUT 0 16 16')
    for _ in range(100):
        api.frames(20)
        if api.memory('SRAM',s['chain_error'],1)==bytes([3]):break
    else:raise AssertionError('Corrupt Moldorm image was not rejected')
    expected=(ROOT/'default/chain-tail/combat.bin').read_bytes()
    assert api.memory('FLASH',0,len(expected))==expected
    assert api.memory('SPIRAM',0x10f10,1)==b'\0'
    assert api.memory('SPIRAM',0x10f53,3)==bytes([31,0,0])
    assert api.memory('SRAM',s['live_missed'],1)==b'\0'
    assert api.memory('SRAM',s['music_underruns'],2)==bytes(2)
    return {'corrupt_boss_rejected_before_flash':True}


def check(api, enter, tail_symbols):
    folder=ROOT/'default/chain-boss'
    boss_symbols={name:int(address,16)&65535
                  for line in (folder/'boss.sym').read_text().splitlines()
                  if len(fields:=line.split())==3 for address,_,name in (fields,)}
    tail_program=(ROOT/'default/chain-tail/combat.bin').read_bytes()
    boss_program=(folder/'boss.bin').read_bytes()

    def read(s,name,n=1):return api.memory('SRAM',s[name],n)
    def write(s,name,values):
        api.command(f'WRITE_MEM SRAM {s[name]} '+' '.join(map(str,values)))
    def healthy(s):
        assert read(s,'live_error') == read(s,'live_missed') == b'\0', {n:list(read(s,n,2 if n=='music_underruns' else 1)) for n in ('live_error','live_missed','live_peak','music_underruns')}
        assert read(s,'music_underruns',2) == bytes(2)
        assert read(s,'chain_error') == b'\0'
    def run_to(s,marker):
        api.command(f'RUN_TO {s[marker]//2}')
        deadline=time.monotonic()+10
        while time.monotonic()<deadline:
            state=api.command('RUN_STATUS')
            if state['paused'] and not state['run_target_active']:
                return api.command('READ_REGS')['cycle']
            time.sleep(.005)
        raise TimeoutError(marker)
    def await_image(program,s,room):
        other=tail_program if program==boss_program else boss_program
        probe=next(i for i,(a,b) in enumerate(zip(program,other)) if a!=b)
        for fields in range(20,2020,20):
            api.frames(20)
            if api.command('READ_REGS')['pc']>=0x7800:continue
            # Erasing the first flash page temporarily makes CUzeBox report
            # an empty FLASH region. Wait until the writer has restored it.
            if api.command('MEM_REGIONS')['regions']['FLASH']<len(program):continue
            if api.memory('FLASH',probe,1)!=program[probe:probe+1]:continue
            if read(s,'live_enabled')!=b'\x01' or read(s,'chain_resumed')!=b'\x01':continue
            if read(s,'world_room')!=bytes([room]) or read(s,'interior')!=bytes([240]):continue
            marker='boss_prepare_end' if s is boss_symbols else 'opening_prepare_end'
            run_to(s,marker)
            healthy(s)
            assert api.memory('FLASH',0,len(program))==program
            return fields
        raise AssertionError(('Image did not start',room,{name:list(read(s,name)) for name in ('live_error','live_enabled','chain_error','chain_resumed','world_room','interior')},api.command('READ_REGS')))
    def press(mask,n=2,wait=2):
        api.command(f'SET_INPUT 0 {mask} {n}');api.frames(n+wait)
        healthy(boss_symbols)

    enter(0x0b)
    write(tail_symbols,'actors',[72,8,1,5,0,0])
    api.command('SET_INPUT 0 16 16')
    into=await_image(boss_program,boss_symbols,5)
    print('Bundled Moldorm image started',flush=True)
    assert read(boss_symbols,'actors',4)==bytes([72,112,1,5]),list(read(boss_symbols,'actors',18))
    assert read(boss_symbols,'selection')==b'\0'
    assert api.memory('SPIRAM',0x10f53,3)==bytes([31,0,0])
    assert read(boss_symbols,'music_track')==bytes([0x19])
    assert read(boss_symbols,'actors',18)[15]==0
    for name,bank,address in (('ARENA.DAT',0,0),('BOSS.DAT',1,0xa000),
                              ('ARENART.DAT',0,0x6c00),('MOLDORM.GBR',1,0xc000),
                              ('DEFEAT.GBR',1,0xdb00),('SFX.DAT',0,0xf500),('FALL.DAT',1,0x1000),('HEART.GBR',1,0x7800),('AFTER.GBR',1,0x8800)):
        expected=(ROOT/'default/boss'/name).read_bytes()
        assert api.memory('SPIRAM',(bank<<16)+address,len(expected))==expected,name

    # The standalone arena's restart and automatic player are debug controls.
    write(boss_symbols,'boss_pause',[1])
    press(8);press(2)
    assert read(boss_symbols,'boss_pause')==b'\x01'
    assert read(boss_symbols,'boss_auto')==b'\0'
    write(boss_symbols,'boss_pause',[0])
    from check_boss_moves import check as check_moves
    movement=check_moves(api,read,write,press,run_to,boss_symbols,await_image,boss_program,tail_program,tail_symbols)

    write(boss_symbols,'actors',[80,32,3,5,0,255,96,32,0,4,0,0,0,0,0,0,0,0])
    write(boss_symbols,'boss_x',[0,6]);write(boss_symbols,'boss_y',[0,2])
    write(boss_symbols,'boss_index',[0]);write(boss_symbols,'opening_tick',[8,0])
    for at in range(0,256,64):
        api.command(f'WRITE_MEM SPIRAM {0x14d00+at} '+' '.join(['80','80']*32))
    press(256)
    assert read(boss_symbols,'actors',12)[9]==4
    assert read(boss_symbols,'sfx_id',1)==bytes([8])
    write(boss_symbols,'actors',[80,80,0,5,0,0,96,32,0,4,0,0,0,0,0,0,0,0])
    press(1,1,0)
    assert read(boss_symbols,'actors',4)[3]==3

    # Charge real one-HP AI using legal floor positions, then restore exact
    # renderer geometry while paused. Ground, airborne and falling footprints
    # are checked separately, each starting from clean background.
    raw=(ROOT/'default/boss/ARENAREF.DAT').read_bytes()
    background=bytes(raw[(y//8*20+x//4)*32+(y&7)*4+(x&3)]
                     for y in range(128) for x in range(80))
    run_to(boss_symbols,'boss_prepare_end')
    guard_start=boss_symbols['__bss_end']
    guard_end=api.command('READ_REGS')['sp']-48
    assert guard_end>guard_start
    # CUzeBox exposes SRAM as raw 4 KiB indices. AVR addresses 1000..10FF
    # wrap to indices 000..0FF, while the CPU's I/O registers remain separate.
    guards=[];address=guard_start
    while address<guard_end:
        count=min(guard_end-address,4096-(address&4095),128)
        guards.append((address&4095,count));address+=count
    for address,count in guards:
        api.command(f'WRITE_MEM SRAM {address} '+' '.join(['165']*count))
    times=[]
    for mode in range(6):
        run_to(boss_symbols,'boss_prepare_end')
        write(boss_symbols,'vram',[255]*360);write(boss_symbols,'previous_count',[0])
        for at in range(0,len(background),128):
            api.command(f'WRITE_MEM SPIRAM {0x12000+at} '+' '.join(map(str,background[at:at+128])))
        for pose in (range(8) if mode<2 else (7,)):
            for offset in range(64):
                ox,oy=offset&7,offset>>3
                x,y=80+ox,24+oy
                geometry=[32,96,3,6,12,0,x,y,0,1,0,0,112,96,2,6,12,0]
                update=geometry.copy();update[0]=48;update[12]=96
                write(boss_symbols,'actors',update)
                write(boss_symbols,'jump_time',[17 if mode==1 else 0])
                phase=(0,1,2,4)[mode-2] if mode>=2 else 0
                write(boss_symbols,'boss_fall',[96-phase*16 if mode>=2 else 0])
                write(boss_symbols,'boss_index',[0])
                write(boss_symbols,'boss_x',list((x*16).to_bytes(2,'little')))
                write(boss_symbols,'boss_y',list((y*16).to_bytes(2,'little')))
                begin=run_to(boss_symbols,'boss_prepare_begin')
                render=run_to(boss_symbols,'BossRender')
                geometry[4]=geometry[16]=11
                if mode==1:geometry[0]=48+ox;geometry[1]=80+oy
                elif mode>=2:geometry[0]=16+ox;geometry[1]=80+oy
                write(boss_symbols,'actors',geometry)
                write(boss_symbols,'boss_pose',[pose]);write(boss_symbols,'boss_index',[0])
                write(boss_symbols,'boss_parts',[v for dy in (12,24,36,46) for v in (x,y+dy)])
                for delta,dy in ((12,12),(24,24),(36,36),(46,46)):
                    api.command(f'WRITE_MEM SPIRAM {0x14d00+((-delta)&127)*2} {x} {y+dy}')
                trace=(mode,pose,offset) in ((0,6,27),(0,7,25),(1,5,25))
                if trace:
                    music=run_to(boss_symbols,'Music')
                    events=run_to(boss_symbols,'MusicEvents')
                end=run_to(boss_symbols,'boss_prepare_end')
                times.append(end-begin)
                if (offset in (0,25,27,63) and pose in (0,5,6,7)):
                    from boss_pixels import check as check_pixels
                    check_pixels(api,boss_symbols)
                if end-begin>=212800:
                    detail={'case':[mode,pose,offset],'cycles':end-begin,'update':render-begin,
                            'state':{n:list(read(boss_symbols,n,2 if n in ('boss_death','GbStreamFrameIndex') else 1)) for n in ('live_missed','live_error','boss_fall','jump_time','boss_death','music_request','music_track','music_resume','GbStreamFrameIndex','live_count','live_peak','arena_passes','arena_used')}}
                    guard=b''.join(api.memory('SRAM',address,count) for address,count in guards)
                    detail['stack_margin']=next((i for i,v in enumerate(guard) if v!=165),len(guard))
                    if trace:detail.update(render=music-render,music=events-music,events=end-events)
                    (folder/'overrun.json').write_text(json.dumps(detail,indent=2)+'\n')
                    raise AssertionError(detail)
                healthy(boss_symbols)
        print(f'Boss render mode {mode}: {len(times)} cases checked, peak {max(times)} cycles',flush=True)
    write(boss_symbols,'jump_time',[0]);write(boss_symbols,'boss_fall',[0])
    assert max(times)<212800,max(times)
    guard=b''.join(api.memory('SRAM',address,count) for address,count in guards)
    untouched=next((i for i,v in enumerate(guard) if v!=165),len(guard))
    assert untouched>=64,('Boss stack margin',untouched)
    (folder/'timings.json').write_text(json.dumps(times)+'\n')
    (folder/'overrun.json').unlink(missing_ok=True)
    print(f'Bundled Moldorm active AI and crowded rendering passed at {max(times)} cycles',flush=True)

    for hp in (4,3,2,1):
        write(boss_symbols,'actors',[64,80,3,5,0,255,96,32,0,hp,0,0,0,0,0,0,0,0])
        write(boss_symbols,'boss_x',[0,6]);write(boss_symbols,'boss_y',[0,2])
        write(boss_symbols,'boss_index',[0]);write(boss_symbols,'opening_tick',[8,0])
        write(boss_symbols,'arena_previous',[0,0,0,0])
        for at in range(0,256,64):
            api.command(f'WRITE_MEM SPIRAM {0x14d00+at} '+' '.join(['80','80']*32))
        press(256)
        assert read(boss_symbols,'actors',12)[9]==hp-1,list(read(boss_symbols,'actors',12))
        if hp>1:
            press(0,70)
    assert int.from_bytes(read(boss_symbols,'boss_death',2),'little')>0
    from check_boss_heart import check as check_heart
    heart=check_heart(api,read,write,press,run_to,boss_symbols,await_image,boss_program,tail_program,tail_symbols)
    back=heart['return_frames_upper_bound']
    assert api.memory('SPIRAM',0x10f53,3)==bytes([127,0,0])
    assert read(tail_symbols,'actors',4)[3]==8,list(read(tail_symbols,'actors',6))
    # Loading the cleared room again must stay in the dungeon program.
    enter(0x06)
    assert api.memory('FLASH',0,len(tail_program))==tail_program
    api.command('SET_INPUT 0 16 100');api.frames(200)
    cello_into=await_image(boss_program,boss_symbols,1)
    from check_cello_chain import check as check_cello
    cello=check_cello(api,enter,tail_symbols,cello_into)
    print('Bundled Moldorm entry, four tail hits, defeat and dungeon return passed',flush=True)
    return {'verified_program_bytes':len(boss_program),'enter_frames_upper_bound':into,
            'return_frames_upper_bound':back,'tail_hits_and_cleared_room':True,
            'standalone_debug_controls_disabled':True,'stress_cases':len(times),
            'worst_cycles':max(times),'loaded_assets_verified':True,
            'head_armor_and_unblockable_body_contact':True,'movement':movement,
            'stack_guard_untouched_bytes':untouched,'heart_container':heart,'cello':cello}
