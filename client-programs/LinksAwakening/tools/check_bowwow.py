"""Verify the post-rescue image, native follower and Goponga plant clearing."""
import json,time,hashlib
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]

def composite(api,s,expected):
    def read(n,k=1):return api.memory('SRAM',s[n],k)
    b=read('bow_actor',6)
    if not b[3] or read('interior')!=b'\0' or read('opening_room')!=b'\1' or read('exploration')!=b'\0' or read('bow_room')!=read('world_room'):return
    tick=int.from_bytes(read('opening_tick',2),'little')
    pose=6 if b[5] else (4 if b[2]==2 else 2 if b[2]==3 else 0)+((tick>>3)&1)
    source=json.loads((ROOT/'default/bowwow/manifest.json').read_text())['source_poses'][pose]['ink']
    for x,y,c in source:
        x+=b[0];y+=b[1]
        if 0<=x<160 and 0<=y<128:expected[y*160+x]=c

def check(api,s):
    def read(n,k=1):return api.memory('SRAM',s[n],k)
    def write(n,v):api.command(f'WRITE_MEM SRAM {s[n]} '+' '.join(map(str,v)))
    def run(n):
        api.command(f'RUN_TO {s[n]//2}')
        for _ in range(1000):
            q=api.command('RUN_STATUS')
            if q['paused'] and not q['run_target_active']:return api.command('READ_REGS')['cycle']
            time.sleep(.005)
        raise TimeoutError(n)
    def healthy():
        assert read('live_error')==read('live_missed')==read('chain_error')==b'\0',{n:list(read(n)) for n in ('live_error','live_missed','chain_error','world_room','bow_actor') if n in s}
        assert read('music_underruns',2)==bytes(2)
    times=[];dialogue_times=[]
    def tick(mask=0):
        before=(read('world_room'),read('interior'),read('opening_phase'),read('dialogue'))
        api.command(f'SET_INPUT 0 {mask} 8');a=run('opening_prepare_begin');b=run('opening_prepare_end');healthy()
        after=(read('world_room'),read('interior'),read('opening_phase'),read('dialogue'))
        if before[3]!=b'\0' or after[3]!=b'\0':
            dialogue_times.append(dict(cycles=b-a,before=list(before[3]),after=list(after[3]),room=read('world_room')[0],input=mask))
        elif before==after and read('scroll_state')==b'\0':
            times.append(b-a)
            if b-a>=212800:print('Long gameplay preparation',b-a,'scene',tuple(list(v) for v in before),'actor',list(read('actors',6)),'input',mask,flush=True)
    def travel(room,empty=True):
        run('opening_prepare_end');write('exploration',[1]);write('jump_time',[0]);write('attack',[0])
        east=not room%16;write('world_room',[room+1 if east else room-1]);write('actors',[0 if east else 144,64,2 if east else 3,8,0,0])
        api.command(f'SET_INPUT 0 {64 if east else 128} 4');api.frames(8)
        for _ in range(200):
            if read('world_room')==bytes([room]) and read('scroll_state')==b'\0':break
            api.frames(4)
        else:raise AssertionError(('Bow-Wow room travel',room))
        run('opening_prepare_end');healthy();write('exploration',[0])
        if empty:write('entity_count',[0])
        tick() # Let native room entry select Bow-Wow's palette before posing.
    run('opening_prepare_end');healthy()
    data=(ROOT/'default/combat/BOWWOW.DAT').read_bytes();base=json.loads((ROOT/'default/bowwow/manifest.json').read_text())['base']
    assert api.memory('SPIRAM',base,len(data))==data
    assert api.memory('FLASH',0,len(program:=(ROOT/'default/chain-field/combat.bin').read_bytes()))==program
    print('Post-rescue overworld image and all Bow-Wow sprite data verified',flush=True)
    if getattr(api,'bottle_fixture',False):
        from check_bottle_grotto import check as bottle_check
        return bottle_check(api,s)
    if getattr(api,'bowwow_sign_fixture',False):
        travel(0x62);write('actors',[79,87,1,8,0,0]);write('invincible',[240]);tick()
        assert api.memory('SPIRAM',12392+45//8,1)[0]&(1<<(45&7))
        tick(256);assert read('dialogue')==bytes([254])
        for _ in range(40):tick()
        for _ in range(20):
            if read('dialogue')==b'\0':break
            tick();tick(256)
        assert read('dialogue')==b'\0'
        assert max(times)<212800,max(times)
        slow=[q for q in dialogue_times if q['cycles']>=212800]
        assert len(slow)>=3,slow
        assert any(q['before']==[254] and q['after']==[0] and q['cycles']>3000000 for q in slow),slow
        print('Original sign open, fast text, page advance and restore classified separately from gameplay',flush=True)
        return dict(passed=True,source_readable_cell=45,dialogue_id=254,slow_dialogue_samples=slow,worst_gameplay_cycles=max(times),missed_frames=0,audio_underruns=0)
    guards=[];guard_samples=[]
    def arm_guard():
        guards.clear();at=s['__bss_end'];end=api.command('READ_REGS')['sp']-48
        while at<end:
            n=min(end-at,4096-(at&4095),128);guards.append((at&4095,n));at+=n
        for at,n in guards:api.command(f'WRITE_MEM SRAM {at} '+' '.join(['165']*n))
    def check_guard():
        data=b''.join(api.memory('SRAM',at,n) for at,n in guards)
        untouched=next((i for i,v in enumerate(data) if v!=165),len(data))
        program='field' if 'bow_actor' in s else 'bottle'
        assert untouched>=64,('Companion gameplay stack guard',program,untouched)
        guard_samples.append(dict(program=program,untouched_bytes=untouched));return untouched
    def handoff_guard(event,enter):
        # The bootloader can reuse all AVR RAM. Sample each running program
        # before the flash transition, then arm anew after its initialization.
        if event=='before_flash':check_guard()
        else:arm_guard()
    api.bottle_handoff_guard=handoff_guard;arm_guard()
    if getattr(api,'bowwow_guard_fixture',False):
        travel(0x24);write('actors',[48,24,1,8,0,0]);write('attack',[0]);arm_guard()
        from bottle_handoff import cross
        from bottle_route import check as torch_route
        entry=cross(api,s,True);route=torch_route(api,s,tick);exit=cross(api,s,False)
        for _ in range(24):tick()
        check_guard();api.bottle_handoff_guard=None
        print('Per-program Field/Bottle gameplay guards passed across real flash handoffs',guard_samples,flush=True)
        return dict(passed=True,validation_scope='gameplay canaries rearmed after each program initialization',entry=entry,exit=exit,torch_route=route,
                    stack_guard_program_intervals=guard_samples,stack_guard_untouched_bytes=min(q['untouched_bytes'] for q in guard_samples),worst_cycles=max(times))
    from bowwow_route import check as normal_route
    route=normal_route(api,s,tick)
    (ROOT/'default/chain-overworld/normal-route-results.json').write_text(json.dumps(dict(passed=True,rom_sha256=hashlib.sha256((ROOT/'default/chain-overworld/LINKAWAK.UZE').read_bytes()).hexdigest(),**route),indent=2)+'\n')
    travel(0x35)
    write('entity_count',[0]);write('actors',[128,96,3,8,0,0]);write('bow_actor',[48,96,3,1,0,0]);write('bow_room',[read('world_room')[0]])
    for _ in range(40):tick()
    b=list(read('bow_actor',6));assert b[0]>=104 and b[1]==96,b
    write('selection',[1]);tick();assert read('bow_actor',6)[3]==0
    write('selection',[0]);tick();assert read('bow_actor',6)[3]==1
    tick(1028);assert read('link_role')==b'\0';tick()
    print('Native companion pursuit, selected-file ownership and solo controls passed',flush=True)
    samples=0
    source_link=(ROOT/'default/combat/BEDROOM.DAT').read_bytes()
    for room in (0x35,0x70,0xa1):
        travel(room)
        for pose in range(7):
            write('actors',[32 if pose in (4,5) else 80 if pose<2 else 128,96,0,8,0,0])
            write('bow_actor',[80,64,2 if pose in (4,5) else 3 if pose in (2,3) else 0,1,0,24 if pose==6 else 0]);write('bow_room',[room])
            write('opening_tick',[8 if pose&1 else 0,0]);write('attack',[0]);write('jump_time',[0]);write('invincible',[0]);tick()
            raw=(ROOT/f'default/combat/R{room:02X}.DAT').read_bytes();expected=[]
            for y in range(128):
                for x in range(160):
                    cell=y//8*20+x//8;v=raw[cell*32+(y&7)*4+(x&7)//2];v=v&15 if x&1 else v>>4
                    expected.append(raw[11960+raw[11520+cell]*16+v])
            composite(api,s,expected)
            a=read('actors',6);g=read('opening_graphic')[0];f=source_link[12408+g*128:12408+(g+1)*128]
            for y in range(16):
                for x in range(16):
                    v=f[y*8+x//2];v=v&15 if x&1 else v>>4
                    if v:expected[(a[1]+y)*160+a[0]+x]={5:0,6:104,7:175}[v]
            frame=api.memory('SPIRAM',0x12000,10240);attrs=read('attributes',360);pal=read('live_palette',128);actual=[]
            for y in range(128):
                for x in range(160):
                    v=frame[y*80+x//2];v=v&15 if x&1 else v>>4
                    actual.append(pal[(attrs[y//8*20+x//8]&7)*16+v])
            assert actual==expected,('Following Bow source pixels',room,pose,next((i,a,b) for i,(a,b) in enumerate(zip(actual,expected)) if a!=b))
            samples+=1
    print('All seven source Bow-Wow poses and three palette variants passed',flush=True)
    # Exercise actual flower actors and native target selection, never editing HP.
    eaten=0
    for room in (0x22,0x23,0x33,0x24):
        travel(room,False)
        plants=[i for i in range(read('entity_count')[0]) if read('actors',42)[(i+1)*6+4] in (124,126)]
        assert plants,(room,list(read('actors',42)))
        for i in plants:
            at=s['actors']+(i+1)*6;e=list(api.memory('SRAM',at,6))
            write('actors',[max(0,e[0]-32),min(104,e[1]+24),3,8,0,0]);write('invincible',[240]);write('bow_actor',[max(0,e[0]-40),e[1],3,1,0,0]);write('bow_room',[room])
            for _ in range(180):
                tick()
                if api.memory('SRAM',at,6)[3]==0 and read('bow_actor',6)[5]==0:break
            else:raise AssertionError(('Bow-Wow did not eat plant',room,i,list(read('bow_actor',6))))
            # Every cleared BG tile must match the exported original clean floor.
            raw=(ROOT/f'default/combat/R{room:02X}.DAT').read_bytes()
            giant=e[4]==124;cell=(e[1]//8-(1 if giant else 0))*20+e[0]//8-(1 if giant else 0);width=4 if giant else 2
            patch=14800+3*528 if giant else 12408+i*396+2*132
            for y in range(width):
                for x in range(width):
                    c=cell+y*20+x;p=patch+(y*width+x)*33
                    assert api.memory('SPIRAM',c*32,32)==raw[p+1:p+33],('Bow floor',room,i,c)
                    assert read('attributes',360)[c]&7==raw[p]&7
            eaten+=1
    assert eaten==10,eaten
    print('Ten native small/giant Goponga plants eaten; clean background restored',flush=True)
    # The authored north doorway now reaches Bottle Grotto's real entrance.
    write('actors',[48,24,1,8,0,0]);write('attack',[0])
    from bottle_handoff import cross
    bottle_entry=cross(api,s,True);healthy()
    assert read('interior')==bytes([241]) and read('world_room')==bytes([22]),('Bottle Grotto doorway',list(read('interior')),list(read('world_room')),list(read('actors',6)))
    assert api.memory('FLASH',0,bottle_entry['embedded_program_bytes'])==(ROOT/'default/chain-bottle/combat.bin').read_bytes()
    assert api.memory('SPIRAM',0x10f56,3)==bytes([3,0,0])
    print('Authored Bottle Grotto doorway reached its native entrance room',flush=True)
    write('actors',[72,108,0,8,0,0]);bottle_exit=cross(api,s,False);healthy()
    assert read('interior')==b'\0' and read('world_room')==bytes([0x24])
    travel(0xd3);write('actors',[96,18,0,8,0,0]);write('jump_time',[0]);write('attack',[0]);tick()
    check_guard();untouched=min(q['untouched_bytes'] for q in guard_samples);api.bottle_handoff_guard=None
    assert max(times)<212800,max(times)
    from check_world_feather import check as check_feather
    feather=check_feather(api,s)
    return dict(passed=True,normal_swamp_route=route,verified_program_bytes=len(program),original_seven_pose_data=True,source_pixel_samples=samples,feather_with_companion=feather,selected_file_follower=True,
                solo_controls=True,bottle_grotto_native_entrance_and_backout=True,goponga_plants_eaten=eaten,clean_background_restored=True,
                stack_guard_untouched_bytes=untouched,stack_guard_program_intervals=guard_samples,worst_cycles=max(times),dialogue_preparation_max_cycles=max((q['cycles'] for q in dialogue_times),default=0),dialogue_samples=len(dialogue_times))

def main():
    from check_tail_chain import Api,run_fixture
    import sys
    Api.bowwow_guard_fixture='--guard-handoffs' in sys.argv
    images=[ROOT/'default'/n for n in ('chain-overworld','chain-tail')]
    h=hashlib.sha256((images[0]/'LINKAWAK.UZE').read_bytes()).hexdigest()
    report=run_fixture(images,False,bowwow_fixture=True);report['rom_sha256']=h
    assert hashlib.sha256((images[0]/'LINKAWAK.UZE').read_bytes()).hexdigest()==h
    (images[0]/('bowwow-handoff-guard-results.json' if Api.bowwow_guard_fixture else 'bowwow-results.json')).write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
if __name__=='__main__':main()
