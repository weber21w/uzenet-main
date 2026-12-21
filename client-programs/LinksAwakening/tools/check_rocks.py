"""Native Octorok shooting, bounded actor allocation, shields and field budget."""
from test_scanout import symbols


def check(api,out,load,press,run_to):
    s=symbols('combat');report={}
    def read(n,k=1):return int.from_bytes(api.memory('SRAM',s[n],k),'little')
    def write(n,v):api.command(f'WRITE_MEM SRAM {s[n]} '+' '.join(map(str,v)))
    def frames(n):
        api.frames(n)
        assert not read('live_error') and not read('live_missed') and not read('music_underruns',2)
    load(0xc1);press(10);write('physics',[0]*80)
    def fixture(enemy=9,direction=3):
        write('entity_count',[1]);write('actors',[128,64,2,6,0,0,64,64,direction,2,enemy,0])
        write('opening_tick',[127,0]);write('invincible',[0]);write('attack',[0]);write('shield_use',[0])
    for enemy,projectile in ((9,10),(11,12)):
        fixture(enemy);frames(1)
        assert read('entity_count')==2
        shot=api.memory('SRAM',s['actors']+12,6)
        assert shot==bytes([74,64,3,1,projectile,0]),('Spawn/offset/speed',enemy,list(shot))
        frames(4);assert api.memory('SRAM',s['actors']+12,2)==bytes([82,64])
    report['octorok_rocks_and_moblin_arrows_spawn_into_appended_slots_at_two_pixels_per_tick']=True
    for direction,(px,py,ex,ey) in enumerate(((64,96,64,64),(64,32,64,64),(32,64,64,64),(96,64,64,64))):
        fixture();write('actors',[px,py,0,6,0,0,ex,ey,0,2,9,0]);frames(1)
        e=api.memory('SRAM',s['actors']+12,6)
        assert e[2]==direction and e[4]==10,(direction,list(e))
    report['aims_in_all_four_directions']=True
    fixture();write('entity_count',[6])
    actors=[128,96,2,6,0,0,64,64,3,2,9,0]
    actors+= [16,16,0,0,251,16] # Pending authored drop must survive.
    actors+= [32,16,0,0,252,16] # Visible rupee must survive.
    actors+= [48,16,0,0,254,16] # Death animation must survive.
    actors+= [64,16,0,2,197,0] # Live enemy must survive.
    actors+= [80,16,0,0,12,0]  # Reusable dead projectile.
    write('actors',actors);frames(1)
    assert read('entity_count')==6
    assert api.memory('SRAM',s['actors']+40,1)==bytes([10])
    assert [api.memory('SRAM',s['actors']+10+i*6,1)[0] for i in range(1,5)]==[251,252,254,197]
    fixture();write('entity_count',[6]);write('actors',actors[:-6]+[80,16,0,2,197,0]);frames(1)
    assert all(api.memory('SRAM',s['actors']+10+i*6,1)!=bytes([10]) for i in range(6))
    report['reuses_dead_projectiles_but_preserves_live_actors_pending_drops_and_full_pool']=True
    # Both hostile projectile types require a raised, correctly facing shield.
    for kind in (10,12):
        for direction,shield,health in ((3,1,6),(2,1,5),(3,0,5)):
            write('entity_count',[0]);write('actors',[0,0,0,6,0,0])
            api.command(f'SET_INPUT 0 {1 if shield else 0} 100');frames(2)
            fixture();write('entity_count',[1]);write('actors',[64,64,direction,6,0,0,74,64,2,1,kind,0])
            frames(1)
            assert api.memory('SRAM',s['actors']+3,1)==bytes([health]),(direction,shield,health,list(api.memory('SRAM',s['actors'],12)),read('shield_use'),read('shields'),read('previous_buttons',2))
            assert api.memory('SRAM',s['actors']+9,1)==bytes([1 if shield and direction==3 else 0])
            if shield and direction==3:
                assert api.memory('SRAM',s['actors']+8,1)==bytes([3])
                assert api.memory('SRAM',s['actors']+11,1)==bytes([24])
                assert api.memory('SRAM',s['sfx_id'],1)==bytes([19]),'Original shield jingle not requested'
    api.command('SET_INPUT 0 0 1')
    fixture();write('entity_count',[1]);write('actors',[0,0,0,6,0,0,144,64,3,1,10,0]);frames(1)
    assert api.memory('SRAM',s['actors']+9,1)==bytes([0])
    fixture();write('entity_count',[1]);write('actors',[0,0,0,6,0,0,64,64,3,1,10,0]);write('physics',[1]*80);frames(1)
    assert api.memory('SRAM',s['actors']+6,6)==bytes([64,64,2,1,10,24]);write('physics',[0]*80)
    assert api.memory('SRAM',s['sfx_id'],1)==bytes([8])
    # Both projectile kinds reverse at one quarter pixel per tick. Recoil is
    # non-damaging even when Link stands directly over it, and yields no loot.
    for kind in (10,12):
        fixture();write('entity_count',[1]);write('actors',[64,64,0,6,0,0,64,64,3,1,kind,24])
        money=read('wallets',2)
        for tick in range(1,24):
            frames(1);e=api.memory('SRAM',s['actors']+6,6)
            assert e==bytes([64+tick//4,64,3,1,kind,24-tick]),(kind,tick,list(e))
            assert api.memory('SRAM',s['actors']+3,1)==bytes([6]),'Recoil projectile hurt Link'
        frames(1);assert api.memory('SRAM',s['actors']+9,1)==bytes([0]);frames(20)
        assert read('wallets',2)==money
    report['shield_front_block_original_ting_wall_recoil_quarter_speed_24_tick_expiry_no_damage_no_loot_and_edge_cleanup']=True
    # Force a giant-flower patch with every scratch slot occupied by clean
    # restoration work. Newly patched cells must stay pinned until row commit;
    # otherwise a later tile can recycle them and leave a stale map entry.
    load(0x33);press(10);write('entity_count',[1]);write('actors',[0,0,0,6,0,0,80,48,0,4,124,100])
    write('attack',[0]);write('link_ready',[0]);write('invincible',[255])
    run_to('PatchGrid')
    backing=(out.parent/'combat/R33.DAT').read_bytes()
    def put(at,data):
        for i in range(0,len(data),64):api.command(f'WRITE_MEM SRAM {at+i} '+' '.join(map(str,data[i:i+64])))
    capacity=s['scratch_capacity']
    put(s['pixels'],backing[:capacity*32]);put(s['cells'],b''.join(i.to_bytes(2,'little') for i in range(capacity)))
    put(s['vram'],bytes(range(128,128+capacity))+bytes([255])*(360-capacity));write('live_count',[capacity])
    run_to('opening_prepare_end')
    assert not read('live_error') and not read('live_missed') and not read('music_underruns',2)
    # First half of pose 0: four columns, two tile rows, starting at cell 109.
    for i in range(8):
        cell=109+(i//4)*20+i%4;expected=backing[14800+i*33+1:14800+i*33+33]
        assert api.memory('SPIRAM',cell*32,32)==expected,('Patched backing',i)
        for y in range(8):
            at=0x12000+(cell//20*8+y)*80+(cell%20)*4
            assert api.memory('SPIRAM',at,4)==expected[y*4:y*4+4],('Saturated patch pixel',i,y)
    report['full_cache_patch_keeps_in_progress_tiles_pinned_and_commits_exact_background_pixels']=True
    load(0xc1);press(10);write('physics',[0]*80)
    # C2/C3 have three shooters at indices 0..2. Their 128-tick shot phases
    # are 0,81,34. A 2px/tick projectile crosses the entire 144px domain in
    # at most 73 updates, so these rooms have at most two harmful flying rocks;
    # harmless 24-tick recoil can overlap additional shots.
    # Check that bound for every authored room (including mixed placements).
    import json
    coverage=json.loads((out.parent/'combat/objects.json').read_text())
    rooms=sorted({p['room'] for t in coverage['types'] if t['id']==9 for p in t['placements']})
    world=(out.parent/'combat/WORLD.DAT').read_bytes()
    for room in rooms:
        data=world[room*21659:(room+1)*21659];count=data[18552]
        kinds=[data[18555+i*3] if i<4 else data[12130+(i-4)*3] for i in range(count)]
        shots=[(-i*47)%128 for i,t in enumerate(kinds) if t==9]
        assert max(sum((tick-shot)%128<73 for shot in shots) for tick in range(128))<=2,(room,kinds)
    report['all_ten_authored_octorok_rooms_have_at_most_two_flying_rocks']=True
    # Independent full-field reference also checks uncovered old footprints.
    from pack_sprites import unpack
    raw=(out.parent/'combat/RC1.DAT').read_bytes();atlas=(out/'SPRITES.DAT').read_bytes();annex=(out/'CUKEMAN.DAT').read_bytes()
    bg=[(raw[(y//8*20+x//8)*32+(y&7)*4+(x&7)//2]>>(0 if x&1 else 4))&15 for y in range(128) for x in range(160)]
    attrs=raw[11520:11840]
    binary=(out.parent/'combat/combat.bin').read_bytes();swings=binary[s['swing_frames']:s['swing_frames']+72]
    def art(g):
        data,base,index=(annex,0,g-152) if g>=152 else (atlas,0x6c00,g)
        at=int.from_bytes(data[index*150+148:index*150+150],'little')-base
        return unpack(data[at:at+128])
    def picture():
        expected=bg.copy();a=api.memory('SRAM',s['actors'],42);tick=read('opening_tick',2);swing=read('attack')
        def draw(x,y,g,remote=False):
            v=art(g)
            for yy in range(16):
                for xx in range(16):
                    c=v[yy*16+xx];px=x+xx;py=y+yy;at=py*160+px
                    if c and px<160 and py<128 and not(attrs[py//8*20+px//8]&128 and expected[at]&12==8):expected[at]=c|8 if remote else c
        for i in range(1,read('entity_count')+1):
            x,y,d,hp,t,f=a[i*6:i*6+6]
            if hp and t in (9,11):draw(x,y,(33 if t==9 else 51)+d*2+((tick>>3)&1))
        if swing:
            at=(a[2]*3+(0 if swing>11 else 1 if swing>8 else 2))*6;f=swings[at:at+6]
            for i in range(2):
                dx=f[2+i*2];dy=f[3+i*2]
                draw(max(0,min(144,a[0]+(dx-256 if dx&128 else dx))),max(0,min(112,a[1]+(dy-256 if dy&128 else dy))),f[i])
        else:draw(a[0],a[1],read('opening_graphic'))
        p=api.memory('SRAM',s['link_peer'],5);draw(p[2],p[3],p[4]&31,True)
        for i in range(1,read('entity_count')+1):
            x,y,d,hp,t,f=a[i*6:i*6+6]
            if hp and t in (10,12):
                time=24-f if f else 0;lift=time*(17-time)//16
                draw(x,max(0,min(112,y-lift)),155 if t==10 else 59+((3,0,2,1)[f>>3] if f else d))
        actual=unpack(api.memory('SPIRAM',0x12000,10240))
        assert actual==expected,('Crowded field/restoration pixel mismatch',next((i for i,(x,y) in enumerate(zip(actual,expected)) if x!=y),None))
    timings=[];peak=retired=pixel_fields=0
    for case in range(256):
        off=case&63;rocks=2+(case>=64);recoil=16 if case>=128 else 0
        x,y=off&7,off>>3
        write('entity_count',[3+rocks]);write('invincible',[0]);write('attack',[12]);write('opening_tick',[64,0])
        write('actors',[16+x,80+y,3,6,0,0,32+x,16+y,0,2,9,20,72+x,32+y,0,2,9,20,112+x,16+y,0,2,9,20,40+x,64+y,3,1,10,recoil,80+x,64+y,3,1,10,recoil,120+x,64+y,3,1,10,recoil])
        if case>=192:
            recoil=2+(off%23)
            write('entity_count',[4]);write('actors',[16+x,80+y,3,6,0,0,32+x,16+y,0,2,11,20,72+x,32+y,0,2,11,20,40+x,64+y,3,1,12,recoil,80+x,64+y,3,1,12,recoil])
        write('link_peer',[read('world_room'),0,112+x,96+y,70]);write('link_ready',[1]);write('link_peer_age',[0])
        begin=run_to('opening_prepare_begin');end=run_to('opening_prepare_end')
        timings.append(end-begin);peak=max(peak,read('live_count'))
        retired+=sum(api.memory('SRAM',s['actors']+9+i*6,1)==bytes([0]) for i in range(2 if case>=192 else 3,read('entity_count')))
        assert not read('live_error') and not read('live_missed') and not read('music_underruns',2),(off,read('live_error'),read('live_missed'),read('music_underruns',2),read('live_count'),timings[-1])
        if off in (0,3,16,21,31,42,55,63):picture();pixel_fields+=1
    (out/'ranged-timings.json').write_text(json.dumps(timings))
    assert max(timings)<212800,('Crowded ranged combat deadline',max(timings),timings.index(max(timings)))
    report['ranged_flight_and_recoil_with_attacking_player_and_peer_all_offsets']=dict(worst_cycles=max(timings),peak_tiles=peak,frames=256,retired_excess_projectiles=retired)
    assert retired,'Admission saturation fixture did not exercise refusal'
    report['full_field_flat_oracle_pixels_and_previous_footprint_restoration']=pixel_fields*160*128
    api.screenshot(out/'octorok-combat.bmp');write('link_ready',[0])
    return report
