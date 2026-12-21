"""Tail Cave's room-clear shutters, native pixels, collision and deadlines."""
import json
from emulator_test import ROOT
from test_scanout import symbols

def check(api,travel,run_to,frames,press,symbol_table=None):
    s=symbol_table if symbol_table is not None else symbols('combat')
    src=ROOT/'default/combat';rooms=json.loads((src/'dungeons.json').read_text())['rooms']
    room=next(r for r in rooms if r['map']==0 and r['raw_room']==0x12)
    raw=(ROOT/f'default/dungeons/D00-{room["index"]:02X}.bin').read_bytes();objects=(4,5,39,49)
    def read(n,k=1):return int.from_bytes(api.memory('SRAM',s[n],k),'little')
    def write(n,v):api.command(f'WRITE_MEM SRAM {s[n]} '+' '.join(map(str,v)))
    def door_pixels(opened):
        for index,obj in enumerate(objects):
            first=obj//10*40+obj%10*2
            for q in range(4):
                cell=first+(q>>1)*20+(q&1);at=12408+(index+4*opened)*132+q*33
                assert api.memory('SPIRAM',cell*32,32)==raw[at+1:at+33],('Door backing pixels',opened,index,q)
                assert api.memory('SRAM',s['attributes']+cell,1)==raw[at:at+1]
                # No actor is over these edge cells in this fixture.
                for y in range(8):
                    row=api.memory('SPIRAM',0x12000+(cell//20*8+y)*80+cell%20*4,4)
                    assert row==raw[at+1+y*4:at+5+y*4],('Door framebuffer',opened,index,q,y)
    def reset(x,y):
        travel(room);write('banner_build',[0]);write('live_banner',[0]);write('link_ready',[0]);write('actors',[x,y,0,6,0,0]);write('attack',[0]);write('cut_time',[0]);frames(2)
        assert read('blocks_used')==0
    # Exploration stays open, and neither entrance closes on Link.
    reset(72,0);press(10);frames(4);assert not read('blocks_used')
    write('actors',[72,16]);frames(4);assert read('blocks_used')==5
    assert all(api.memory('SRAM',s['physics']+o,1)==b'\x01' for o in objects);door_pixels(False)
    # Closed collision must block attempts to leave both sides.
    write('actors',[72,16]);press(16,8,0);assert api.memory('SRAM',s['actors']+1,1)[0]>=8
    write('actors',[128,48]);press(128,8,0);assert api.memory('SRAM',s['actors'],1)[0]<=131
    # Three dead Keese do not satisfy the event; personal pickups do not
    # prevent it once the final hostile dies.
    write('actors',[72,64,0,6,0,0]+[v for i in range(4) for v in (32+i*24,80,0,int(i==3),25,0)])
    frames(3);assert read('blocks_used')==5
    write('actors',[72,64,0,6,0,0]+[v for i in range(4) for v in (32+i*24,80,0,0,252,100)])
    frames(4);assert read('blocks_used')==10
    assert all(api.memory('SRAM',s['physics']+o,1)==b'\x00' for o in objects);door_pixels(True)
    result={'entry_corridor_grace_two_closed_doors_collision_all_four_keese_required':True,'personal_drops_do_not_block_clear_and_original_open_pixels_restored':True}
    # Leave through the top door and return: native room actors reset, and
    # the next visit must earn its shutter clear again.
    write('actors',[72,0,1,6,0,0]);press(16,2,20)
    assert read('world_room')!=room['index']
    reset(144,48);press(10);frames(4);assert read('blocks_used')==0
    write('actors',[128,48]);frames(4);assert read('blocks_used')==5
    result['open_door_allows_room_edge_travel_and_reentry_resets_local_event']=True
    # Test every X/Y alignment during both close and open patch phases, with
    # the preceding sprite cache live, a second player and a sword swing.
    times=[];peak=0
    for opened in (False,True):
        for offset in range(64):
            actors=[16,80,3,6,0,0]
            actors += [v for x,y in ((48,48),(80,48),(48,80),(80,80)) for v in (x+(offset&7),y+(offset>>3),0,0 if opened else 1,254 if opened else 25,16 if opened else 60)]
            write('actors',actors);write('entity_count',[4]);write('blocks_used',[5 if opened else 0]);write('invincible',[255]);write('attack',[12])
            write('link_peer',[read('world_room'),read('interior'),120,80,70]);write('link_ready',[1]);write('link_peer_age',[0])
            for phase in range(4):
                begin=run_to('opening_prepare_begin');end=run_to('opening_prepare_end');times.append(end-begin);peak=max(peak,read('live_count'))
                assert not read('live_error') and not read('live_missed') and not read('music_underruns',2)
            assert read('blocks_used')==(10 if opened else 5)
    assert max(times)<212800 and peak<=53,(max(times),peak)
    result['both_shutters_all_four_patch_phases_two_players_and_sword_all_64_offsets']=dict(frames=len(times),worst_cycles=max(times),peak_tiles=peak)
    write('link_ready',[0]);frames(2);return result
