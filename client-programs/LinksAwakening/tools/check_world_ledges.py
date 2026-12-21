"""Compare all authored ledge drops with original-ROM geometry and gravity."""
import hashlib,json,time
from pathlib import Path
from ledge_reference import references
ROOT=Path(__file__).resolve().parents[1]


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
        assert read('live_error')==read('live_missed')==read('chain_error')==b'\0',{n:list(read(n)) for n in ('live_error','live_missed','chain_error')}
        assert read('music_underruns',2)==bytes(2)
    def tick(mask=0):
        api.command(f'SET_INPUT 0 {mask} 2');a=run('opening_prepare_begin');b=run('opening_prepare_end');healthy()
        return b-a
    def travel(room):
        write('jump_time',[0]);write('attack',[0]);write('exploration',[1]);write('interior',[0])
        west=room%16==0;write('world_room',[room+1 if west else room-1]);write('actors',[0 if west else 144,64,2 if west else 3,8,0,0])
        api.command(f'SET_INPUT 0 {64 if west else 128} 3');api.frames(6)
        for _ in range(200):
            if read('world_room')==bytes([room]) and read('scroll_state')==b'\0':break
            api.frames(4)
        else:raise AssertionError(('Travel',room,list(read('world_room'))))
        run('opening_prepare_end');healthy();write('exploration',[0]);write('entity_count',[0])
    def pose(x,y,d=0):
        write('actors',[x,y,d,8,0,0]);write('attack',[0]);write('jump_time',[0]);write('invincible',[0]);tick()
    run('opening_prepare_end');guards=[];at=s['__bss_end'];end=api.command('READ_REGS')['sp']-48
    while at<end:
        n=min(end-at,4096-(at&4095),128);guards.append((at&4095,n));at+=n
    for at,n in guards:api.command(f'WRITE_MEM SRAM {at} '+' '.join(['165']*n))
    items=api.memory('SPIRAM',0x10f53,3);slot=read('selection')[0]
    # Ledges work before owning the Feather.
    api.command(f'WRITE_MEM SPIRAM {0x10f53+slot} {items[slot]&~2}')
    curves=[];crossings=0;well=False;timings=[];pixel_samples=0
    source_link=(ROOT/'default/combat/BEDROOM.DAT').read_bytes()
    def pixels(room):
        nonlocal pixel_samples
        raw=(ROOT/f'default/combat/R{room:02X}.DAT').read_bytes()
        frame=api.memory('SPIRAM',0x12000,10240);pal=read('live_palette',128);attrs=read('attributes',360)
        expected=[];actual=[]
        for y in range(128):
            for x in range(160):
                v=raw[(y//8*20+x//8)*32+(y&7)*4+(x&7)//2];c=v&15 if x&1 else v>>4
                expected.append(pal[raw[11520+y//8*20+x//8]*16+c])
                v=frame[y*80+x//2];c=v&15 if x&1 else v>>4
                actual.append(pal[(attrs[y//8*20+x//8]&7)*16+c])
        x,y=read('actors',2);h=read('ledge_height')[0] if read('jump_time')==b'\x40' else 0
        if h<y+16:
            y-=h;g=read('opening_graphic')[0];sprite=source_link[12408+g*128:12408+(g+1)*128]
            for py in range(16):
                for px in range(16):
                    v=sprite[py*8+px//2];c=v&15 if px&1 else v>>4
                    if c and x+px<160 and 0<=y+py<128:
                        group=raw[11520+(y+py)//8*20+(x+px)//8]
                        expected[(y+py)*160+x+px]=pal[group*16+c]
        assert actual==expected,('Ledge source pixels',room,h,next((i,a,b) for i,(a,b) in enumerate(zip(actual,expected)) if a!=b))
        pixel_samples+=1
    refs=references()
    for r in refs:
        room=r['room'];travel(room);pose(r['x'],r['y'])
        begin_room=read('world_room')[0];cycles=tick(32)
        if room==0xa0:
            assert read('interior')==b'\x01' and read('jump_time')==b'\0','Well entry was intercepted by ledge motion'
            well=True;continue
        assert read('jump_time')==b'\x40',('Ledge failed to start',r,list(read('actors',6)),list(read('jump_time')))
        target=(r['target_room'],r['target_x'],r['target_y'])
        actual=(read('world_room')[0],*read('actors',2))
        assert actual==target,('Original landing point',r,actual)
        assert read('ledge_height')==bytes([r['heights'][0]]),('Original initial Z',r,list(read('ledge_height')))
        if begin_room==target[0]:timings.append(cycles)
        else:crossings+=1
        heights=[r['heights'][0]]
        pixel_case=room==0x26 or (room==3 and r['cell']==73)
        if pixel_case:write('entity_count',[0])
        if room==0x26:pixels(target[0]);api.screenshot(ROOT/'default/chain-overworld/ledge-midfall.png')
        for expected in r['heights'][1:]:
            previous=read('world_room')
            elapsed=tick(16|128|257) # Steering/actions cannot interrupt an automatic drop.
            if read('world_room')==previous:timings.append(elapsed)
            actual=read('ledge_height')[0] if read('jump_time')==b'\x40' else 0
            heights.append(actual)
            assert actual==expected,('Original gravity',room,r['cell'],len(heights),actual,expected)
            if expected:
                assert (read('world_room')[0],*read('actors',2))==target
            if pixel_case:pixels(target[0])
        assert read('jump_time')==b'\0'
        raw=(ROOT/f'default/combat/R{target[0]:02X}.DAT').read_bytes()
        safe=all(raw[11880+yy//16*10+xx//16] in (0,2,3,5,6,9,10)
                 for xx in (target[1]+3,target[1]+12) for yy in (target[2]+8,target[2]+15))
        landed=(read('world_room')[0],*read('actors',2))
        assert landed==(target if safe else (room,r['x'],r['y'])),('Final ledge position',r,landed,safe)
        assert read('actors',4)[3]==(8 if safe else 7),('Ledge landing damage',r,list(read('actors',6)))
        curves.append(heights)
        if room==0x26:api.screenshot(ROOT/'default/chain-overworld/ledge-landed.png')
        print(f'Original ledge {room:02X}:{r["cell"]} landing and {len(heights)} Z samples passed',flush=True)
    assert well and len(curves)==29 and crossings>0
    # Compare every partial top-edge pose with clipped original sprite pixels.
    travel(3);pose(48,96);tick(32);write('entity_count',[0])
    for skip in range(1,16):
        write('jump_time',[64]);write('ledge_height',[13+skip]);write('ledge_speed',[254]);write('ledge_frac',[0])
        tick();pixels(0x13)
        if skip==7:api.screenshot(ROOT/'default/chain-overworld/ledge-clipped.png')
    # A Feather jump down into the lip converts to the same forced drop.
    api.command(f'WRITE_MEM SPIRAM {0x10f53+slot} {items[slot]}')
    travel(0x26);pose(82,32);tick(32|257)
    assert read('jump_time')==b'\x40' and read('actors',2)==bytes([80,77])
    assert read('ledge_height')==bytes([56])
    while read('jump_time')!=b'\0':tick()
    assert read('actors',4)==bytes([80,77,0,8])
    # The cliff face is not climbable in reverse, on foot or with the Feather.
    pose(80,77,1)
    for _ in range(16):tick(16)
    assert read('actors',2)[1]>=72 and read('jump_time')==b'\0'
    tick(16|257)
    for _ in range(31):tick(16)
    assert read('actors',2)[1]>=72 and read('jump_time')==b'\0'
    travel(0xd3);pose(96,18,0)
    guard=b''.join(api.memory('SRAM',at,n) for at,n in guards)
    untouched=next((i for i,v in enumerate(guard) if v!=165),len(guard))
    assert untouched>=64,('Ledge stack margin',untouched)
    assert max(timings)<212800,('Ledge frame budget',max(timings))
    report=dict(passed=True,authored_ledges=len(refs),original_rom_trajectories=len(curves),
                original_z_samples=sum(map(len,curves)),source_pixel_samples=pixel_samples,room_boundary_drops=crossings,well_entry_preserved=well,
                partial_top_edge_offsets=15,feather_to_ledge_and_reverse_collision=True,stack_guard_untouched_bytes=untouched,worst_cycles=max(timings))
    from check_sfx import check as check_audio
    report['concurrent_sound_channels']=check_audio(api,ROOT/'default/combat',minimum_events=0,linked_symbols=s)
    print('All authored ledge drops passed',report,flush=True)
    return report


def main():
    from check_tail_chain import run_fixture
    images=[ROOT/'default'/n for n in ('chain-overworld','chain-tail')]
    digest=hashlib.sha256((images[0]/'LINKAWAK.UZE').read_bytes()).hexdigest()
    report=run_fixture(images,False,world_ledge_fixture=True);report['rom_sha256']=digest
    assert hashlib.sha256((images[0]/'LINKAWAK.UZE').read_bytes()).hexdigest()==digest
    (images[0]/'world-ledge-results.json').write_text(json.dumps(report,indent=2)+'\n')
    print(json.dumps(report,indent=2))
if __name__=='__main__':main()
