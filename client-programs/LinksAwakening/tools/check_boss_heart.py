"""Play the source Heart Container drop, hold pose and health grant."""
from boss_pixels import check as check_pixels


def check(api,read,write,press,run_to,s,await_image,boss_program,tail_program,t):
    def r(name,n=1):return read(s,name,n)
    def w(name,v):write(s,name,v)
    api.command('CLEAR_INPUT 0')
    for _ in range(250):
        run_to(s,'boss_prepare_begin');run_to(s,'boss_prepare_end')
        if r('boss_reward')==b'\x01':break
    else:raise AssertionError('Moldorm did not drop the Heart Container')
    assert r('max_health',3)==bytes([6,6,6])
    assert api.memory('SPIRAM',0x10f53,3)==bytes([63,0,0])
    assert r('actors',4)[3]==5
    check_pixels(api,s)
    # The dropped heart bounces using the original initial Z speed and gravity.
    heights=[]
    for _ in range(64):
        run_to(s,'boss_prepare_begin');run_to(s,'boss_prepare_end')
        heights.append(int.from_bytes(r('boss_x',2),'little'))
        check_pixels(api,s)
    assert max(heights)>=64 and heights[-1]>>4==0,heights
    # Fall before collecting, then use the actual basement route back. A cleared
    # boss must stay defeated while its uncollected reward is recreated.
    press(64,50,0)
    assert r('boss_fall')[0]>0
    await_image(tail_program,t,25)
    assert read(t,'actors',4)[3]==5 and read(t,'max_health',3)==bytes([6,6,6])
    assert api.memory('SPIRAM',0x10f53,3)==bytes([63,0,0])
    def tail_travel(mask,n,wait=4):
        api.command(f'SET_INPUT 0 {mask} {n}');api.frames(n+wait)
        assert read(t,'live_error')==read(t,'live_missed')==b'\0'
        assert read(t,'music_underruns',2)==bytes(2)
    tail_travel(128,144,100);tail_travel(128,112)
    assert read(t,'world_room')==bytes([26]),(list(read(t,'world_room')),list(read(t,'actors',6)))
    x=read(t,'actors',1)[0]
    if x!=112:tail_travel(128 if x<112 else 64,abs(112-x))
    assert read(t,'actors',1)==bytes([112]),list(read(t,'actors',6))
    tail_travel(16,120,100)
    assert read(t,'world_room')==bytes([10]),(list(read(t,'world_room')),list(read(t,'actors',6)))
    write(t,'invincible',[255]);api.command('SET_INPUT 0 16 80')
    await_image(boss_program,s,5)
    assert int.from_bytes(r('boss_death',2),'little')==224 and r('boss_reward')==b'\x01'
    assert r('music_track')==bytes([0x5e])
    assert r('max_health',3)==bytes([6,6,6])
    check_pixels(api,s)
    # Walk to the recreated heart, then confirm pickup freezes movement/sword.
    a=r('actors',18);x,y=a[6:8]
    assert (x,y)==(72,64),list(a)
    press(16,a[1]-y,0)
    run_to(s,'boss_prepare_end')
    assert r('boss_reward')==b'\x02',list(r('actors',18))
    assert r('music_track')==bytes([0x25])
    held=r('actors',2)
    assert r('max_health',3)==bytes([6,6,6])
    check_pixels(api,s)
    press(32|256,16,0);run_to(s,'boss_prepare_end')
    assert r('actors',2)==held and r('actors',6)[4]==0
    check_pixels(api,s)
    back=await_image(tail_program,t,5)
    assert read(t,'max_health',3)==bytes([8,6,6])
    assert read(t,'actors',4)==held+bytes([0,8]),list(read(t,'actors',6))
    assert api.memory('SPIRAM',0x10f53,3)==bytes([127,0,0])
    assert read(t,'music_track')==bytes([0x18])
    # Fourth full HUD heart uses the original dedicated heart glyph.
    glyph=api.memory('SPIRAM',0x16000+160*32,32)
    tile=b''.join(api.memory('SPIRAM',0x12000+16*640+16*4+row*80,4) for row in range(8))
    assert tile==glyph,(tile.hex(),glyph.hex())
    # Both ordinary recovery hearts and fairies respect the new maximum.
    def recover(hp,kind):
        run_to(t,'opening_prepare_end')
        a=list(read(t,'actors',6));a[3]=hp;a[4:6]=[0,0]
        write(t,'actors',a+[a[0],a[1],0,0,kind,180])
        write(t,'entity_count',[1])
        api.command('SET_INPUT 0 0 4');api.frames(4)
        assert read(t,'actors',4)[3]==8,list(read(t,'actors',12))
        assert read(t,'max_health',3)==bytes([8,6,6])
        assert read(t,'live_error')==read(t,'live_missed')==b'\0'
    recover(7,253);recover(8,253);recover(4,255)
    write(t,'entity_count',[0])
    write(t,'invincible',[255])
    def tail_press(mask,n):
        api.command(f'SET_INPUT 0 {mask} {n}');api.frames(n+2)
        run_to(t,'opening_prepare_end')
        assert read(t,'live_error')==read(t,'live_missed')==b'\0'
    x=read(t,'actors',1)[0]
    if x!=72:tail_press(128 if x<72 else 64,abs(x-72))
    for _ in range(40):
        if read(t,'world_room')==bytes([10]):break
        tail_press(32,4)
    assert read(t,'world_room')==bytes([10]),list(read(t,'actors',6))
    for _ in range(40):
        if read(t,'world_room')==bytes([5]):break
        tail_press(16,4)
    assert read(t,'world_room')==bytes([5]),list(read(t,'actors',6))
    assert api.memory('FLASH',0,len(tail_program))==tail_program
    assert read(t,'max_health',3)==bytes([8,6,6])
    assert read(t,'actors',4)[3]==8
    run_to(t,'opening_prepare_end')
    a=list(read(t,'actors',6));a[3]=0;write(t,'actors',a)
    api.command('SET_INPUT 0 0 240');api.frames(240)
    assert read(t,'world_room')==bytes([22]) and read(t,'actors',4)[3]==6,(list(read(t,'world_room')),list(read(t,'actors',6)))
    assert read(t,'max_health',3)==bytes([8,6,6])
    assert api.memory('SPIRAM',0x10f53,3)==bytes([127,0,0])
    assert read(t,'live_error')==read(t,'live_missed')==b'\0'
    recover(6,255);write(t,'entity_count',[0])
    print('Heart Container source pixels, hold, four-heart HUD and capped healing passed',flush=True)
    return {'return_frames_upper_bound':back,'source_drop_bounce_and_hold_pixels':True,
            'original_pickup_and_after_boss_music':True,'max_health_half_hearts':[8,6,6],
            'fourth_hud_heart_and_recovery_caps':True,'uncollected_reward_recovered_after_pit':True,'cleared_room_native_reentry_no_flash':True,'game_over_preserves_max_and_respawns_with_three_hearts':True}
