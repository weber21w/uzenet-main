"""Personal restorative fairy drops, free-slot safety and crowded field timing."""
import json
from test_scanout import symbols

def check(api,out,load,press,run_to):
    s=symbols('combat');report={}
    def read(n,k=1):return int.from_bytes(api.memory('SRAM',s[n],k),'little')
    def write(n,v,offset=0):api.command(f'WRITE_MEM SRAM {s[n]+offset} '+' '.join(map(str,v)))
    def frames(n):
        api.frames(n)
        assert not read('live_error') and not read('live_missed') and not read('music_underruns',2)
    load(0xc1);press(10);write('physics',[0]*80)
    api.command('WRITE_MEM SPIRAM 18570 '+' '.join(['0']*10))
    def kill(hp):
        write('actors',[64,64,3,hp,0,0,80,64,0,1,25,40]);write('entity_count',[1])
        write('attack',[14]);write('opening_tick',[14,0]);write('previous_buttons',[0,0]);write('cut_time',[0]);frames(1)
        return api.memory('SRAM',s['actors']+6,6)
    assert kill(2)[2:]==bytes([3,0,254,16]),'Rare low-health kill did not schedule fairy'
    frames(16);assert api.memory('SRAM',s['actors']+10,1)==bytes([255])
    assert kill(4)[2]!=3,'Rare fairy should not replace ordinary rewards at high health'
    report['rare_low_health_enemy_death_poof_becomes_fairy']=True
    def loose(hp=1):
        write('entity_count',[1]);write('actors',[16,64,3,hp,0,0,96,64,0,0,255,180])
        write('attack',[0]);write('cut_time',[0]);write('link_ready',[0]);write('invincible',[0])
    loose();write('opening_tick',[31,0]);frames(1)
    assert api.memory('SRAM',s['actors']+6,3)==bytes([95,64,2]),'Distant fairy did not approach'
    loose();write('actors',[64,64]);write('actors',[82,64,2,0,255,180],6);write('attack',[14]);frames(2)
    assert api.memory('SRAM',s['actors']+10,1)==bytes([255]),'Sword collected fairy'
    # A remote player/sword cannot heal or consume another client's pickup.
    write('link_peer',[read('world_room'),0,82,64,70]);write('link_ready',[1]);write('link_peer_age',[0])
    write('assist_pending',[1]);write('assist_x',[82]);write('assist_y',[64]);frames(1)
    assert api.memory('SRAM',s['actors']+10,1)==bytes([255])
    write('link_ready',[0]);fairy=api.memory('SRAM',s['actors']+6,2);write('actors',fairy);write('attack',[0])
    money=read('wallets',2);frames(1)
    assert api.memory('SRAM',s['actors']+3,1)==bytes([6]) and not api.memory('SRAM',s['actors']+10,1)[0]
    fx=json.loads((out.parent/'combat/sfx.json').read_text());fairy_fx=next(i for i,e in enumerate(fx) if e['name']=='FAIRY')
    assert api.memory('SRAM',s['sfx_id']+1,1)==bytes([fairy_fx]) and read('wallets',2)==money
    frames(40);assert read('GbAudioOverrideMask')==0 and not read('music_underruns',2)
    report['body_only_full_heal_original_wave_pickup_sound_personal_loot_and_music_release']=True
    loose();write('actors',[1],11);write('opening_tick',[3,0]);frames(1)
    assert not api.memory('SRAM',s['actors']+10,1)[0] and api.memory('SRAM',s['actors']+3,1)==bytes([1])
    # All six slots are owned: a shooter may not steal this pending fairy.
    loose();write('entity_count',[6]);write('actors',[0,0,0,2,11,0,96,64,0,0,255,180]+[112,96,0,2,197,0]*4,6)
    write('opening_tick',[127,0]);frames(1)
    assert api.memory('SRAM',s['actors']+16,1)==bytes([255])
    report['expiry_without_reward_and_shooter_preserves_fairy_slot']=True
    load(0xc1);press(10);write('physics',[0]*80);timings=[];peak=0
    positions=((48,48),(80,48),(112,48),(48,80),(80,80),(112,80))
    write('link_peer',[read('world_room'),0,144,16,70]);write('link_ready',[1])
    for offset in range(64):
        write('actors',[16,16,3,6,0,0]+[v for x,y in positions for v in (x+(offset&7),y+(offset>>3),offset&3,0,255,180)])
        write('entity_count',[6]);write('attack',[12]);write('invincible',[255]);write('link_peer_age',[0])
        begin=run_to('opening_prepare_begin');end=run_to('opening_prepare_end');timings.append(end-begin);peak=max(peak,read('live_count'))
        assert not read('live_error') and not read('live_missed') and not read('music_underruns',2)
    assert max(timings)<212800 and peak<=53,(max(timings),peak)
    report['six_fairies_two_players_and_local_sword_all_64_offsets']=dict(worst_cycles=max(timings),peak_tiles=peak,frames=64)
    frames(2);api.screenshot(out/'fairies.bmp');write('link_ready',[0]);return report
