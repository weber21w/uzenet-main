"""Native Feather input, source falling sprites and basement pit warps."""
from pathlib import Path

ROOT=Path(__file__).resolve().parents[1]


def check(api,read,write,press,run_to,s,await_image,boss_program,tail_program,tail_symbols):
    def w(name,values):write(s,name,values)
    def r(name,n=1):return read(s,name,n)
    def player(x,y,hp=5):
        run_to(s,'boss_prepare_end')
        w('actors',[x,y,0,hp,0,0]);w('arena_previous',[0,0,0,0])
        w('jump_time',[0]);w('boss_fall',[0])
        api.command('CLEAR_INPUT 0')
    def opaque(graphic,art,base,x,y):
        at=int.from_bytes(art[graphic*150+148:graphic*150+150],'little')-base
        expected=[c for b in art[at:at+128] for c in (b>>4,b&15)]
        for yy in range(16):
            row=api.memory('SPIRAM',0x12000+(y+yy)*80+x//2,9)
            actual=[c for b in row for c in (b>>4,b&15)][x&1:(x&1)+16]
            for xx,c in enumerate(expected[yy*16:yy*16+16]):
                if c:assert actual[xx]==c,(graphic,xx,yy,actual[xx],c)

    # No Feather means the same buttons still swing the sword.
    w('boss_pause',[1]);player(48,48)
    api.command('WRITE_MEM SPIRAM 69459 29 0 0')
    press(257)
    assert r('jump_time')==b'\0' and r('actors',6)[4]>0
    api.command('WRITE_MEM SPIRAM 69459 31 0 0')

    # Body contact is avoided only during the airborne interval.
    player(80,80)
    w('actors',[80,80,0,5,0,0,96,32,0,3,0,0,0,0,0,0,0,0])
    w('boss_x',[0,6]);w('boss_y',[0,2]);w('boss_index',[0])
    for at in range(0,256,64):
        api.command(f'WRITE_MEM SPIRAM {0x14d00+at} '+' '.join(['80','80']*32))
    w('boss_pause',[0])
    press(257,16,0);run_to(s,'boss_prepare_end')
    timer=r('jump_time')[0]
    assert 12<=timer<=18 and r('actors',6)[3:5]==bytes([5,0]),(timer,list(r('actors',12)),list(api.memory('SPIRAM',0x10f53,3)))
    lift=timer*(32-timer)//32
    normal=(ROOT/'default/combat/SPRITES.DAT').read_bytes()
    graphic=13+((int.from_bytes(r('opening_tick',2),'little')>>3)&1)
    opaque(graphic,normal,0x6c00,80,80-lift)
    w('boss_pause',[1])
    w('actors',[48,48,0,5,0,255]);press(0,24,0)
    assert r('jump_time')==b'\0'

    # Cross the upper-left pit corner, then land on its southern floor.
    player(48,16)
    press(257|64,16,0)
    assert 31<=r('actors',2)[0]<=33 and r('jump_time')[0]>0,(list(r('actors',6)),list(r('jump_time')),list(r('boss_fall')))
    press(32,16,0);run_to(s,'boss_prepare_end')
    assert r('jump_time')==r('boss_fall')==b'\0'
    assert r('actors',4)[3]==5
    x,y=r('actors',2)
    assert r('physics',80)[((y+12)//16)*10+(x+8)//16]==0

    # Walking onto a warp pit starts the same animation without a jump.
    player(48,16)
    press(64,16,0)
    assert r('boss_fall')[0]>0 and r('actors',4)[3]==5

    # Staying above the same pit until landing starts the original fall.
    player(48,16)
    press(257|64,16,0);press(0,20,0)
    assert r('boss_fall')[0]>0 and r('actors',4)[3]==5
    fall=(ROOT/'default/boss/FALLREF.DAT').read_bytes()
    for phase in (0,1,2):
        run_to(s,'boss_prepare_end')
        w('boss_fall',[96-phase*16])
        run_to(s,'boss_prepare_begin');run_to(s,'boss_prepare_end')
        x,y=r('actors',2)
        opaque(phase,fall,0x1000,x,y)
    # After four visible phases the last two phases hide Link.
    w('boss_fall',[32])
    run_to(s,'boss_prepare_begin');run_to(s,'boss_prepare_end')
    raw=(ROOT/'default/boss/ARENAREF.DAT').read_bytes()
    x,y=r('actors',2)
    for yy in range(16):
        row=api.memory('SPIRAM',0x12000+(y+yy)*80+x//2,9)
        actual=[c for b in row for c in (b>>4,b&15)][x&1:(x&1)+16]
        for xx in range(16):
            px=x+xx;py=y+yy;cell=py//8*20+px//8
            byte=raw[cell*32+(py&7)*4+(px&7)//2]
            assert actual[xx]==((byte>>(0 if px&1 else 4))&15)
    # Source E2 00 1A 28 13 takes Link to the side-view basement. Warp pits
    # preserve health and use Link's original Y for the landing X coordinate.
    w('boss_fall',[1]);api.command('SET_INPUT 0 0 2')
    await_image(tail_program,tail_symbols,25)
    assert read(tail_symbols,'tail_side_view')==b'\x01'
    a=read(tail_symbols,'actors',6)
    assert a[0]==24 and a[3]==5,list(a)
    assert api.memory('SPIRAM',0x10f53,3)==bytes([31,0,0])
    def tail_press(mask,n,wait=4):
        api.command(f'SET_INPUT 0 {mask} {n}');api.frames(n+wait)
        assert read(tail_symbols,'live_error')==read(tail_symbols,'live_missed')==b'\0'
        assert read(tail_symbols,'music_underruns',2)==bytes(2)
    tail_press(0,64)
    assert read(tail_symbols,'actors',2)[1]==32,list(read(tail_symbols,'actors',6))
    tail_press(128,144,100)
    assert read(tail_symbols,'world_room')==bytes([26])
    tail_press(128,112)
    assert read(tail_symbols,'actors',1)==bytes([112])
    tail_press(16,120,100)
    assert read(tail_symbols,'world_room')==bytes([10])
    a=read(tail_symbols,'actors',6)
    assert a[0]==80 and 0<a[1]<=48 and a[2:4]==bytes([1,5]),list(a)
    write(tail_symbols,'invincible',[255])
    api.command('SET_INPUT 0 16 80')
    await_image(boss_program,s,5)
    assert r('actors',4)==bytes([80,112,1,5])
    assert r('actors',12)[9]==4
    assert r('jump_time')==r('boss_fall')==b'\0'
    print('Boss Feather, source fall animation, basement traversal and boss re-entry passed',flush=True)
    return {'feather_ownership_jump_and_original_pixels':True,
            'jump_and_ground_warp_pits_preserve_health':True,
            'three_source_fall_sprites_and_hidden_phase':True,
            'basement_pair_ladder_and_boss_reset':True}
