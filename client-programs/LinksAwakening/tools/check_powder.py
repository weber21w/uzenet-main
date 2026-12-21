"""Controller powder use, timed bush burning, personal carrying and refills."""
import json
from test_scanout import symbols

def check(api,out,load,press,run_to):
    s=symbols('combat');report={}
    def read(n,k=1):return int.from_bytes(api.memory('SRAM',s[n],k),'little')
    def write(n,v):api.command(f'WRITE_MEM SRAM {s[n]} '+' '.join(map(str,v)))
    def spi(at,v):api.command(f'WRITE_MEM SPIRAM {at} '+' '.join(map(str,v)))
    def charge():return api.memory('SPIRAM',0x19055,1)[0]
    def frames(n):
        api.frames(n)
        assert not read('live_error') and not read('live_missed') and not read('music_underruns',2)
    def close():
        for _ in range(80):
            if not read('dialogue'):return
            press(256)
        raise AssertionError('Pickup/refill dialogue stuck')
    load(0xa2);press(10);write('entity_count',[0]);spi(0x19052,[48,0,0,20,0,0]);write('hud_health',[255]);frames(2)
    # Source native direction order is down/up/left/right. The effect has
    # its own fixed world position after the player resumes moving.
    for direction,(x,y) in enumerate(((80,76),(80,52),(66,64),(94,64))):
        write('cut_time',[0]);write('actors',[80,64,direction,6,0,0]);press(512,2,0)
        assert charge()==19-direction and read('cut_time')&128
        assert read('cut_effect')==x and api.memory('SPIRAM',0x19058,1)==bytes([y])
        assert api.memory('SRAM',s['sfx_id'],1)==bytes([17]),'Original powder jingle missing'
        frames(26)
    report['all_four_source_offsets_six_pose_effect_expiry_one_charge_per_press_and_original_jingle']=True
    spi(0x19055,[3]);write('cut_time',[0]);write('actors',[80,64,3,6,0,0]);press(512,50,0)
    assert charge()==2 and not read('cut_time'),'Holding X auto-fired or effect did not expire'
    write('cut_time',[151]);write('cut_effect',[94]);spi(0x19058,[64]);write('actors',[80,64,3,6,0,0])
    press(128,10,0);assert api.memory('SRAM',s['actors'],2)==bytes([80,64])
    press(128,8,0);assert api.memory('SRAM',s['actors'],1)[0]>80,'Movement did not resume after the item lock'
    spi(0x19055,[0]);write('cut_time',[0]);press(512,2,0);assert charge()==0 and not read('cut_time')
    spi(0x19055,[128]);press(512,2,0);assert charge()==128 and not read('cut_time'),'Carried refill mushroom was treated as ammunition'
    report['held_button_deduplication_fourteen_tick_movement_lock_empty_and_carried_mushroom_safety']=True
    # Burning an authored shell bush must reveal its special pickup without
    # also manufacturing an ordinary sword-cut drop.
    spi(0x19055,[20]);load(0xa6);press(10)
    x,y=api.memory('SRAM',s['actors']+6,2);cell=y//16*10+x//16
    write('actors',[x-16,y,3,6,0,0]);press(512,2,0)
    frames(11);assert api.memory('SRAM',s['physics']+cell,1)!=bytes([0]),'Powder burned before the source hit tick'
    frames(7)
    assert api.memory('SRAM',s['physics']+cell,1)==bytes([0])
    assert read('cut_time')&64 and api.memory('SRAM',s['actors']+11,1)==bytes([1])
    assert api.memory('SRAM',s['sfx_id'],1)==bytes([18]),'Original burn/poof jingle missing'
    assert not any(api.memory('SRAM',s['actors']+10+i*6,1)==bytes([251]) for i in range(read('entity_count')))
    raw=(out.parent/'combat/RA6.DAT').read_bytes()
    for q in range(4):
        tile=(y//8+q//2)*20+x//8+q%2;at=18575+q*33
        assert api.memory('SPIRAM',tile*32,32)==raw[at+1:at+33],('Burned bush backing',q)
    report['timed_bush_burn_authored_shell_reveal_ground_patch_no_random_drop_and_source_poof_jingle']=True
    # Actual native combat: the source's damage-9 FE response defeats an
    # exposed enemy, but never exposes a hidden one or splits a burning Zol.
    load(0xa2);press(10);write('physics',[0]*80)
    def enemy(kind,direction=0,timer=0,cloud=144,cx=80,cy=64):
        write('actors',[0,96,0,6,0,0,80,64,direction,4,kind,timer]);write('entity_count',[1])
        write('opening_tick',[8,0]);write('attack',[0]);write('invincible',[255]);write('cut_pending',[255])
        write('cut_time',[cloud]);write('cut_effect',[cx]);spi(0x19058,[cy]);frames(1)
        return api.memory('SRAM',s['actors']+6,6)
    burned=[]
    for kind,direction,timer in ((9,0,0),(11,0,0),(13,0,32),(14,8,80),(25,0,60),(27,0,0),(28,0,0),(155,16,16),(198,0,30),(204,128,24)):
        state=enemy(kind,direction,timer)
        assert state[3:]==bytes([0,254,16]),('Exposed powder burn',kind,list(state))
        assert read('entity_count')==1,'Burning Zol split or allocated an actor'
        assert read('sfx_id')==18,('Burn sound',kind)
        burned.append(kind)
    protected=[]
    for kind,direction,timer in ((14,0,60),(14,4,20),(14,12,20),(155,0,60),(155,4,20),(155,24,20),(204,0,24),(18,0,30),(122,1,20),(124,1,80),(126,1,20),(185,0,30),(197,0,0),(45,0,0),(58,0,0),(61,0,0),(110,0,0)):
        state=enemy(kind,direction,timer)
        assert state[3]==4 and state[4]==kind,('Protected enemy or pickup burned',kind,direction,list(state))
        protected.append([kind,direction])
    assert enemy(9,cloud=145)[3]==4,'Powder hit before the source damage window'
    assert enemy(9,cloud=129)[3]==4,'Expired powder still hit an enemy'
    assert enemy(9,cx=120)[3]==4,'Distant powder burned an enemy'
    assert enemy(9,cloud=0)[3]==4,'Enemy burned without powder'
    # Exercise the dungeon gameplay branch with a Keese fixture; the shared
    # resident table must also work with an indoor co-op context ID.
    write('exploration',[0]);write('interior',[240]);write('world_room',[0]);write('scroll_state',[0])
    assert enemy(25,0,60)[3:]==bytes([0,254,16]),'Dungeon Keese did not use resident burn responses'
    write('interior',[0]);write('exploration',[0])
    report['source_powder_burn_exposed_enemies']=burned
    report['hidden_phases_immune_enemies_and_noncombat_pickups_protected']=protected
    report['damage_window_distance_no_zol_split_no_actor_allocation_and_resident_dungeon_response']=True
    load(0x71);press(10);write('physics',[0]*80);frames(3)
    timings=[];peak=0
    for i in range(64):
        write('actors',[9+(i&7),9+(i>>3),3,6,0,0,41,25,3,2,27,0,89,57,2,2,27,0,121,89,0,2,11,0,49,57,3,1,28,0,105,9,2,1,28,0,9,81,1,1,28,0])
        write('opening_tick',[8,0]);write('entity_count',[6]);write('attack',[0]);write('invincible',[255])
        write('cut_time',[143]);write('cut_effect',[9+(i&7)]);spi(0x19058,[9+(i>>3)])
        write('link_peer',[0x71,0,128,96,70]);write('link_ready',[1]);write('link_peer_age',[0]);write('live_peak',[0])
        begin=run_to('opening_prepare_begin');end=run_to('opening_prepare_end')
        timings.append(end-begin);peak=max(peak,read('live_peak'))
        assert not read('live_error') and not read('live_missed') and not read('music_underruns',2)
    assert max(timings)<212800,('Six enemy powder collision checks plus peer deadline',max(timings))
    report['six_enemies_active_powder_collision_checks_and_visible_peer_all_offsets']=dict(worst_cycles=max(timings),peak_tiles=peak,frames=64)
    write('link_ready',[0]);write('cut_time',[0])
    # A full enemy/peer scene still allows powder: it does not allocate an
    # actor or consume an enemy slot. Force every effect pose at every offset.
    load(0x33);press(10);write('live_peak',[0]);write('physics',[5]*80)
    timings=[];peak=0
    for i in range(64):
        write('actors',[96+(i&7),80+(i>>3),i&3,6,0,0]);write('attack',[0]);write('invincible',[255]);write('entity_count',[4]);write('opening_tick',[15,0])
        api.command(f'WRITE_MEM SRAM {s["actors"]+6} '+' '.join(map(str,[112,16,5 if i&1 else 0,4,124,200,80,32,0,4,126,0,32+(i&7),64+(i>>3),128|(i&1),1,204,24,112+(i&7),56+(i>>3),4,1,125,0])))
        write('cut_time',[130+(i%6)*4]);write('cut_effect',[64+(i&7)]);spi(0x19058,[96+(i>>3)])
        write('link_peer',[0x33,0,128+(i&7),96+(i>>3),70]);write('link_ready',[1]);write('link_peer_age',[0])
        begin=run_to('opening_prepare_begin');end=run_to('opening_prepare_end')
        timings.append(end-begin);peak=max(peak,read('live_peak'))
        assert not read('live_error') and not read('live_missed') and not read('music_underruns',2)
    assert max(timings)<212800,('Powder crowded-scene deadline',max(timings))
    report['powder_swamp_actors_and_visible_peer_all_offsets']=dict(worst_cycles=max(timings),peak_tiles=peak,frames=64)
    # Include starting a cast and its HUD update in a changed-pose field.
    write('actors',[96,80,3,6,0,0]);write('cut_time',[0]);spi(0x19055,[20]);write('hud_items',[211]);write('previous_buttons',[0,0]);write('opening_tick',[15,0])
    api.command(f'WRITE_MEM SRAM {s["actors"]+6} '+' '.join(map(str,[112,16,0,4,124,200,80,32,0,4,126,0,32,64,128,1,204,24,112,56,4,1,125,0])))
    write('link_peer_age',[0])
    begin=run_to('opening_prepare_begin');run_to('Opening')
    api.command('WRITE_REG R24 0');api.command('WRITE_REG R25 2')
    end=run_to('opening_prepare_end')
    assert charge()==19,('Timing fixture did not start a cast',charge())
    assert end-begin<212800,('Cast start/HUD preparation deadline',end-begin)
    report['first_cast_with_hud_and_changed_giant_flower_field_cycles']=end-begin
    api.command('SET_INPUT 0 0 1');frames(2)
    write('link_ready',[0]);write('cut_time',[0]);spi(0x19055,[0])
    load(0x50);press(10)
    assert api.memory('SRAM',s['actors']+9,2)==bytes([2,58]),'Empty powder did not allow a new mushroom on room entry'
    write('actors',[32,32,0,6,0,0]);press(32,12,4)
    assert read('dialogue')==22 and charge()==128
    close();load(0x50)
    assert api.memory('SRAM',s['actors']+9,1)==bytes([0]),'A carried refill mushroom respawned'
    write('link_slot',[0]);write('link_events',[0,16]);frames(4)
    assert charge()==128,'Duplicate progression consumed or refilled a carried mushroom'
    load(0x65);press(10)
    e=json.loads((out.parent/'combat/entrances.json').read_text())[-1];_,x,y,*_=e['entry']
    write('actors',[x,y+4,1,6,0,0]);press(16,12,120);assert read('interior')==8
    write('actors',[64,72,1,6,0,0]);press(256);assert read('dialogue')==24
    close();frames(200);assert read('dialogue')==25;close()
    assert charge()==20 and api.memory('SPIRAM',0x19052,3)==bytes([48,0,0])
    press(512,2,0);assert charge()==19
    frames(2)
    font=(out/'TEXTFONT.DAT').read_bytes()
    for cell,glyph in ((355,180),(356,164),(357,172)):
        actual=b''.join(api.memory('SPIRAM',0x12000+(136+y)*80+(cell%20)*4,4) for y in range(8))
        assert actual==font[glyph*32:(glyph+1)*32],('Powder HUD icon/count',cell,glyph)
    report['original_powder_bag_and_live_nineteen_charge_hud_pixels']=True
    api.screenshot(out/'powder-hut.bmp');frames(28)
    write('actors',[64,72,1,6,0,0]);press(256);assert read('dialogue')==23;close()
    assert charge()==19 and read('seashells')==0,'Repeated talk refilled charges or changed shell rewards'
    report['empty_to_personal_mushroom_to_repeat_brew_twenty_charges_and_no_free_refills']=True
    return report
