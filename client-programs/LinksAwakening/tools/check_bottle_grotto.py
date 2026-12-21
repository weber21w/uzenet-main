"""Verify native Bottle entry, source Spark and real powder torch gate."""
import hashlib,json,time
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
def check(api,s):
    def read(n,k=1):return api.memory('SRAM',s[n],k)
    def write(n,v):api.command(f'WRITE_MEM SRAM {s[n]} '+' '.join(map(str,v)))
    def run(n):
        api.command(f'RUN_TO {s[n]//2}')
        for _ in range(1000):
            q=api.command('RUN_STATUS')
            if q['paused'] and not q['run_target_active']:
                assert q['break_hit'] and q['break_addr']==s[n]//2,('Wrong Bottle run-to stop',n,q,api.command('READ_REGS'))
                return api.command('READ_REGS')['cycle']
            time.sleep(.005)
        raise TimeoutError(n)
    def healthy():
        assert all(read(n)==b'\0' for n in ('live_error','live_missed','chain_error')),{n:list(read(n)) for n in ('live_error','live_missed','chain_error','world_room','interior')}
        assert read('music_underruns',2)==bytes(2)
    times=[];music_loads=[];api.bottle_music_load_samples=music_loads
    def tick(mask=0):
        before=tuple(read(n) for n in ('world_room','interior','opening_phase','dialogue','music_track','music_resume'))
        api.command(f'SET_INPUT 0 {mask} 8');a=run('opening_prepare_begin');b=run('opening_prepare_end')
        if read('live_missed')!=b'\0':print('Missed preparation interval',b-a,{n:list(read(n)) for n in ('world_room','bottle_switch_stage','bottle_switch_pending') if n in s},flush=True)
        healthy()
        after=tuple(read(n) for n in ('world_room','interior','opening_phase','dialogue','music_track','music_resume'))
        # TrackId explicitly holds live_busy and waits for scanout while it
        # loads a track prefix. Record this bounded transition separately;
        # retain the preparation budget for every steady-track gameplay field.
        if before[4:]!=after[4:]:
            sample=dict(cycles=b-a,before=[v[0] for v in before],after=[v[0] for v in after])
            music_loads.append(sample);print('Bottle controlled music transition',sample,flush=True)
        if before==after and before[3]==b'\0':
            times.append(b-a)
            if b-a>=212800:print('Bottle steady-track interval over budget',b-a,[v[0] for v in before],mask,flush=True)
    def walk(goal):
        from normal_route import room_plan
        for _ in range(10):
            a=tuple(read('actors',2))
            if a==goal:return
            p=read('physics',80);path=room_plan(p,a,{goal},jumps=False)
            for old,dest,mask,n,jump in path:
                tick(mask|1)
                if tuple(read('actors',2))!=dest:break
        raise AssertionError(('Bottle ordinary walk',goal,list(read('actors',6))))
    guards=[]
    pixels_checked=[]
    def pixels_check():
        raw=bytearray((ROOT/'default/bottle/11.bin').read_bytes());lit=read('bottle_lit')[0];gate=read('bottle_gate')[0]
        for cell,index in ((34,2 if lit&1 else 0),(35,3 if lit&2 else 1),(39,6 if gate==2 else 4),(49,7 if gate==2 else 5)):
            if cell>=39 and not gate:continue
            for q in range(4):
                c=cell//10*40+cell%10*2+(q//2)*20+q%2;off=12408+index*132+q*33
                raw[c*32:c*32+32]=raw[off+1:off+33];raw[11520+c]=raw[off]
        pal=read('live_palette',128);expected=[]
        for y in range(128):
            for x in range(160):
                c=y//8*20+x//8;v=raw[c*32+(y&7)*4+(x&7)//2];v=v&15 if x&1 else v>>4
                expected.append(pal[(raw[11520+c]&7)*16+v])
        actors=read('actors',12);b=actors[6:12];pose=(int.from_bytes(read('opening_tick',2),'little')>>1)&1
        ink=json.loads((ROOT/'default/bottle/manifest.json').read_text())['spark_source_poses'][pose]['ink']
        for x,y,c in ink:
            x+=b[0];y+=b[1]
            if x<160 and y<128:expected[y*160+x]=c
        a=actors[:6];g=read('opening_graphic')[0];hero=(ROOT/'default/combat/BEDROOM.DAT').read_bytes()[12408+g*128:12408+(g+1)*128]
        for y in range(16):
            for x in range(16):
                v=hero[y*8+x//2];v=v&15 if x&1 else v>>4
                if v and a[0]+x<160 and a[1]+y<128:expected[(a[1]+y)*160+a[0]+x]={5:0,6:104,7:175}[v]
        frame=api.memory('SPIRAM',0x12000,10240);attrs=read('attributes',360);actual=[]
        for y in range(128):
            for x in range(160):
                v=frame[y*80+x//2];v=v&15 if x&1 else v>>4
                actual.append(pal[(attrs[y//8*20+x//8]&7)*16+v])
        assert actual==expected,('Bottle source pixels',pose,list(b),next((i,a,b) for i,(a,b) in enumerate(zip(actual,expected)) if a!=b))
        pixels_checked.append([pose,b[0],b[1],lit,gate])
    # Isolate only the outdoor doorway approach, as the room collision fixtures.
    run('opening_prepare_end');write('exploration',[1]);write('world_room',[0x23]);write('actors',[144,64,3,8,0,0]);api.command('SET_INPUT 0 128 4');api.frames(8)
    for _ in range(200):
        if read('world_room')==bytes([0x24]) and read('scroll_state')==b'\0':break
        api.frames(4)
    else:raise AssertionError('Bottle approach')
    run('opening_prepare_end');write('exploration',[0]);write('actors',[48,24,1,8,0,0]);write('jump_time',[0]);write('attack',[0])
    if getattr(api,'corrupt_bottle',False):
        program=(ROOT/'default/chain-field/combat.bin').read_bytes();before=api.memory('EEPROM',32,2016)
        api.command('SET_INPUT 0 17 24')
        for _ in range(180):
            api.frames(20)
            if read('chain_error')==b'\3' and read('live_busy')==b'\0':break
        else:raise AssertionError('Corrupt Bottle program not rejected')
        run('opening_prepare_end')
        assert api.memory('FLASH',0,len(program))==program
        assert read('interior')==b'\0' and read('world_room')==bytes([0x24])
        assert api.memory('EEPROM',32,2016)==before
        print('Corrupt embedded Bottle program rejected before flash; game saves unchanged',flush=True)
        return dict(passed=True,corrupt_bottle_rejected_before_flash=True,field_program_unchanged=True,game_save_eeprom_unchanged=True)
    if getattr(api,'bottle_east_reset_fixture',False):
        # Isolated setup proves fresh-entrance reset independently of the
        # invalid-marker initialization. Encounter movement remains controller-only.
        slot=read('selection')[0]
        api.command('WRITE_MEM SPIRAM 69472 167') # SPI1:F60, valid region marker
        api.command(f'WRITE_MEM SPIRAM {0x10fc4+slot} 2')
    # The dungeon is another verified embedded program inside the same UZE.
    # Run ordinary input across the flash handoff, then select its own symbols.
    from check_tail_chain import linked_symbols
    bottle=ROOT/'default/chain-bottle';new=linked_symbols(bottle);program=(bottle/'combat.bin').read_bytes()
    old=(ROOT/'default/chain-field/combat.bin').read_bytes();probe=next(i for i,(a,b) in enumerate(zip(old,program)) if a!=b);api.command('SET_INPUT 0 17 48');api.frames(80)
    for _ in range(160):
        if api.command('READ_REGS')['pc']>=0x7800:
            api.frames(20);continue
        if api.memory('FLASH',probe,1)==program[probe:probe+1] and api.memory('SRAM',new['screen'],1)==bytes([4]) and api.memory('SRAM',new['interior'],1)==bytes([241]) and api.memory('SRAM',new['live_busy'],1)==bytes(1):break
        api.frames(20)
    else:raise AssertionError('Bottle embedded program did not enter native gameplay')
    assert api.memory('FLASH',0,len(program))==program
    s.clear();s.update(new);run('opening_prepare_end');healthy()
    assert read('world_room')==bytes([22]) and read('interior')==bytes([241]) and read('chain_resumed')==b'\1'
    guards=[];at=s['__bss_end'];end=api.command('READ_REGS')['sp']-48
    while at<end:
        n=min(end-at,4096-(at&4095),128);guards.append((at&4095,n));at+=n
    for at,n in guards:api.command(f'WRITE_MEM SRAM {at} '+' '.join(['165']*n))
    print('Native Bottle Grotto entrance reached map1 room36',flush=True)
    if getattr(api,'bottle_spiked_fixture',False):
        from check_bottle_spiked import check as spiked_check
        return spiked_check(api,s,tick,times,guards)
    if getattr(api,'bottle_route_fixture',False):
        from bottle_route import check as route_check
        route=route_check(api,s,tick)
        from bottle_handoff import cross
        handoff=cross(api,s,False)
        assert read('interior')==b'\0' and read('world_room')==bytes([0x24])
        return dict(passed=True,controller_only_route=route,native_outdoor_backout=True,exit_handoff=handoff,worst_cycles=max(times))
    # Continue through the genuine north doorway using only controller input.
    # The entrance's central pedestal blocks a straight walk north.
    for _ in range(75):tick(17)
    walk((48,16));walk((72,16))
    for _ in range(40):
        if read('world_room')==bytes([17]):break
        tick(17)
    assert read('world_room')==bytes([17]),('Torch room north entry',list(read('actors',6)))
    walk((64,64));tick(17);tick()
    assert read('bottle_gate')==b'\1' and read('physics',80)[39]==read('physics',80)[49]==1
    assert read('entity_count')==b'\1' and read('actors',12)[10]==22
    print('Controller-only north entry reached original dark room and closed right shutter',flush=True)
    if getattr(api,'bottle_combat_fixture',False):
        checks=[]
        for name,mask,health in (('shield',1,7),('sword',256,7),('feather',257,8)):
            tick();write('actors',[64,64,3,8,0,0,72,64,128,1,22,0]);write('attack',[0]);write('jump_time',[0]);write('invincible',[0]);write('cut_time',[0])
            tick(mask)
            assert read('actors',4)[3]==health,(name,list(read('actors',12)),list(read('jump_time')))
            assert read('actors',12)[9]==1,(name,'Spark changed health')
            if name=='feather':
                assert read('jump_time')!=b'\0'
                for _ in range(15):tick()
                assert read('actors',4)[3]==8
            checks.append(name)
        print('Native Spark bypasses shield, survives sword and can be jumped with earned Feather',flush=True)
        return dict(passed=True,contact_cases=checks,shield_does_not_block=True,sword_cannot_kill=True,feather_air_immunity=True,worst_cycles=max(times))
    # Pin no positions during the actual puzzle. Give the selected file's
    # earned powder a known charge count, then verify consumption and no-charge.
    flags=api.memory('SPIRAM',0x19052,1)[0];api.command(f'WRITE_MEM SPIRAM {0x19052} {flags|32}');api.command(f'WRITE_MEM SPIRAM {0x19055} 0')
    for _ in range(32):tick(512 if _==0 else 0)
    assert read('bottle_lit')==b'\0' and read('bottle_gate')==b'\1'
    api.command(f'WRITE_MEM SPIRAM {0x19055} 20')
    def cast():
        tick();tick(512)
        for _ in range(44):tick()
    cast();assert read('bottle_lit')==b'\1',('First source torch',list(read('actors',6)),list(read('bottle_lit')),list(read('cut_time')))
    assert api.memory('SPIRAM',0x19055,1)==bytes([19])
    assert read('bottle_gate')==b'\1' and read('physics',80)[39]==1
    raw=(ROOT/'default/bottle/11.bin').read_bytes()
    def palette(level):assert read('live_palette',128)==raw[13900+level*128:13900+(level+1)*128],('Original light palette',level)
    palette(1)
    walk((80,64));tick(17);tick();cast()
    assert read('bottle_lit')==b'\3' and read('bottle_gate')==b'\2'
    assert api.memory('SPIRAM',0x19055,1)==bytes([18]);palette(2)
    assert list(read('physics',80)[39:50:10])==[0x7e,0x7f]
    print('Both actual X powder casts consumed charges, restored original light levels and opened shutter',flush=True)
    # Traverse the newly opened right passage; no debug room selector.
    walk((136,48))
    for _ in range(20):
        if read('world_room')==bytes([18]):break
        tick(129)
    assert read('world_room')==bytes([18]),('Torch right doorway',list(read('actors',6)))
    print('Native opened doorway reached the next Bottle Grotto room',flush=True)
    if getattr(api,'bottle_stalfos_fixture',False):
        from check_bottle_stalfos import check as stalfos_check
        return stalfos_check(api,s,tick,times,guards)
    # Re-enter through the same door: torches and the gate reset per visit.
    for _ in range(20):
        if read('world_room')==bytes([17]):break
        tick(65)
    assert read('world_room')==bytes([17]) and read('bottle_lit')==b'\0'
    walk((128,48));tick();tick();assert read('bottle_gate')==b'\1'
    walk((64,64));tick(17);tick();cast();assert read('bottle_lit')==b'\1'
    # Isolated source-pose/AI fixtures may set the actors; the puzzle above
    # used only controller movement after the outdoor doorway setup.
    write('actors',[72,56,1,8,0,0,32,13,128,1,22,0]);write('attack',[0]);write('jump_time',[0]);write('invincible',[0])
    from spark_oracle import trace
    reference=trace(512,True)
    for i,(x,y,state,counter) in enumerate(reference):
        tick();b=read('actors',12)[6:12]
        assert (b[0],b[1],b[2],b[5])==(x,y,state,counter),('AVR Spark source trajectory',i,list(b),(x,y,state,counter))
        if i in (0,1,2,31,82,113,128,153,168,200,232,255,383,511):pixels_check()
    assert read('bottle_lit')==b'\0' and read('bottle_timer',2)==bytes(2);palette(0)
    assert {q[0] for q in pixels_checked}=={0,1}
    print('Native AVR Spark matches 512 source fields and exact clipped pose/background pixels',flush=True)
    guard=b''.join(api.memory('SRAM',at,n) for at,n in guards)
    untouched=next((i for i,v in enumerate(guard) if v!=165),len(guard));assert untouched>=64,('Bottle stack guard',untouched)
    assert max(times)<212800,max(times)
    return dict(passed=True,native_bottle_entry_and_north_door=True,original_dark_room=True,zero_powder_cannot_light=True,real_powder_consumption=True,both_torches_open_original_right_shutter=True,source_lighting_levels=True,native_right_exit_to_room32=True,reentry_resets_torches_and_shutter=True,original_timed_torch_expiry=True,source_spark_fields=512,source_screens=len(pixels_checked),stack_guard_untouched_bytes=untouched,worst_cycles=max(times))
def main():
    from check_tail_chain import Api,run_fixture
    images=[ROOT/'default'/n for n in ('chain-overworld','chain-tail')]
    h=hashlib.sha256((images[0]/'LINKAWAK.UZE').read_bytes()).hexdigest();Api.bottle_fixture=True
    import sys
    Api.bottle_route_fixture='--route' in sys.argv
    Api.bottle_combat_fixture='--combat' in sys.argv
    corrupt='--corrupt-bottle' in sys.argv
    report=run_fixture(images,False,bowwow_fixture=True,corrupt_bottle=corrupt);report['rom_sha256']=h
    assert hashlib.sha256((images[0]/'LINKAWAK.UZE').read_bytes()).hexdigest()==h
    (images[0]/('bottle-corrupt-results.json' if corrupt else 'bottle-route-results.json' if Api.bottle_route_fixture else 'bottle-combat-results.json' if Api.bottle_combat_fixture else 'bottle-results.json')).write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
if __name__=='__main__':main()
