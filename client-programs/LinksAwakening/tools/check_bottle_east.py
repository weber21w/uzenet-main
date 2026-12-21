"""Native crystal-room route and global block transition/source-pixel checks."""
import hashlib,json,re
from pathlib import Path
from normal_route import room_plan
ROOT=Path(__file__).resolve().parents[1]
def check(api,s,tick,times,guards):
    def read(n,k=1):return api.memory('SRAM',s[n],k)
    def spi(at,k=1):return api.memory('SPIRAM',0x10000+at,k)
    steps=0;screens=[]
    def step(mask=0):
        nonlocal steps
        tick(mask);steps+=1
        assert read('actors',4)[3],('East route death',steps,list(read('actors',24)))
    def walk(goal):
        for _ in range(20):
            a=tuple(read('actors',2))
            if a==goal:return
            for old,dest,mask,n,jump in room_plan(read('physics',80),a,{goal},jumps=False):
                step(mask|1)
                if tuple(read('actors',2))!=dest:break
        raise AssertionError(('East walk',goal,list(read('actors',42)),{n:list(read(n)) for n in ('world_room','jump_time','cut_time','attack','dialogue','scroll_state','bottle_switch_stage')}))
    def walk_stable(goal):
        # A Vsync can latch the previous physical direction before SET_INPUT.
        # Prime neutral, then issue one direction field and two release fields.
        # This moves exactly one pixel with either zero- or one-field latency.
        step(1);step(1)
        for _ in range(40):
            a=tuple(read('actors',2))
            if a==goal:return
            for old,dest,mask,n,jump in room_plan(read('physics',80),a,{goal},jumps=False):
                step(mask|1);step(1);step(1)
                if tuple(read('actors',2))!=dest:break
        raise AssertionError(('Stable east walk',goal,list(read('actors',42)),list(read('physics',80))))
    def edge(mask,room):
        for _ in range(180):
            if read('world_room')==bytes([room]):break
            step(mask|1)
        else:raise AssertionError(('East edge',room,list(read('actors',24))))
        for _ in range(180):
            if read('scroll_state')==b'\0':break
            step(1)
        else:raise AssertionError('East route scroll stalled')
        for _ in range(2):step(1)
    m=json.loads((ROOT/'default/bottle-east/manifest.json').read_text());link=(ROOT/'default/combat/BEDROOM.DAT').read_bytes();action=(ROOT/'default/combat/ACTION.DAT').read_bytes()
    text=(ROOT/'default/combat/opening.h').read_text().split('swing_frames[][6] PROGMEM=',1)[1].split(';',1)[0]
    swings=[list(map(int,re.findall(r'-?\d+',v))) for v in re.findall(r'\{([^{}]+)\}',text)]
    def pixels_check(label,room=19,indices=None):
        raw=bytearray((ROOT/f'default/bottle/{room:02X}.bin').read_bytes());state=read('bottle_switch_state')[0]
        record=next(r for r in m['switch_rooms'] if r['index']==room)
        indices=indices if indices is not None else ((2,3) if state else (0,5))
        for cell,kind in record['cells']:
            for q in range(4):
                c=cell//10*40+cell%10*2+q//2*20+q%2;at=17000+indices[kind]*132+q*33
                raw[c*32:c*32+32]=raw[at+1:at+33];raw[11520+c]=raw[at]
        pal=read('live_palette',128);expected=[]
        for y in range(128):
            for x in range(160):
                c=y//8*20+x//8;b=raw[c*32+(y&7)*4+(x&7)//2];v=b&15 if x&1 else b>>4
                expected.append(pal[(raw[11520+c]&7)*16+v])
        def overlay(ink,px,py):
            for x,y,c in ink:
                x+=px;y+=py
                if 0<=x<160 and 0<=y<128:expected[y*160+x]=c
        actors=read('actors',24);clock=int.from_bytes(read('opening_tick',2),'little')
        if room==19:
            for i,e in enumerate((actors[6:12],actors[12:18],actors[18:24])):
                overlay(m['source_poses'][3 if i==0 else 2 if i==1 else (clock>>1)&1]['ink'],e[0]-256 if e[0]>=240 else e[0],(e[1]-256 if e[1]>=240 else e[1])+(i==0))
        elif room==24:
            south=json.loads((ROOT/'default/bottle-south/manifest.json').read_text())
            assert read('entity_count')==b'\2' and actors[10]==20 and actors[16]==102
            e=actors[6:12];assert e[3], 'South transition expects the live original Moblin'
            overlay(south['source_poses'][e[2]]['ink'],e[0],e[1])
            e=actors[12:18];overlay(south['switch_pose']['ink'],e[0],e[1])
        else:assert read('entity_count')==b'\0','Unmodeled sprites in block-room raster'
        def graphic(px,py,g):
            at=12408+g*128 if g<48 else 18707+(g-48)*128
            frame=action[(g-69)*128:(g-68)*128] if g>=69 else link[at:at+128];ink=[]
            for y in range(16):
                for x in range(16):
                    b=frame[y*8+x//2];v=b&15 if x&1 else b>>4
                    if v:ink.append((x,y,{5:0,6:104,7:175}.get(v,pal[v])))
            overlay(ink,px,py)
        a=actors[:6];attack=read('attack')[0]
        assert read('jump_time')==read('cut_time')==b'\0'
        if attack:
            f=swings[a[2]*3+(0 if attack>11 else 1 if attack>8 else 2)]
            for i in range(2):
                if i or not(read('invincible')[0]&4):graphic(max(0,min(144,a[0]+f[2+i*2])),max(0,min(112,a[1]+f[3+i*2])),f[i])
        elif not(read('invincible')[0]&4):graphic(a[0],a[1],read('opening_graphic')[0])
        fb=api.memory('SPIRAM',0x12000,10240);attrs=read('attributes',360);actual=[]
        for y in range(128):
            for x in range(160):
                b=fb[y*80+x//2];v=b&15 if x&1 else b>>4;actual.append(pal[(attrs[y//8*20+x//8]&7)*16+v])
        assert actual==expected,('East source pixels',label,next((i,a,b) for i,(a,b) in enumerate(zip(actual,expected)) if a!=b))
        screens.append(label)
    slot=read('selection')[0];switch_at=0xfc4+slot
    assert spi(switch_at)==b'\0' and not(spi(0xf64+slot*32+14)[0]&16)
    # Reach the east door without fighting through the two Stalfos centers.
    walk((16,64));walk((128,64));walk((136,48));edge(128,19)
    assert read('entity_count')==b'\3' and list(read('actors',24)[10:24:6])==[66,102,22]
    for _ in range(16):step(1)
    pixels_check('entered actual crystal room')
    walk((64,16));step(17);step();step(256)
    encoded=(ROOT/'default/bottle/13.bin').read_bytes()[16000:16160]
    assert read('dialogue')!=b'\0' and read('dialogue_pages')==encoded[:1]
    assert spi(0x9100,len(encoded))==encoded,'Original missing-beak text did not reach room dialogue buffer'
    for frame in range(1200):
        if read('dialogue')==b'\0':break
        step(256 if not(frame%20) else 0)
    else:raise AssertionError('Missing-beak dialogue stalled')
    print('Actual east doorway, source actor roster and missing-beak owl dialogue passed',flush=True)
    def toggle(initial):
        for _ in range(40):
            if read('attack')==b'\0' and read('actors',18)[17]==0:break
            step(1)
        walk((64,48));step(129);step();step(256)
        assert read('bottle_switch_stage')==b'\1',('Crystal did not activate',list(read('actors',24)),list(read('attack')))
        assert read('sfx_id',3)[1]==27 and 0<read('sfx_left',3)[1]<=18
        hero=read('actors',2);seq=next(r for r in m['switch_rooms'] if r['index']==19)['transitions'][initial//2]['frames']
        for frame in seq:
            step(129) # Attempt to walk through the crystal while blocks move.
            assert read('actors',2)==hero,'Switch animation did not hold interactive movement'
            assert (read('bottle_switch_stage')[0],spi(switch_at)[0])==(frame['next_stage'],frame['state'])
            assert all(read('physics',80)[cell]==(4 if not frame['state'] else 0) for cell in range(62,68))
            pixels_check(f"switch{initial} stage{frame['input_stage']}",indices=frame['patches'])
        for _ in range(16):step(1)
        assert read('sfx_left',3)[1]==0,'Switch waveform did not release its music channel'
        print('Controller crystal toggle and all nine source stages passed',initial,'->',initial^2,flush=True)
    patrol_screens=[]
    def patrol(state):
        walk((64,64))
        from export_bottle_stalfos import source
        g=source(0x33,bytes((144,145,156,147)))[0]['g'];g.call(0x6cce,1)
        for at in range(0xc200,0xc490,16):g.write(at,0)
        e=read('actors',24)[18:];direction=e[2];assert direction<4
        speed=((16,0),(0,16),(-16,0),(0,-16))[direction]
        for at,value in {0xc200:(e[0]+8)&255,0xc210:(e[1]+16)&255,0xc280:5,0xc3a0:22,0xdb95:11,0xc16b:4,
            0xc19f:0,0xc1a8:0,0xc14f:0,0xc124:0,0xffea:5,0xffeb:22,0xc123:0,0xff98:220,0xff99:220,
            0xffed:0,0xfff5:0,0xc155:0,0xc125:0,0xd6fb:state,0xc2b0:direction,0xc2e0:e[5],
            0xc240:speed[0]&255,0xc250:speed[1]&255}.items():g.write(at,value)
        g.setpair(0,0);g.setpair(1,22);g.call(0x4871,3);negative=False
        for frame in range(512):
            clock=(int.from_bytes(read('opening_tick',2),'little')+1)&255
            for at,value in {0xffe7:clock,0xffec:g.read(0xc210),0xffee:g.read(0xc200),0xffef:g.read(0xc210),
                0xfff0:g.read(0xc290),0xffea:5,0xc3c0:0,0xc3c1:0,0xdbaf:6,0xffe8:6}.items():g.write(at,value)
            if g.read(0xc2e0):g.write(0xc2e0,g.read(0xc2e0)-1)
            g.setpair(0,0);g.call(0x6635,6);step(1);e=read('actors',24)[18:]
            actual=(e[0],e[1],e[2],e[5]);expected=((g.read(0xc200)-8)&255,(g.read(0xc210)-16)&255,g.read(0xc2b0),g.read(0xc2e0))
            assert actual==expected,('Native east Spark',state,frame,actual,expected)
            if frame in (0,127,255,511) or (not negative and e[0]>=240):
                label=f'Spark state{state} frame{frame}';pixels_check(label);patrol_screens.append(label)
            if e[0]>=240:negative=True
        print('Native Spark matched source for 512 updates, state',state,'negative-edge observed',negative,flush=True)
    toggle(0)
    walk((64,104));edge(32,24)
    assert read('bottle_switch_state')==b'\2' and spi(switch_at)==b'\2'
    cells=next(r for r in m['switch_rooms'] if r['index']==24)['cells']
    assert all(read('physics',80)[cell]==4 for cell,kind in cells)
    pixels_check('raised normal blocks after real south-room transition',24)
    edge(16,19);pixels_check('lowered inverted blocks restored after re-entry')
    patrol(2)
    toggle(2)
    patrol(0)
    assert all(spi(0xfc4+i)==b'\0' for i in range(3))
    # Cross back to the Stalfos room, then verify its shared normal blocks.
    walk((16,64));walk((1,48));edge(64,18)
    assert read('physics',80)[37]==read('physics',80)[47]==0
    print('Global switch state, south exit/return and Stalfos-room block restoration passed',flush=True)
    # Earn the actual Stone Beak via the already implemented west branch.
    api.bottle_north_fixture=True
    from check_bottle_west import earn_key
    beak_route=earn_key(api,s,tick)
    assert spi(0xf64+slot*32+14)[0]&16
    edge(32,16);step(289)
    for _ in range(31):step(33)
    step(1);walk_stable((64,48));walk_stable((112,48));step(385)
    for _ in range(31):step(129)
    edge(128,17)
    # The original torch gate resets on re-entry; light it normally again.
    for x,lit in ((64,1),(80,3)):
        walk((x,64));step(17);step();step(512)
        for _ in range(44):step(1)
        assert read('bottle_lit')==bytes([lit])
    walk((112,64));walk((112,48));step(385)
    for _ in range(31):step(129)
    edge(128,18);walk((16,64));walk((128,64));walk((136,48));edge(128,19)
    walk((64,16));step(17);step();step(256)
    hint=(ROOT/'default/bottle/13.bin').read_bytes()[16160:16320]
    assert read('dialogue')!=b'\0' and spi(0x9100,160)==hint
    for frame in range(1200):
        if read('dialogue')==b'\0':break
        step(256 if not(frame%20) else 0)
    else:raise AssertionError('Earned-beak hint dialogue stalled')
    print('Actually earned Stone Beak returned to the owl and opened original28A hint',flush=True)
    toggle(0)
    # Let the real Spark defeat Link. No HP or position writes: confirm the
    # existing game-over path resets crystals while retaining the earned item.
    walk((8,64))
    for frame in range(3000):
        raw=read('actors',24);a=raw[:6];e=raw[18:]
        if not a[3] or read('opening_phase')==b'\x08':break
        tick()
    else:raise AssertionError('Controller Spark defeat did not occur')
    for _ in range(400):
        tick()
        if read('opening_phase')==b'\3' and read('world_room')==bytes([22]):break
    else:raise AssertionError('Bottle death respawn stalled')
    assert spi(switch_at)==b'\0' and spi(0xf64+slot*32+14)[0]&16
    assert read('interior')==bytes([241]) and read('actors',4)[3]>0
    print('Real Spark defeat respawned at entrance, reset crystals and retained Stone Beak',flush=True)
    guard=b''.join(api.memory('SRAM',at,n) for at,n in guards);untouched=next((i for i,v in enumerate(guard) if v!=165),len(guard))
    assert untouched>=64,untouched;assert max(times)<212800,max(times)
    return dict(passed=True,controller_only_crystal_route=True,global_state_and_reentry=True,missing_beak_dialogue=True,
        source_screens=screens,source_transition_fields=18,original_switch_wave_effect=True,stack_guard_untouched_bytes=untouched,
        worst_cycles=max(times),timing_scope='steady-track gameplay',stone_beak_hint_controller_check_pending=False,earned_beak_owl_hint=True,beak_route=beak_route,native_spark_source_updates=1024,patrol_screens=patrol_screens,death_reset_and_beak_retained=True,fresh_entrance_reset_from_valid_marker=True,steps=steps)
def main():
    from check_tail_chain import Api,run_fixture
    Api.bottle_fixture=True;Api.bottle_stalfos_fixture=True;Api.bottle_east_fixture=True;Api.bottle_east_reset_fixture=True
    images=[ROOT/'default'/n for n in ('chain-overworld','chain-tail')];h=hashlib.sha256((images[0]/'LINKAWAK.UZE').read_bytes()).hexdigest()
    r=run_fixture(images,False,bowwow_fixture=True);r['rom_sha256']=h;assert hashlib.sha256((images[0]/'LINKAWAK.UZE').read_bytes()).hexdigest()==h
    (images[0]/'bottle-east-results.json').write_text(json.dumps(r,indent=2)+'\n');print(json.dumps(r,indent=2))
if __name__=='__main__':main()
