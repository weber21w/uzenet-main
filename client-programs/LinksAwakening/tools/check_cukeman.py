"""Powder-to-Cukeman transformation, source conversations and local combat."""
import json
from test_scanout import symbols

def check(api,out,load,press,run_to):
    s=symbols('combat');report={}
    text_base=json.loads((out.parent/'combat/cukeman.json').read_text())['text_base']
    def read(n,k=1):return int.from_bytes(api.memory('SRAM',s[n],k),'little')
    def write(n,v):api.command(f'WRITE_MEM SRAM {s[n]} '+' '.join(map(str,v)))
    def frames(n):
        api.frames(n)
        assert not read('live_error') and not read('live_missed') and not read('music_underruns',2)
    def close():
        for _ in range(80):
            if not read('dialogue'):return
            press(256)
        raise AssertionError('Cukeman dialogue stuck')
    def npc(direction=0,timer=80):
        write('entity_count',[1]);write('actors',[64,64,3,6,0,0,80,64,direction,4,185,timer])
        write('attack',[0]);write('invincible',[255]);write('cut_time',[0]);write('previous_buttons',[0,0])
        api.command('SET_INPUT 0 0 1');frames(1)
    load(0xbb);press(10);write('physics',[0]*80)
    api.command('WRITE_MEM SPIRAM 102482 48 0 0 20 0 0')
    npc();press(512,2,0);frames(4)
    assert not api.memory('SRAM',s['actors']+8,1)[0]&8,'Transformed before the powder hit window'
    frames(8);e=api.memory('SRAM',s['actors']+6,6)
    assert e[2]&8 and e[3:5]==bytes([4,185]),('Powder failed to transform Buzz Blob',list(e))
    assert api.memory('SPIRAM',0x19055,1)==bytes([19]);frames(25)
    assert not read('cut_time');assert api.memory('SRAM',s['actors']+8,1)[0]&8
    report['controller_powder_window_one_charge_live_transformation_preserves_health_and_entity_type']=True
    for i in range(5):
        write('actors',[64,64,3,6,0,0]);write('invincible',[255]);write('attack',[0])
        api.command(f'WRITE_MEM SRAM {s["actors"]+6} 80 64 {8|((i&3)<<4)} 4 185 80')
        press(256,2,0);assert read('dialogue')==26+(i&3),(i,read('dialogue'))
        assert not read('attack');assert api.memory('SRAM',s['actors']+8,1)[0]&48==(((i+1)&3)<<4)
        assert read('dialogue_base',2)==((text_base-0x8000+(i&3)*128)&65535)
        close();assert api.memory('SRAM',s['actors']+8,1)[0]&8
    report['four_original_dx_dialogues_in_order_wrap_without_sword_attack_and_restore_scene']=True
    npc(8|32);write('actors',[64,64,2,6,0,0]);press(256,2,0)
    assert not read('dialogue'),'Spoke while facing away';frames(15)
    npc(8|32);write('cut_time',[144]);write('cut_effect',[80]);api.command('WRITE_MEM SPIRAM 102488 64');frames(3)
    assert api.memory('SRAM',s['actors']+8,1)[0]&56==40,'Repeated powder reset Cukeman conversation/state'
    write('cut_time',[0]);write('invincible',[0]);write('actors',[64,64,3,6,0,0]);write('attack',[12]);frames(1)
    assert api.memory('SRAM',s['actors']+3,1)==bytes([4]) and not read('attack')
    assert api.memory('SRAM',s['actors']+8,1)[0]&12==12
    write('attack',[0]);write('actors',[0,0,3,6,0,0]);frames(64)
    assert api.memory('SRAM',s['actors']+8,1)[0]&12==8,'Charge recovery erased transformation'
    assert api.memory('SRAM',s['actors']+8,1)[0]&48==32
    report['facing_requirement_idempotent_powder_electric_shock_and_charge_recovery_preserve_cukeman_counter']=True
    npc(8);write('invincible',[0]);write('actors',[80,64,3,6,0,0]);frames(1)
    assert api.memory('SRAM',s['actors']+3,1)==bytes([4]),'Cukeman body lost original electric harm'
    npc(8);write('invincible',[0]);write('actors',[0,0,3,6,0,0]);write('link_peer',[read('world_room'),0,60,64,70]);write('link_ready',[1]);write('link_peer_age',[0]);write('assist_x',[80]);write('assist_y',[64]);write('assist_pending',[1]);frames(1)
    assert api.memory('SRAM',s['actors']+3,1)==bytes([6]);assert api.memory('SRAM',s['actors']+8,1)[0]&12==12
    assert api.memory('SRAM',s['actors']+9,1)==bytes([4]);write('link_ready',[0])
    report['electric_contact_and_remote_charge_without_friendly_damage_or_drops']=True
    load(0xbb);press(10);assert all(not api.memory('SRAM',s['actors']+8+i*6,1)[0]&8 for i in range(read('entity_count'))),'Transformation incorrectly persisted across room reload'
    write('physics',[0]*80);write('entity_count',[2]);write('invincible',[0]);write('cut_time',[0])
    timings=[];peak=0
    for off in range(64):
        x,y=off&7,off>>3
        write('actors',[32+x,80+y,3,6,0,0,72+x,32+y,8,4,185,80,112+x,56+y,40,4,185,80]);write('attack',[12])
        write('link_peer',[read('world_room'),0,128,96,70]);write('link_ready',[1]);write('link_peer_age',[0])
        begin=run_to('opening_prepare_begin');end=run_to('opening_prepare_end');timings.append(end-begin);peak=max(peak,read('live_count'))
        assert not read('live_missed') and not read('music_underruns',2)
    assert max(timings)<212800,('Cukeman crowded deadline',max(timings))
    report['two_cukemen_with_attacking_player_and_peer_all_offsets']=dict(worst_cycles=max(timings),peak_tiles=peak,frames=64)
    write('link_ready',[0]);write('attack',[0]);api.screenshot(out/'cukeman-gameplay.bmp')
    return report
