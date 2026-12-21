"""Exercise Feather ownership, authored hazards, room crossings and landing recovery."""
import hashlib,json,time
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]


def check(api,s):
    def read(n,k=1):return api.memory('SRAM',s[n],k)
    def write(n,v):api.command(f'WRITE_MEM SRAM {s[n]} '+' '.join(map(str,v)))
    def run(n):
        api.command(f'RUN_TO {s[n]//2}')
        for _ in range(1000):
            st=api.command('RUN_STATUS')
            if st['paused'] and not st['run_target_active']:return api.command('READ_REGS')['cycle']
            time.sleep(.005)
        raise TimeoutError(n)
    def healthy():
        assert read('live_error')==read('live_missed')==read('chain_error')==b'\0',{n:list(read(n)) for n in ('live_error','live_missed','chain_error')}
        assert read('music_underruns',2)==bytes(2)
    times=[]
    def tick(mask=0):
        api.command(f'SET_INPUT 0 {mask} 2')
        start=run('opening_prepare_begin');end=run('opening_prepare_end');healthy()
        if read('scroll_state')==b'\0' and read('world_room')==bytes([current[0]]):times.append(end-start)
    def travel(room):
        write('exploration',[1]);write('jump_time',[0]);write('attack',[0])
        east=room%16==0;write('world_room',[room+1 if east else room-1])
        write('actors',[0 if east else 144,64,2 if east else 3,8,0,0])
        api.command(f'SET_INPUT 0 {64 if east else 128} 3');api.frames(6)
        for _ in range(200):
            if read('world_room')==bytes([room]) and read('scroll_state')==b'\0':break
            api.frames(4)
        else:raise AssertionError(('Travel',room,list(read('world_room'))))
        run('opening_prepare_end');healthy();write('exploration',[0]);write('entity_count',[0])
        current[0]=room
    run('opening_prepare_end')
    guards=[];at=s['__bss_end'];end=api.command('READ_REGS')['sp']-48
    while at<end:
        n=min(end-at,4096-(at&4095),128);guards.append((at&4095,n));at+=n
    for at,n in guards:api.command(f'WRITE_MEM SRAM {at} '+' '.join(['165']*n))
    current=[read('world_room')[0]]
    items=api.memory('SPIRAM',0x10f53,3);slot=read('selection')[0]
    assert items[slot]&2
    nav=(ROOT/'default/combat/NAV.DAT').read_bytes()
    assert api.memory('SPIRAM',0x1fc80,len(nav)-1280)==nav[1280:]
    source_link=(ROOT/'default/combat/BEDROOM.DAT').read_bytes()
    pixel_samples=0
    def pixels():
        nonlocal pixel_samples
        raw=(ROOT/f'default/combat/R{current[0]:02X}.DAT').read_bytes()
        frame=api.memory('SPIRAM',0x12000,10240);pal=read('live_palette',128);attrs=read('attributes',360)
        expected=[];actual=[]
        for y in range(128):
            for x in range(160):
                v=raw[(y//8*20+x//8)*32+(y&7)*4+(x&7)//2];c=v&15 if x&1 else v>>4
                expected.append(pal[raw[11520+y//8*20+x//8]*16+c])
                v=frame[y*80+x//2];c=v&15 if x&1 else v>>4
                actual.append(pal[(attrs[y//8*20+x//8]&7)*16+c])
        if 'bow_actor' in s:
            from check_bowwow import composite
            composite(api,s,expected)
        x,y=read('actors',2);t=read('jump_time')[0]&63;y=max(0,y-t*(32-t)//32)
        g=read('opening_graphic')[0];sprite=source_link[12408+g*128:12408+(g+1)*128]
        for py in range(16):
            for px in range(16):
                v=sprite[py*8+px//2];c=v&15 if px&1 else v>>4
                if c and x+px<160 and y+py<128:
                    group=raw[11520+(y+py)//8*20+(x+px)//8]
                    expected[(y+py)*160+x+px]=pal[group*16+c]
        assert actual==expected,('Feather source pixels',current[0],t,next((i,a,b) for i,(a,b) in enumerate(zip(actual,expected)) if a!=b))
        pixel_samples+=1
    def pose(x,y,d=3):
        run('opening_prepare_end');write('actors',[x,y,d,8,0,0]);write('jump_time',[0]);write('attack',[0]);write('invincible',[0])
        api.command('SET_INPUT 0 0 2');run('opening_prepare_begin');run('opening_prepare_end')
    travel(0x36);pose(83,64)
    api.command(f'WRITE_MEM SPIRAM {0x10f53+slot} {items[slot]&~2}')
    tick(257);assert read('jump_time')==b'\0','Jump without Feather'
    api.command(f'WRITE_MEM SPIRAM {0x10f53+slot} {items[slot]}')
    other=(slot+1)%3;write('selection',[other]);pose(83,64)
    tick(257);assert read('jump_time')==b'\0','Other file inherited Feather'
    write('selection',[slot]);pose(83,64)
    # First post-dungeon gap is in room 36, east of the Moblin Hideout.
    cases=[(0x36,83,64,128,115,64,'pit'),(0xb6,51,16,128,83,16,'deep water'),
           (0xcf,19,48,128,51,48,'spikes'),(0x30,51,48,128,83,48,'right'),
           (0x30,77,48,64,45,48,'left'),(0x30,64,32,32,64,64,'down'),
           (0x30,64,56,16,64,24,'up')]
    for room,x,y,button,ex,ey,label in cases:
        travel(room);pose(x,y)
        tick(button)
        assert read('actors',2)==bytes([x,y]),('Ground crossed hazard',label,list(read('actors',6)))
        if label=='spikes':assert read('actors',4)[3]==7
        pose(x,y)
        tick(button|257)
        assert read('jump_time')==bytes([159]),('Feather did not start',label,list(read('jump_time')))
        assert read('attack')==b'\0';pixels()
        for field in range(1,32):
            tick(button)
            assert read('jump_time')==bytes([159-field if field<31 else 0]),(label,field,list(read('jump_time')))
            if field in (7,15,23,30,31):pixels()
            if field==15 and room==0x36:api.screenshot(ROOT/'default/chain-overworld/feather-pit.png')
        assert read('actors',4)[:2]==bytes([ex,ey]),(label,list(read('actors',6)))
        assert read('actors',4)[3]==8,(label,list(read('actors',6)))
    # Landing in an authored pit restores the takeoff point and costs half a heart.
    travel(0x36);pose(83,64);tick(128|257)
    for _ in range(15):tick(128)
    for _ in range(16):tick()
    assert read('actors',4)==bytes([83,64,3,7]),list(read('actors',6))
    assert read('jump_time')==b'\0' and read('invincible')[0]>0
    print('Feather ownership, seven authored gap jumps and failed landing passed',flush=True)
    # Find a genuine ground doorway and carry an active jump through scrolling.
    allowed={0,2,3,5,6,9,10};pair=None
    for room in range(1,256):
        if not room%16:continue
        left=(ROOT/f'default/combat/R{room-1:02X}.DAT').read_bytes()[11880:11960]
        right=(ROOT/f'default/combat/R{room:02X}.DAT').read_bytes()[11880:11960]
        for row in range(1,7):
            if right[row*10] in allowed and left[row*10+8] in allowed and left[row*10+9] in allowed:
                pair=(room,row);break
        if pair:break
    assert pair
    room,row=pair;travel(room);pose(1,row*16,2);tick(64|257);tick(64)
    assert read('world_room')==bytes([room-1]),('Jump edge',room,list(read('actors',6)))
    assert read('jump_time')[0]&128 and read('jump_room')==bytes([room])
    current[0]=room-1
    for _ in range(30):tick(64)
    assert read('jump_time')==b'\0' and read('actors',4)[3]==8
    # A bad destination landing must restore the preceding room, not its coordinates in this room.
    travel(room);pose(1,row*16,2);tick(64|257);tick(64)
    assert read('world_room')==bytes([room-1])
    write('physics',[0x50]*80);current[0]=room-1
    for _ in range(30):tick()
    current[0]=room
    assert read('world_room')==bytes([room]) and read('actors',4)==bytes([1,row*16,2,7])
    # Keep the legacy downward-hop timer step distinct from a Feather jump.
    travel(0x36);pose(32,32);write('jump_time',[32]);tick(128)
    assert read('actors',2)==bytes([32,33]) and read('jump_time')==bytes([31])
    # Ground enemies/projectiles do not hit the airborne player.
    pose(32,32);write('actors',[32,32,3,8,0,0,32,32,0,2,9,20]);write('entity_count',[1]);tick(257)
    assert read('actors',4)[3]==8 and read('jump_time')[0]&128
    pose(32,32);write('actors',[32,32,3,8,0,0,30,32,3,1,10,0]);tick(257)
    assert read('actors',4)[3]==8
    # Repeat the crowded six-slot ranged scene with ground and airborne swords.
    travel(0x71);write('physics',[0]*80);crowded=[]
    for airborne in (False,True):
        for frame in range(128):
            kind=27 if frame<64 else 28;extra=int(frame>=64)
            write('actors',[9,9,3,8,0,0,41,25,3,2,kind,20,89,57,2,2,kind,20,
                            121,89,0,2,11,20,49,57,3,1,12,0,105,9,2,extra,28,20,9,81,1,extra,28,20])
            write('opening_tick',[frame,0]);write('attack',[12]);write('invincible',[0]);write('entity_count',[6])
            write('jump_time',[129+frame%31 if airborne else 0])
            before=len(times);tick()
            assert len(times)==before+1
            crowded.append(times[-1])
    write('entity_count',[0]);travel(0xd3);pose(96,18,0)
    guard=b''.join(api.memory('SRAM',at,n) for at,n in guards)
    untouched=next((i for i,v in enumerate(guard) if v!=165),len(guard))
    assert untouched>=64,('Feather stack margin',untouched)
    assert max(times)<212800,('Feather frame budget',max(times))
    print(f'Feather room scrolling, cross-room landing recovery and ground contact immunity passed at {max(times)} cycles',flush=True)
    return {'passed':True,'source_pixels_checked':True,'pixel_samples':pixel_samples,'ownership_and_file_isolation':True,'authored_gap_jumps':len(cases),
            'bad_landing_half_heart_and_origin_restored':True,'airborne_scroll_and_cross_room_recovery':True,
            'legacy_downward_hop_step_preserved':True,'ground_enemy_and_projectile_immunity':True,'crowded_cases':len(crowded),'crowded_worst_cycles':max(crowded),
            'stack_guard_untouched_bytes':untouched,'worst_cycles':max(times)}


def main():
    from check_tail_chain import run_fixture
    images=[ROOT/'default'/n for n in ('chain-overworld','chain-tail')]
    digest=hashlib.sha256((images[0]/'LINKAWAK.UZE').read_bytes()).hexdigest()
    report=run_fixture(images,False,world_feather_fixture=True);report['rom_sha256']=digest
    assert hashlib.sha256((images[0]/'LINKAWAK.UZE').read_bytes()).hexdigest()==digest
    (images[0]/'world-feather-results.json').write_text(json.dumps(report,indent=2)+'\n')
    print(json.dumps(report,indent=2))
if __name__=='__main__':main()
