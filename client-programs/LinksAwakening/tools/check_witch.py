"""Actual AVR Witch entrance, authored animation and first powder exchange."""
import json
from test_scanout import symbols

def check(api,out,load,press,run_to):
    s=symbols('combat');report={}
    def read(n,k=1):return int.from_bytes(api.memory('SRAM',s[n],k),'little')
    def write(n,v):api.command(f'WRITE_MEM SRAM {s[n]} '+' '.join(map(str,v)))
    def spi(at,v):api.command(f'WRITE_MEM SPIRAM {at} '+' '.join(map(str,v)))
    def frames(n):
        api.frames(n)
        assert not read('live_error') and not read('live_missed') and not read('music_underruns',2)
    def close():
        for _ in range(80):
            if not read('dialogue'):return
            press(256)
        raise AssertionError('Witch dialogue did not close')
    load(0x65);press(10)
    entry=json.loads((out.parent/'combat/entrances.json').read_text())[-1]
    assert entry['id']==8 and entry['source_room']==0x65
    _,x,y,*_=entry['entry'];write('actors',[x,y+4,1,5,0,0]);press(16,12,120)
    assert read('interior')==8 and read('opening_phase')==3
    assert api.memory('SRAM',s['actors']+3,1)==bytes([5])
    room=(out.parent/'combat/I08.DAT').read_bytes()
    assert read('music_track')==room[12407]
    write('actors',[64,88,1,5,0,0]);press(16,24)
    assert api.memory('SRAM',s['actors']+1,1)[0]>=72,'Witch/cauldron collision failed'
    press(256);assert read('dialogue')==23;close()
    assert api.memory('SPIRAM',0x19052,6)==bytes(6),'Idle conversation granted an item'
    report['real_door_entry_collision_idle_dialogue_and_original_room_music']=True
    for pose in range(4):
        tick=(pose*16-1)&65535;write('opening_tick',[tick&255,tick>>8]);frames(1)
        for q in range(8):
            cell=128+q//2*20+q%2;at=12408+pose*264+q*33
            assert api.memory('SPIRAM',cell*32,32)==room[at+1:at+33],('Witch animation',pose,q)
            assert api.memory('SRAM',s['attributes']+cell,1)==room[at:at+1]
    report['all_four_authored_poses_update_backing_tiles']=True
    spi(0x19052,[16]);write('actors',[64,72,1,5,0,0]);press(256)
    assert read('dialogue')==24;close();assert read('opening_phase')==9
    # PeerHere intentionally hides the peer during personal cutscenes. Test
    # normal idle animation with the actual peer visible, then faster brewing
    # with the local player. Cover all offsets separately in both phases.
    for phase in (3,9):
        write('opening_phase',[phase]);write('live_peak',[0]);timings=[];peak=0
        for i in range(64):
            write('blocks_used',[0]) # Force a full changed pose at every offset.
            write('opening_tick',[i,0]);write('actors',[64+(i&7),88+(i>>3),1,5,0,0])
            write('link_peer',[0x65,8,112+(i&7),88+(i>>3),70]);write('link_ready',[1]);write('link_peer_age',[0])
            begin=run_to('opening_prepare_begin');end=run_to('opening_prepare_end')
            timings.append(end-begin);peak=max(peak,read('live_peak'))
            if phase==3 and not i:
                occupied=[int.from_bytes(api.memory('SRAM',s['cells']+j*2,2),'little') for j in range(read('live_count'))]
                assert any(c%20>=14 and 11<=c//20<=13 for c in occupied),'Remote player was absent from the idle animation measurement'
            assert not read('live_error') and not read('live_missed') and not read('music_underruns',2)
        assert max(timings)<212800,('Witch preparation deadline',phase,max(timings))
        report['idle_animation_both_players_remote_sword_all_offsets' if phase==3 else 'faster_brewing_local_player_all_offsets']=dict(worst_cycles=max(timings),peak_tiles=peak,frames=64)
    write('link_ready',[0]);write('opening_tick',[0,0]);write('actors',[64,72,1,5,0,0])
    press(128,188,0)
    assert read('opening_phase')==9 and not read('dialogue')
    assert api.memory('SRAM',s['actors'],2)==bytes([64,72]),'Movement was not blocked during brewing'
    frames(8);assert read('dialogue')==25,('Brewing did not finish',read('opening_phase'),read('opening_tick',2),read('dialogue'))
    press(256);api.screenshot(out/'witch-ready.bmp');close()
    assert read('opening_phase')==3 and api.memory('SPIRAM',0x19052,6)==bytes([48,0,0,20,0,0])
    assert read('seashells')==0
    assert api.memory('SRAM',s['sfx_id'],1)==bytes([9]),'Original treasure jingle not requested'
    report['192_tick_brew_original_dialogues_and_twenty_charge_grant']=True
    # A peer can finish first while this player's dialogue remains personal.
    # Finishing our own pending exchange must not refill spent charges.
    write('selection',[1]);write('link_slot',[1]);write('created',[3]);spi(0x19053,[16])
    write('actors',[64,72,1,5,0,0]);press(256);assert read('dialogue')==24
    write('link_events',[0,16]);frames(4)
    assert read('dialogue')==24 and api.memory('SPIRAM',0x19056,1)==bytes([20])
    spi(0x19056,[7]);close();frames(192);assert read('dialogue')==25;close()
    assert api.memory('SPIRAM',0x19052,6)==bytes([48,48,0,20,7,0])
    assert api.memory('SRAM',s['seashells'],3)==bytes(3)
    write('actors',[64,72,1,5,0,0]);press(256);assert read('dialogue')==23;close()
    assert api.memory('SPIRAM',0x19056,1)==bytes([7]),'Repeated dialogue refilled powder'
    report['remote_unlock_during_personal_dialogue_local_completion_and_repeats_do_not_duplicate_charges']=True
    write('actors',[72,96,0,5,0,0]);press(32,1,120)
    assert not read('interior') and read('world_room')==0x65
    assert tuple(api.memory('SRAM',s['actors'],2))==tuple(entry['entry'][6:8])
    assert api.memory('SRAM',s['actors']+3,1)==bytes([5])
    report['return_door_preserves_health_and_progress']=True
    return report
