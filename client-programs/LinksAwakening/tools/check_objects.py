"""Source placements, readables, hazards and native overworld combat in AVR."""
import hashlib,json,os,shutil,subprocess,sys,time
from emulator_test import Api,ROOT
from paths import emulator_command
from tempfile import TemporaryDirectory
from pathlib import Path
from test_scanout import symbols
from check_link import free_port

def main():
    tail_only='--tail-key-only' in sys.argv
    fairy_only='--fairies-only' in sys.argv
    sword_only='--sword-pickups-only' in sys.argv
    controls_only='--controls-only' in sys.argv
    rocks_only='--rocks-only' in sys.argv
    cukeman_only='--cukeman-only' in sys.argv
    fish_only='--fish-only' in sys.argv;cave_only='--cave-only' in sys.argv;shells_only='--shells-only' in sys.argv;toadstool_only='--toadstool-only' in sys.argv;witch_only='--witch-only' in sys.argv
    quick='--buzz-only' in sys.argv;ghini_only='--ghini-only' in sys.argv;flowers_only='--flowers-only' in sys.argv;giants_only='--giants-only' in sys.argv;powder_only='--powder-only' in sys.argv
    src=ROOT/'default/combat';out=ROOT/('default/tail-key-test' if tail_only else 'default/fairies-test' if fairy_only else 'default/sword-pickups-test' if sword_only else 'default/controls-test' if controls_only else 'default/rocks-test' if rocks_only else 'default/cukeman-test' if cukeman_only else 'default/powder-test' if powder_only else 'default/witch-test' if witch_only else 'default/toadstool-test' if toadstool_only else 'default/shells-test' if shells_only else 'default/cave-test' if cave_only else 'default/fish-test' if fish_only else 'default/giants-test' if giants_only else 'default/flowers-test' if flowers_only else 'default/ghini-test' if ghini_only else 'default/buzz-test' if quick else 'default/objects-test');out.mkdir(exist_ok=True)
    fixture=TemporaryDirectory(prefix='ladx-objects-')
    folder=Path(fixture.name)
    shutil.copy2(ROOT/'default/LINKAWAK.UZE',folder/'LINKAWAK.UZE');(folder/'eeprom.bin').write_bytes(bytes([255])*2048)
    s=symbols('combat');port=free_port();api=proc=None;report=dict(passed=False,rom_sha256=hashlib.sha256((folder/'LINKAWAK.UZE').read_bytes()).hexdigest())
    coverage=json.loads((src/'objects.json').read_text());signs=(src/'SIGNS.DAT').read_bytes()
    (folder/'config.cfg').write_text(f'ApiServer=1\nApiServerPort={port}\nFrameRateLimiter=0\nAudioMasterVolume=0\nSpiRamPagesMode=3\n')
    startup=None
    if os.name=='nt':startup=subprocess.STARTUPINFO();startup.dwFlags|=subprocess.STARTF_USESHOWWINDOW;startup.wShowWindow=0
    try:
        proc=subprocess.Popen(emulator_command(folder/'LINKAWAK.UZE'),cwd=folder,startupinfo=startup,stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
        for _ in range(200):
            try:api=Api(port,pad8='ReadButtons8' in s);break
            except OSError:assert proc.poll() is None;time.sleep(.1)
        api.command('LOAD_ROM WAIT '+(folder/'LINKAWAK.UZE').as_posix())
        def read(n,k=1):return int.from_bytes(api.memory('SRAM',s[n],k),'little')
        def write(n,v,off=0):api.command(f'WRITE_MEM SRAM {s[n]+off} '+' '.join(map(str,v)))
        def healthy():assert not read('live_error') and not read('live_missed') and not read('music_underruns',2),{n:read(n,2 if n=='music_underruns' else 1) for n in ('live_error','live_missed','music_underruns')}
        def frames(n):api.frames(n);healthy()
        def run_to(n):
            api.command(f'RUN_TO {s[n]//2}')
            for _ in range(300):
                state=api.command('RUN_STATUS')
                if state['paused'] and not state['run_target_active']:return api.command('READ_REGS')['cycle']
                time.sleep(.002)
            raise TimeoutError(n)
        def until(test,limit=600):
            for _ in range(limit//4):
                if test():return
                frames(4)
            raise AssertionError({n:read(n) for n in ('world_room','scroll_state','opening_phase','dialogue','live_busy')})
        def ready():until(lambda:read('live_enabled') and not read('live_busy') and not read('scroll_state'))
        def press(mask,n=2,wait=4):api.command(f'SET_INPUT 0 {mask} {n}');frames(n+wait);ready()
        def load(room):
            if not read('exploration'):press(10)
            write('attack',[0])
            origin=room-1 if room&15 else room+1
            write('world_room',[origin]);write('actors',[144 if room&15 else 0,32,3 if room&15 else 2,6,0,0])
            # A timing fixture may stop at prepare_end before this frame's
            # input expires. Hold across the following gameplay sample too.
            press(128 if room&15 else 64,2,0);until(lambda:read('world_room')==room and not read('scroll_state'));ready()
            write('banner_build',[0]);write('live_banner',[0])
        def buzz_death():
            load(0xbb);press(10);write('entity_count',[1]);write('physics',[0]*80);write('invincible',[0]);write('actors',[64,64,3,1,0,0,80,64,0,4,185,40]);write('attack',[12]);frames(1)
            assert not api.memory('SRAM',s['actors']+3,1)[0] and read('opening_phase')==8,'Lethal sword shock did not start death'
            report['lethal_buzz_shock_enters_normal_death_flow']=True
        def finish():
            guard=api.memory('SRAM',start,end-start);untouched=next((i for i,v in enumerate(guard) if v!=165),len(guard));assert untouched>=64,('Stack guard',untouched)
            report.update(passed=True,stack_guard_untouched_bytes=untouched,missed_frames=read('live_missed'),music_underruns=read('music_underruns',2));api.command('QUIT')
        api.wait_adventure(s);ready()
        start=s['__bss_end'];end=min(4096,api.command('READ_REGS')['sp']-48)
        for at in range(start,end,64):api.command(f'WRITE_MEM SRAM {at} '+' '.join(['165']*min(64,end-at)))
        for n in ('created','opening_done','shields','swords','owl_seen','forest_seen'):write(n,[1])
        press(8,wait=120);press(256,wait=120);write('actors',[72,95,0,6,0,0]);press(32,wait=120)
        assert read('opening_room') and read('world_room')==0xa2
        if tail_only:
            from check_tail_key import check
            report['tail_key']=check(api,out,load,press,run_to);report['test_scope']='tail_key_only';finish();return
        if fairy_only:
            from check_fairies import check
            report['fairies']=check(api,out,load,press,run_to);report['test_scope']='fairies_only';finish();return
        if sword_only:
            from check_sword_pickups import check
            report['sword_pickups']=check(api,out,load,press,run_to);report['test_scope']='sword_pickups_only';finish();return
        if controls_only:
            from check_controls import check
            report['controls']=check(api,out,load,press,run_to);report['test_scope']='controls_only';finish();return
        if rocks_only:
            from check_rocks import check
            report['rocks']=check(api,out,load,press,run_to);report['test_scope']='rocks_only';finish();return
        if cukeman_only:
            from check_cukeman import check
            report['cukeman']=check(api,out,load,press,run_to);report['test_scope']='cukeman_only';finish();return
        if powder_only:
            from check_powder import check
            report['powder']=check(api,out,load,press,run_to);report['test_scope']='powder_only';finish();return
        if witch_only:
            from check_witch import check
            report['witch']=check(api,out,load,press,run_to);report['test_scope']='witch_only';finish();return
        if toadstool_only:
            load(0x50);press(10)
            assert read('entity_count')>=1 and api.memory('SRAM',s['actors']+9,2)==bytes([2,58])
            write('actors',[32,32,0,6,0,0]);press(32,12,4)
            assert read('dialogue')==22 and api.memory('SPIRAM',0x19052,3)==bytes([16,0,0])
            assert not read('seashells') and api.memory('SRAM',s['actors']+9,1)==bytes([0])
            assert read('music_track')==0x10 and read('music_resume')
            press(256);api.screenshot(out/'toadstool-held.bmp')
            for _ in range(80):
                if not read('dialogue'):break
                press(256)
            assert not read('dialogue');load(0x50)
            assert api.memory('SRAM',s['actors']+9,1)==bytes([0]),'Owned toadstool respawned'
            write('selection',[1]);write('link_slot',[1]);write('created',[3]);write('opening_done',[3]);write('swords',[3]);write('shields',[3])
            load(0x50);press(10)
            assert api.memory('SRAM',s['actors']+9,1)==bytes([2]),'Toadstool ownership crossed files'
            write('link_events',[0,8]);until(lambda:api.memory('SRAM',s['actors']+9,1)==bytes([0]),limit=60)
            assert api.memory('SPIRAM',0x19052,3)==bytes([16,16,0]);frames(125)
            assert api.memory('SRAM',s['seashells'],3)==bytes([0,0,0]),'Equipment fact counted as a seashell'
            report.update(test_scope='toadstool_only',controller_contact_original_dialogue_fanfare=True,owned_pickup_suppressed_on_reentry=True,file_isolation=True,remote_equipment_removes_pickup_once_without_shell_reward=True)
            finish();return
        if cave_only:
            from check_cave import check
            shutil.copy2(src/'sfx.json',out/'sfx.json');load(0x62);press(10)
            report['cave']=check(api,out);finish();return
        if shells_only:
            def close_shell_dialogue():
                for _ in range(80):
                    if not read('dialogue'):return
                    press(256)
                raise AssertionError('Shell dialogue stuck')
            for index,room in enumerate((0xa6,0x8b,0xe9,0xf8)):
                load(room);press(10);assert read('entity_count')>=1
                e=api.memory('SRAM',s['actors']+6,6);x,y=e[:2];cell=y//16*10+x//16
                assert e[3:]==bytes([2,61,0]) and api.memory('SRAM',s['physics']+cell,1)!=bytes([0])
                write('actors',[x-16,y,3,6,0,0]);frames(2);assert not read('dialogue')
                press(256,wait=18);assert api.memory('SRAM',s['physics']+cell,1)==bytes([0])
                assert api.memory('SRAM',s['actors']+11,1)==bytes([1]),'Cut bush did not reveal shell'
                write('actors',[x,y,3,6,0,0]);frames(1)
                assert read('dialogue')==11 and api.memory('SRAM',s['actors']+9,1)==bytes([0])
                assert read('seashells')==index+1 and not read('field_shells')
                assert api.memory('SPIRAM',0x19052,1)==bytes([(1<<(index+1))-1])
                close_shell_dialogue();load(room)
                assert api.memory('SRAM',s['actors']+9,1)==bytes([0]),'Permanent shell respawned on room re-entry'
            assert api.memory('SPIRAM',0x19052,3)==bytes([15,0,0])
            load(0xa3);press(10);write('actors',[64,48,3,6,0,0]);press(256,wait=18);write('actors',[80,48,3,6,0,0]);frames(1)
            assert read('seashells')==5 and read('field_shells')==1
            assert api.memory('SPIRAM',0x19052,3)==bytes([15,0,0]);close_shell_dialogue()
            report['legacy_A3_shell_remains_independent_of_four_new_flags']=True
            load(0x74);assert not any(api.memory('SRAM',s['actors']+10+i*6,1)==bytes([61]) for i in range(read('entity_count'))),'Dig-only shell enabled by cutting'
            write('created',[3]);write('opening_done',[3]);write('swords',[3]);write('shields',[3]);write('selection',[1]);write('link_slot',[1]);write('seashells',[99],1)
            load(0xa6);press(10);x,y=api.memory('SRAM',s['actors']+6,2);write('actors',[x-16,y,3,6,0,0]);press(256,wait=18);write('actors',[x,y,3,6,0,0]);frames(1)
            assert api.memory('SRAM',s['seashells']+1,1)==bytes([99]);close_shell_dialogue()
            assert api.memory('SPIRAM',0x19052,3)==bytes([15,1,0]),'Collection crossed save slots'
            load(0x8b);assert api.memory('SRAM',s['actors']+9,2)==bytes([2,61])
            write('link_events',[0,1]);until(lambda:api.memory('SRAM',s['actors']+9,1)==bytes([0]),limit=60)
            assert api.memory('SRAM',s['actors']+9,1)==bytes([0]),('Remote permanent fact left a same-room shell active',{n:read(n,2 if n=='link_events' else 1) for n in ('selection','link_slot','link_events','world_room','interior','opening_room','dialogue')},list(api.memory('SPIRAM',0x19052,3)),list(api.memory('SPIRAM',12402,1)))
            assert api.memory('SPIRAM',0x19052,3)==bytes([15,3,0]);frames(100)
            assert api.memory('SRAM',s['seashells']+1,1)==bytes([99]);report['remote_high_byte_fact_hides_same_room_shell_without_duplicate_reward']=True
            report.update(test_scope='shells_only',four_bush_shells_hidden_cut_collected_once_and_room_reentry=True,source_dig_only_room74_stays_disabled=True,three_save_slot_flags_isolated=True,seashell_count_clamped_at99=True)
            finish();return
        if fish_only or not (quick or ghini_only or flowers_only or giants_only):
            load(0x34);assert api.memory('SRAM',s['actors']+9,2)==bytes([1,204])
            press(10);write('physics',[5]*80);write('entity_count',[1]);write('actors',[0,96,3,6,0,0,80,64,0,1,204,10]);write('opening_tick',[0,0])
            frames(4);assert api.memory('SRAM',s['actors']+6,6)==bytes([82,64,0,1,204,6])
            write('actors',[64,64,3,6,0,0,80,64,0,1,204,20]);write('attack',[12]);frames(1)
            assert api.memory('SRAM',s['actors']+9,2)==bytes([1,204]),'Submerged fish took sword damage'
            write('attack',[0]);write('actors',[80,64,3,6,0,0,80,64,0,1,204,20]);write('invincible',[0]);frames(1)
            assert api.memory('SRAM',s['actors']+3,1)==bytes([6]),'Swimming fish hurt Link'
            write('actors',[0,96,3,6,0,0,80,64,0,1,204,1]);frames(1)
            assert api.memory('SRAM',s['actors']+6,6)==bytes([81,64,128,1,204,48]);assert api.memory('SRAM',s['sfx_id'],1)==bytes([16])
            frames(47);assert api.memory('SRAM',s['actors']+11,1)==bytes([1])
            frames(1);e=api.memory('SRAM',s['actors']+6,6);assert not e[2]&128 and 80<=e[5]<=207
            for direction in (0,128):
                write('physics',[1]*80);write('actors',[0,96,3,6,0,0,80,64,direction,1,204,20]);write('opening_tick',[1,0]);frames(1)
                assert api.memory('SRAM',s['actors']+6,3)==bytes([80,64,direction|1]),'Fish failed to reflect at bank'
            write('physics',[5]*80);write('actors',[64,64,3,6,0,0,80,64,128,1,204,20]);write('attack',[12]);frames(1)
            assert api.memory('SRAM',s['actors']+9,2)==bytes([0,254]),'Airborne fish was not sword-vulnerable'
            write('attack',[0]);write('actors',[0,96,3,6,0,0,80,64,128,1,204,20]);write('link_peer',[read('world_room'),0,64,64,70]);write('link_ready',[1]);write('link_peer_age',[0]);write('assist_x',[80]);write('assist_y',[64]);write('assist_pending',[1]);frames(1)
            assert api.memory('SRAM',s['actors']+9,2)==bytes([0,254]);write('link_ready',[0])
            write('actors',[80,64,3,6,0,0,80,64,128,1,204,20]);write('invincible',[0]);frames(1);assert api.memory('SRAM',s['actors']+3,1)==bytes([5])
            frames(3);assert api.memory('SRAM',s['actors']+3,1)==bytes([5]),'Fish ignored invincibility'
            press(1,2,0);write('actors',[64,64,3,6,0,0,73,64,129,1,204,20]);write('invincible',[0]);press(1,2,0)
            assert api.memory('SRAM',s['actors']+3,1)==bytes([6]),'Facing shield failed to block airborne fish'
            report['fish_half_speed_swim_safe_submerged_48_tick_jump_splash_bank_reflection_local_remote_kills_and_contact']=True
            load(0x33);press(10);write('physics',[5]*80);write('live_peak',[0]);timings=[];peak=0
            for i in range(64):
                write('actors',[96+(i&7),80+(i>>3),i&3,6,0,0]);write('attack',[1+i%14]);write('invincible',[255]);write('entity_count',[4]);write('opening_tick',[15,0])
                write('actors',[112,16,5 if i&1 else 0,4,124,200,80,32,0,4,126,0,32+(i&7),64+(i>>3),128|(i&1),1,204,24,112+(i&7),56+(i>>3),4,1,125,0],6)
                write('link_peer',[read('world_room'),0,128+(i&7),96+(i>>3),70]);write('link_ready',[1]);write('link_peer_age',[0])
                begin=run_to('opening_prepare_begin');endcycle=run_to('opening_prepare_end');timings.append(endcycle-begin);peak=max(peak,read('live_peak'));report['swamp_timing_probe']=dict(offset=i,cycles=endcycle-begin,peak_tiles=peak);healthy()
            assert max(timings)<212800,('Fish with giant, flower, seed and both swords deadline',max(timings))
            report['fish_giant_flower_seed_and_two_players_all_offsets']=dict(frames=64,worst_cycles=max(timings),peak_tiles=peak)
            write('entity_count',[0]);write('attack',[0]);write('link_ready',[0]);load(0x33)
            write('actors',[112,88,1,6,0,0,112,16,16,4,124,80,80,32,0,4,126,0,32,48,128,1,204,24,112,56,4,1,125,0]);write('entity_count',[4]);frames(3)
            api.screenshot(out/'swamp-fish.bmp')
            write('attack',[0]);write('link_ready',[0]);print('Fish swimming, jumping, combat, source sound and crowded swamp timing passed',flush=True)
            if fish_only:report['test_scope']='fish_only';finish();return
        if not quick and not ghini_only and not flowers_only:
            load(0x23);assert api.memory('SRAM',s['actors']+9,3)==bytes([4,124,192]);write('entity_count',[1]);write('actors',[0]*30,12)
            for _ in range(4):write('invincible',[5]);frames(1)
            assert read('live_count')==0,'Idle giant body retained scratch tiles'
            press(10);write('physics',[0]*80);write('actors',[0,96,3,6,0,0,80,48,1,4,124,192]);write('opening_tick',[0,0])
            frames(191);assert api.memory('SRAM',s['actors']+11,1)==bytes([1])
            assert not any(api.memory('SRAM',s['actors']+10+i*6,1)==bytes([125]) and api.memory('SRAM',s['actors']+9+i*6,1)!=bytes([0]) for i in range(read('entity_count')))
            frames(1);assert api.memory('SRAM',s['actors']+8,1)[0]&16 and api.memory('SRAM',s['actors']+11,1)==bytes([80])
            frames(5);assert api.memory('SRAM',s['actors']+15,1)==bytes([0]),'Giant fired before tick six'
            frames(1);shot=api.memory('SRAM',s['actors']+12,6)
            assert shot==bytes([80,48,13,1,125,0]),('Aimed giant projectile',shot)
            frames(74);assert not api.memory('SRAM',s['actors']+8,1)[0]&16 and api.memory('SRAM',s['actors']+11,1)==bytes([192])
            # A clink must not overwrite the firing clock, including remote hits.
            write('actors',[48,48,3,6,0,0,80,48,1,4,124,100]);write('attack',[14]);write('entity_count',[1]);frames(1)
            assert api.memory('SRAM',s['actors']+9,3)==bytes([4,124,99]);assert api.memory('SRAM',s['sfx_id'],1)==bytes([8])
            write('actors',[0,96,3,6,0,0]);write('attack',[0]);write('link_peer',[read('world_room'),0,48,48,70]);write('link_ready',[1]);write('link_peer_age',[0]);write('assist_x',[80]);write('assist_y',[48]);write('assist_pending',[1]);frames(1)
            assert api.memory('SRAM',s['actors']+9,3)==bytes([4,124,98]);write('link_ready',[0])
            write('actors',[60,48,3,6,0,0]);write('invincible',[0]);frames(1);assert api.memory('SRAM',s['actors']+3,1)==bytes([6])
            write('actors',[61,48,3,6,0,0]);frames(1);assert api.memory('SRAM',s['actors']+3,1)==bytes([4])
            frames(4);assert api.memory('SRAM',s['actors']+3,1)==bytes([4])
            report['giant_192_rest_80_attack_six_tick_aimed_shot_clinks_preserve_clock_and_one_heart_contact']=True
            write('physics',[1]*80);write('actors',[0,0,3,6,0,0,80,64,4,1,125,0]);write('opening_tick',[0,0]);frames(8)
            assert api.memory('SRAM',s['actors']+6,2)==bytes([86,64]),'Cardinal seed speed or terrain clipping'
            write('actors',[80,64,12,1,125,0],6);write('opening_tick',[0,0]);frames(8);assert api.memory('SRAM',s['actors']+6,2)==bytes([84,68])
            write('actors',[144,64,4,1,125,0],6);write('opening_tick',[0,0]);frames(1);assert api.memory('SRAM',s['actors']+9,2)==bytes([0,0])
            write('actors',[64,64,3,6,0,0,80,64,5,1,125,0]);write('attack',[12]);frames(1)
            assert api.memory('SRAM',s['actors']+9,3)==bytes([0,254,16]);frames(16);assert api.memory('SRAM',s['actors']+10,1)==bytes([0]),'Seed produced loot'
            write('attack',[0]);write('actors',[0,0,3,6,0,0,80,64,4,1,125,0]);write('link_peer',[read('world_room'),0,64,64,70]);write('link_ready',[1]);write('link_peer_age',[0]);write('assist_x',[80]);write('assist_y',[64]);write('assist_pending',[1]);frames(1)
            assert api.memory('SRAM',s['actors']+9,2)==bytes([0,254]);assert api.memory('SRAM',s['actors']+3,1)==bytes([6]);write('link_ready',[0])
            write('actors',[80,64,3,6,0,0,80,64,4,1,125,0]);write('invincible',[0]);frames(1)
            assert api.memory('SRAM',s['actors']+3,1)==bytes([5]);assert api.memory('SRAM',s['actors']+9,2)==bytes([0,254])
            press(1,2,0) # Prime a held shield before placing an already-touching shot.
            write('actors',[64,64,3,6,0,0,73,64,5,1,125,0]);write('invincible',[0]);press(1,2,0)
            assert api.memory('SRAM',s['actors']+3,1)==bytes([6]) and api.memory('SRAM',s['actors']+10,1)==bytes([254]),('Facing shield failed to stop seed',list(api.memory('SRAM',s['actors'],12)),read('shield_use'))
            report['seed_cardinal_diagonal_flight_ignores_terrain_edge_cleanup_half_heart_shield_sword_remote_and_no_loot']=True
            load(0x33);room=(src/'R33.DAT').read_bytes();write('actors',[0,96,3,6,0,0])
            for pose,direction,timer in ((0,0,192),(1,0,176),(2,16,80)):
                write('actors',[112,16,direction,4,124,timer],6);frames(2)
                for q in range(16):
                    cell=(1+q//4)*20+13+q%4;at=14800+pose*528+q*33
                    assert api.memory('SPIRAM',cell*32,32)==room[at+1:at+33],('Giant backing pose',pose,q)
            from pack_sprites import BASE,unpack
            atlas=(src/'SPRITES.DAT').read_bytes()
            for pose in range(3):
                write('actors',[112,16,3,6,0,0]);write('invincible',[0]);write('attack',[0])
                write('actors',[112,16,16 if pose==2 else 0,4,124,80 if pose==2 else 192-pose*16],6);frames(3)
                tiles=[unpack(api.memory('SPIRAM',((1+q//4)*20+13+q%4)*32,32)) for q in range(16)]
                ground=[tiles[y//8*4+x//8][y%8*8+x%8] for y in range(32) for x in range(32)]
                graphic=read('opening_graphic');r=atlas[graphic*150:(graphic+1)*150];at=int.from_bytes(r[148:150],'little')-BASE;hero=unpack(atlas[at:at+128]);expected=ground[:]
                attrs=api.memory('SRAM',s['attributes'],360)
                for y in range(16):
                    for x in range(16):
                        c=hero[y*16+x];k=(8+y)*32+8+x
                        if c and not(attrs[((16+y)//8)*20+(112+x)//8]&128 and (ground[k]&12)==8):expected[k]=c
                actual=unpack(b''.join(api.memory('SPIRAM',0x12000+(8+y)*80+52,16) for y in range(32)))
                assert actual==expected,('Player overlay during giant pose change',pose)
                write('actors',[0,96,3,6,0,0]);frames(3)
                assert unpack(b''.join(api.memory('SPIRAM',0x12000+(8+y)*80+52,16) for y in range(32)))==ground,('Giant restoration trails',pose)
            report['giant_zero_steady_tiles_and_player_overlay_restoration_all_three_poses']=True
            timings=[];peak=0
            for i in range(64):
                write('actors',[96+(i&7),80+(i>>3),i&3,6,0,0]);write('attack',[1+i%14]);write('invincible',[255]);write('entity_count',[3])
                pose=i%3;write('actors',[112,16,16 if pose==2 else 0,4,124,80 if pose==2 else 192-pose*16],6)
                write('actors',[0],14);write('actors',[112+(i&7),56+(i>>3),4,1,125,0],18)
                write('link_peer',[read('world_room'),0,128+(i&7),96+(i>>3),70]);write('link_ready',[1]);write('link_peer_age',[0])
                begin=run_to('opening_prepare_begin');endcycle=run_to('opening_prepare_end');timings.append(endcycle-begin);peak=max(peak,read('live_count'));healthy()
            assert max(timings)<212800,('Giant plus small flower, seed and players deadline',max(timings))
            report['giant_small_flower_seed_attack_and_peer_all_offsets']=dict(frames=64,worst_cycles=max(timings),peak_tiles=peak)
            write('attack',[0]);write('link_ready',[0]);print('Giant flower firing, projectiles, co-op and timing passed',flush=True)
            if giants_only:report['test_scope']='giants_only';finish();return
        if not quick and not ghini_only:
            load(0x24);assert read('entity_count')==5
            assert all(api.memory('SRAM',s['actors']+9+i*6,2)==bytes([4,126]) for i in range(5))
            room=(src/'R24.DAT').read_bytes()
            write('actors',[128,96,3,6,0,0])
            for tick,pose in ((14,0),(15,1),(62,1),(63,0)):
                write('opening_tick',[tick,0]);frames(1)
                for i in range(5):
                    x,y=api.memory('SRAM',s['actors']+6+i*6,2)
                    for q in range(4):
                        cell=(y//8+(q>>1))*20+x//8+(q&1);at=12408+i*396+pose*132+q*33
                        assert api.memory('SPIRAM',cell*32,32)==room[at+1:at+33],('Flower backing pose',i,tick,q)
            # Hide the player and hold a pose: stationary flowers consume no
            # scratch tiles after the previous player cells are restored.
            for _ in range(4):write('opening_tick',[0,0]);write('invincible',[5]);frames(1)
            assert read('live_count')==0,'Static flowers kept scratch tiles'
            # Real gameplay Draw must overlay the new backing image, then
            # restore it without trails when Link leaves the flower cell.
            from pack_sprites import BASE,unpack
            atlas=(src/'SPRITES.DAT').read_bytes()
            def region():return b''.join(api.memory('SPIRAM',0x12000+(32+y)*80+16,8) for y in range(16))
            tiles=[api.memory('SPIRAM',((4+(q>>1))*20+4+(q&1))*32,32) for q in range(4)]
            ground=[unpack(tiles[(y//8)*2+x//8])[y%8*8+x%8] for y in range(16) for x in range(16)]
            write('actors',[32,32,3,6,0,0]);write('invincible',[0]);write('opening_tick',[0,0]);frames(3)
            graphic=read('opening_graphic');r=atlas[graphic*150:(graphic+1)*150];ptr=int.from_bytes(r[148:150],'little')-BASE
            hero=unpack(atlas[ptr:ptr+128]);attrs=api.memory('SRAM',s['attributes'],360)
            expected=[c if c and not(attrs[((32+y)//8)*20+(32+x)//8]&128 and (ground[y*16+x]&12)==8) else ground[y*16+x] for y in range(16) for x in range(16) for c in [hero[y*16+x]]]
            assert unpack(region())==expected,'Link did not overlay the flower correctly'
            write('actors',[128,96,3,6,0,0]);frames(3)
            assert unpack(region())==ground,'Moving Link left trails over flower'
            report['player_overlays_and_restores_composed_flower_pixels']=True
            press(10);write('physics',[0]*80);write('invincible',[0]);write('actors',[16,32,3,6,0,0]);press(128,8,0)
            assert api.memory('SRAM',s['actors'],1)==bytes([20]),'Flower failed to block walking'
            assert api.memory('SRAM',s['actors']+3,1)==bytes([4]),'Flower contact should remove one heart'
            press(128,4,0);assert api.memory('SRAM',s['actors']+3,1)==bytes([4]),'Flower ignored invincibility'
            write('invincible',[0]);write('actors',[20,32,3,6,0,0]);press(129,1,0)
            assert api.memory('SRAM',s['actors']+3,1)==bytes([4]),'Shield should not make the flower safe to touch'
            write('actors',[16,32,3,6,0,0]);write('attack',[12]);write('actors',[0],11);frames(1)
            assert api.memory('SRAM',s['actors']+9,3)==bytes([4,126,20]),'Ordinary sword damaged flower or failed to clink'
            assert api.memory('SRAM',s['sfx_id'],1)==bytes([8]),'Flower sword clink missing'
            frames(12);assert api.memory('SRAM',s['actors']+9,3)==bytes([4,126,8])
            write('actors',[128,96,3,6,0,0]);write('attack',[0]);write('actors',[0],11)
            write('link_peer',[read('world_room'),0,16,32,70]);write('link_ready',[1]);write('link_peer_age',[0]);write('assist_x',[32]);write('assist_y',[32]);write('assist_pending',[1]);frames(1)
            assert api.memory('SRAM',s['actors']+9,3)==bytes([4,126,20])
            assert api.memory('SRAM',s['actors']+3,1)==bytes([6])
            write('link_ready',[0]);press(10)
            timings=[];peak=0
            # Force all five pose patches together at every grid offset,
            # including the restoration cells left by moving/attacking peers.
            for i in range(64):
                write('actors',[96+(i&7),80+(i>>3),i&3,6,0,0]);write('attack',[1+i%14]);write('invincible',[255])
                write('link_peer',[read('world_room'),0,128+(i&7),96+(i>>3),70]);write('link_ready',[1]);write('link_peer_age',[0])
                for j in range(5):write('actors',[0],8+j*6)
                write('opening_tick',[15,0]);begin=run_to('opening_prepare_begin');endcycle=run_to('opening_prepare_end')
                timings.append(endcycle-begin);peak=max(peak,read('live_count'));healthy()
            assert max(timings)<212800,('Five-flower patch deadline',max(timings))
            report['five_simultaneous_flower_patches_with_attack_and_peer']=dict(frames=64,worst_cycles=max(timings),peak_tiles=peak)
            report['flower_pose_backing_zero_steady_tiles_collision_contact_sword_immunity_and_remote_clink']=True
            write('attack',[0]);write('link_ready',[0]);print('Flower compositing, collision, co-op and timing passed',flush=True)
            if flowers_only:report['test_scope']='flowers_only';finish();return
        if not quick:
            load(0x66)
            assert api.memory('SRAM',s['actors']+6,6)==bytes([80,64,0,8,18,0])
            write('entity_count',[1]);write('physics',[1]*80);press(10)
            write('opening_tick',[0,0]);write('actors',[0,0,3,6,0,0,80,64,0,8,18,40]);frames(8)
            assert api.memory('SRAM',s['actors']+6,2)==bytes([86,68]),'Ghini drift obeyed terrain or used wrong speed'
            write('opening_tick',[0,0]);write('actors',[0,0,3,6,0,0,112,80,0,8,18,40]);frames(1)
            assert api.memory('SRAM',s['actors']+6,3)==bytes([111,79,3]),'Ghini failed to turn inward'
            write('opening_tick',[0,0]);write('actors',[0,0,3,6,0,0,31,23,3,8,18,40]);frames(1)
            assert api.memory('SRAM',s['actors']+6,3)==bytes([32,24,0])
            write('physics',[0]*80);write('invincible',[0]);write('actors',[80,64,3,6,0,0,80,64,0,8,18,40]);frames(1)
            assert api.memory('SRAM',s['actors']+3,1)==b'\4','Ghini contact should remove one heart'
            frames(4);assert api.memory('SRAM',s['actors']+3,1)==b'\4','Ghini contact ignored invincibility'
            write('actors',[64,64,3,6,0,0,80,64,0,8,18,40]);write('attack',[12]);frames(1)
            e=api.memory('SRAM',s['actors']+6,6);assert e[3]==7 and e[2]&64 and e[5]==20
            frames(12);assert api.memory('SRAM',s['actors']+6,6)==e[:5]+bytes([8]),'One swing hit Ghini twice or recovery drifted'
            frames(8)
            for hp in range(6,-1,-1):
                write('actors',[64,64,3,6,0,0]);write('actors',[80,64],6);write('attack',[12]);frames(1)
                assert api.memory('SRAM',s['actors']+9,1)==bytes([hp]),('Ghini sword hit count',hp)
                if hp:frames(20)
            assert api.memory('SRAM',s['actors']+10,1)==bytes([254]),'Eighth local hit did not start defeat effect'
            write('attack',[0]);write('actors',[0,0,3,6,0,0,80,64,0,1,18,40])
            write('link_peer',[read('world_room'),0,60,64,70]);write('link_ready',[1]);write('link_peer_age',[0]);write('assist_x',[80]);write('assist_y',[64]);write('assist_pending',[1]);frames(1)
            assert api.memory('SRAM',s['actors']+9,2)==bytes([0,254]),'Remote sword failed to defeat Ghini'
            assert api.memory('SRAM',s['actors']+3,1)==b'\6','Remote Ghini hit damaged local player'
            write('link_ready',[0]);frames(16)
            assert api.memory('SRAM',s['actors']+10,1)[0] in (0,252,253),'Ghini did not finish poof/personal drop'
            assert all(t['native']==0 for t in coverage['types'] if t['id'] in (16,17)),'Hidden or giant Ghinis enabled without their handlers'
            report['ghini_drift_ignores_terrain_edge_turn_contact_invincibility_eight_hp_recovery_and_remote_defeat']=True
            load(0x66);press(10);write('entity_count',[1]);write('physics',[0]*80)
            write('actors',[40,96,3,6,0,0,80,64,0,8,18,40]);write('invincible',[255])
            write('link_peer',[read('world_room'),0,120,96,70]);write('link_ready',[1]);write('link_peer_age',[0])
            timings=[];peak=0
            for i in range(64):
                write('attack',[1+i%14]);write('link_peer_age',[0]);begin=run_to('opening_prepare_begin');endcycle=run_to('opening_prepare_end')
                timings.append(endcycle-begin);peak=max(peak,read('live_count'));healthy()
            assert max(timings)<212800
            report['ghini_with_both_swords_and_peer']=dict(frames=64,worst_cycles=max(timings),peak_tiles=peak)
            write('attack',[0]);write('link_ready',[0]);print('Ghini behavior, co-op and timing passed',flush=True)
            if ghini_only:report['test_scope']='ghini_only';finish();return
        load(0xbb);write('entity_count',[1]);write('physics',[0]*80);press(10)
        write('opening_tick',[0,0]);write('actors',[0,0,3,6,0,0,80,64,3,4,185,40]);frames(6)
        assert api.memory('SRAM',s['actors']+6,2)==bytes([82,64]),'Buzz Blob wandering speed'
        write('invincible',[0]);write('actors',[64,64,3,6,0,0,80,64,0,4,185,40]);write('attack',[12]);frames(1)
        assert api.memory('SRAM',s['actors']+3,1)==b'\4' and not read('attack')
        assert api.memory('SRAM',s['actors']+8,4)==bytes([4,4,185,64])
        assert api.memory('SRAM',s['sfx_id']+2,1)==bytes([15]),'Original electric effect not requested'
        pos=api.memory('SRAM',s['actors']+6,2);frames(63)
        assert api.memory('SRAM',s['actors']+6,2)==pos and api.memory('SRAM',s['actors']+11,1)==b'\1'
        frames(1);assert not api.memory('SRAM',s['actors']+8,1)[0]&4
        write('invincible',[30]);write('actors',[64,64,3,6,0,0,80,64,0,4,185,40]);write('attack',[12]);frames(1)
        assert api.memory('SRAM',s['actors']+3,1)==b'\6' and not read('attack'),'Invincibility ignored on sword shock'
        write('attack',[0]);write('invincible',[0]);write('actors',[80,64,3,6,0,0,80,64,0,4,185,40]);press(1,1,0)
        assert api.memory('SRAM',s['actors']+3,1)==b'\4','Electric body contact did not deal one heart'
        write('invincible',[0]);write('actors',[0,0,3,6,0,0,80,64,0,4,185,40])
        write('link_peer',[read('world_room'),0,60,64,70]);write('link_ready',[1]);write('link_peer_age',[0]);write('assist_x',[80]);write('assist_y',[64]);write('assist_pending',[1]);frames(1)
        assert api.memory('SRAM',s['actors']+3,1)==b'\6','Remote sword shocked the local player'
        assert api.memory('SRAM',s['actors']+8,4)==bytes([4,4,185,64]);write('link_ready',[0])
        report['buzz_wander_electric_sword_cancel_one_heart_damage_64_frame_charge_and_invincibility']=True
        report['remote_buzz_charge_without_friendly_damage_or_enemy_drop']=True
        load(0xbb);press(10);write('entity_count',[2]);write('physics',[0]*80);write('invincible',[255])
        write('actors',[16,96,3,6,0,0,48,32,4,4,185,64,112,64,2,4,185,80])
        write('link_peer',[read('world_room'),0,128,96,70]);write('link_ready',[1]);write('link_peer_age',[0])
        timings=[];peak=0
        for i in range(64):
            write('attack',[1+i%14]);write('link_peer_age',[0]);begin=run_to('opening_prepare_begin');endcycle=run_to('opening_prepare_end')
            timings.append(endcycle-begin);peak=max(peak,read('live_count'));healthy()
        assert max(timings)<212800,('Buzz Blob/peer frame budget',max(timings))
        report['two_buzz_blobs_with_swords_and_peer']=dict(frames=64,worst_cycles=max(timings),peak_tiles=peak)
        write('attack',[0]);write('link_ready',[0])
        print('Buzz Blob behavior and remote ownership passed',flush=True)
        if quick:
            report['test_scope']='buzz_only';buzz_death();finish();return
        load(0xf0);write('entity_count',[1]);write('physics',[0]*80);press(10)
        # Buried Leevers and both transition phases are harmless/untouchable.
        for direction in (0,4,12):
            write('invincible',[0]);write('attack',[12]);write('actors',[64,64,3,6,0,0,80,64,direction,2,14,24]);frames(4)
            assert api.memory('SRAM',s['actors']+9,1)==b'\2'
            assert api.memory('SRAM',s['actors']+3,1)==b'\6'
        write('attack',[0]);write('actors',[0,0,3,6,0,0,80,64,0,2,14,0]);frames(1)
        assert api.memory('SRAM',s['actors']+8,1)[0]>>2&3==1
        states={1}
        for _ in range(100):
            write('invincible',[255]);frames(4);e=api.memory('SRAM',s['actors']+6,6);states.add(e[2]>>2&3)
            if states==set(range(4)) and e[2]>>2&3==0:break
        assert states==set(range(4)),('Leever phases',states)
        write('opening_tick',[0,0]);write('actors',[0,0,3,6,0,0,80,64,11,2,14,40]);frames(4)
        assert api.memory('SRAM',s['actors']+6,2)==bytes([82,64])
        write('invincible',[0]);write('actors',[80,64,3,6,0,0,80,64,8,2,14,40]);frames(1)
        assert api.memory('SRAM',s['actors']+3,1)==b'\5'
        write('actors',[64,64,3,6,0,0,80,64,8,2,14,40]);write('attack',[12]);frames(1)
        assert api.memory('SRAM',s['actors']+9,1)==b'\1';frames(12)
        assert api.memory('SRAM',s['actors']+9,1)==b'\1','One swing hit Leever twice'
        write('attack',[0]);write('actors',[0,0,3,6,0,0,80,64,8,1,14,40])
        write('link_peer',[read('world_room'),0,60,64,70]);write('link_ready',[1]);write('link_peer_age',[0]);write('assist_x',[80]);write('assist_y',[64]);write('assist_pending',[1]);frames(1)
        assert api.memory('SRAM',s['actors']+9,2)==bytes([0,254]);write('link_ready',[0])
        report['leever_full_cycle_half_speed_safe_phases_combat_and_remote_assist']=True
        load(0x46);write('entity_count',[1]);write('physics',[1]*80);press(10)
        write('actors',[104,64,2,6,0,0,80,64,0,2,122,0]);write('attack',[12]);frames(4)
        assert api.memory('SRAM',s['actors']+6,6)==bytes([80,64,0,2,122,0]),'Perch was vulnerable or activated outside 24px'
        write('attack',[0]);write('actors',[57,64,3,6,0,0]);frames(1)
        assert api.memory('SRAM',s['actors']+8,1)==b'\1' and api.memory('SRAM',s['actors']+11,1)==bytes([34])
        fx=read('sfx_started',2);write('opening_tick',[15,0]);frames(1)
        assert read('sfx_started',2)>fx and api.memory('SRAM',s['sfx_id']+2,1)==bytes([14]),'Crow did not play original wing effect'
        frames(33);e=api.memory('SRAM',s['actors']+6,6);assert e[2]&3==2 and e[1]==47 and e[5]==48
        write('opening_tick',[0,0]);write('actors',[0,0,3,6,0,0,80,64,14,2,122,20]);frames(1)
        assert api.memory('SRAM',s['actors']+6,2)==bytes([82,64]),'Crow obeyed ground collision'
        write('opening_tick',[7,0]);write('actors',[0,0,3,6,0,0,80,64,14,2,122,1]);frames(1)
        assert api.memory('SRAM',s['actors']+8,1)[0]&3==3
        frames(40);assert api.memory('SRAM',s['actors']+9,2)==bytes([0,0]),'Fleeing crow did not leave without a drop'
        write('invincible',[0]);write('actors',[80,64,3,6,0,0,80,64,1,2,122,20]);frames(1)
        assert api.memory('SRAM',s['actors']+3,1)==b'\5'
        write('actors',[64,64,3,6,0,0,80,64,2,2,122,20]);write('attack',[12]);frames(1)
        assert api.memory('SRAM',s['actors']+9,1)==b'\1';frames(12)
        assert api.memory('SRAM',s['actors']+9,1)==b'\1','One swing hit crow twice'
        write('attack',[0]);write('actors',[0,0,3,6,0,0,80,64,65,1,122,1]);frames(1)
        e=api.memory('SRAM',s['actors']+6,6);assert e[2]&3==2 and not e[2]&64 and e[5]==48,'Crow repeated takeoff after recoil'
        write('attack',[0]);write('actors',[0,0,3,6,0,0,80,64,2,1,122,20])
        write('link_peer',[read('world_room'),0,60,64,70]);write('link_ready',[1]);write('link_peer_age',[0]);write('assist_x',[80]);write('assist_y',[64]);write('assist_pending',[1]);frames(1)
        assert api.memory('SRAM',s['actors']+9,2)==bytes([0,254]);write('link_ready',[0])
        report['crow_perch_trigger_takeoff_dive_flee_sound_combat_and_remote_assist']=True
        cut=next(e for e in json.loads((src/'sfx.json').read_text()) if e['name']=='CUT')
        write('opening_tick',[15,0]);write('cut_time',[0]);write('attack',[0]);write('actors',[0,0,3,6,0,0,80,64,1,2,122,20])
        write('sfx_id',[10],2);write('sfx_position',list(cut['offset'].to_bytes(2,'little')),4);write('sfx_left',[cut['frames']],2);frames(1)
        assert api.memory('SRAM',s['sfx_id']+2,1)==bytes([10]),'Wing sound interrupted the cut effect tail'
        report['crow_wing_effect_preserves_weapon_noise_priority']=True
        load(0x58)
        assert all(api.memory('SRAM',s['actors']+10+i*6,1)!=bytes([122]) for i in range(read('entity_count'))),'Quest crow treated as an ordinary enemy'
        report['castle_quest_crow_retains_missing_status']=True
        load(0xde);press(10);write('physics',[0]*80);write('entity_count',[3])
        write('actors',[40,96,3,6,0,0,40,32,8,2,14,175,80,64,8,2,14,175,112,80,8,2,14,175]);write('invincible',[255])
        write('link_peer',[read('world_room'),0,104,96,70]);write('link_ready',[1]);write('link_peer_age',[0])
        timings=[];peak=0
        for i in range(64):
            write('attack',[1+i%14]);write('link_peer_age',[0]);begin=run_to('opening_prepare_begin');endcycle=run_to('opening_prepare_end')
            timings.append(endcycle-begin);peak=max(peak,read('live_count'));healthy()
        assert max(timings)<212800,('Leever/peer frame budget',max(timings))
        report['three_leevers_with_swords_and_peer']=dict(frames=64,worst_cycles=max(timings),peak_tiles=peak)
        write('attack',[0]);write('link_ready',[0]);print('Leever/crow behavior and timing passed',flush=True)
        native=0;visited=0
        byroom={}
        for t in coverage['types']:
            for e in t['placements']:
                if e['status']=='native':byroom.setdefault(e['room'],[]).append(dict(e,id=t['id']))
        for room,es in sorted(byroom.items()):
            load(room);count=read('entity_count');data=api.memory('SRAM',s['actors']+6,count*6)
            actual=sorted((data[i*6],data[i*6+1],data[i*6+4]) for i in range(count) if data[i*6+3])
            expected=sorted((e['x']*16,e['y']*16,e['id']) for e in es)
            assert actual==expected,('Placements',room,actual,expected)
            native+=len(es);visited+=1
        report.update(native_placements=native,rooms_checked=visited)
        print('Source placements:',native,'in',visited,'rooms',flush=True)
        for sign in coverage['readables']:
            load(sign['room']);write('entity_count',[0]);x=sign['cell']%10*16;y=(sign['cell']//10+1)*16
            assert y<=112,('Unreachable sign',sign)
            write('actors',[x,y,1,6,0,0]);frames(3)
            before=api.memory('SPIRAM',0x12000,10240);press(256,wait=8)
            assert read('dialogue')==254,('No readable dialogue',sign)
            assert api.memory('SPIRAM',0x19100,128)==signs[sign['room']*128:(sign['room']+1)*128]
            for _ in range(12):
                if not read('dialogue'):break
                press(256)
            assert not read('dialogue');frames(3)
            assert api.memory('SPIRAM',0x12000,10240)==before,('Dialogue damaged background',sign)
        report['readables_verified']=len(coverage['readables'])
        print('Readables:',len(coverage['readables']),flush=True)
        for hazard in coverage['hazards']:
            load(hazard['room']);write('entity_count',[0]);write('physics',[0]*80);write('physics',[1],hazard['cell']);press(10)
            x=hazard['cell']%10*16;y=hazard['cell']//10*16;assert x>=16
            write('actors',[x-16,y,3,6,0,0]);write('invincible',[0]);press(128,6)
            assert api.memory('SRAM',s['actors']+3,1)==b'\5',('Cactus damage',hazard)
            press(128,6);assert api.memory('SRAM',s['actors']+3,1)==b'\5','Cactus ignored invincibility'
        report['cactus_contacts_verified']=len(coverage['hazards'])
        print('Cactus contacts:',len(coverage['hazards']),flush=True)
        load(0xad);write('entity_count',[1]);write('physics',[0]*80);press(10);assert not read('exploration')
        # Buried and emerging Zols are harmless and cannot be sword-killed.
        write('actors',[80,64,3,6,0,0,80,64,0,1,155,80]);frames(2)
        assert api.memory('SRAM',s['actors']+3,1)==b'\6'
        write('actors',[64,64,3,6,0,0,80,64,0,1,155,0]);frames(1)
        assert api.memory('SRAM',s['actors']+8,1)[0]>>2&7==1
        press(256);assert api.memory('SRAM',s['actors']+9,1)==b'\1'
        # Run a complete emergence/hopping/retreat cycle while invulnerable.
        write('attack',[0]);write('actors',[64,64,3,6,0,0,80,64,0,1,155,0]);write('invincible',[255])
        states=set()
        for _ in range(160):
            write('invincible',[255]);frames(4);d=api.memory('SRAM',s['actors']+8,1)[0];states.add((d>>2)&7)
            if len(states)==7 and (d>>2)&7==0:break
        assert states==set(range(7)),('Hiding phases',states)
        report['hiding_zol_full_cycle_and_safe_emergence']=True
        write('actors',[64,64,3,6,0,0,80,64,16,1,155,10]);write('attack',[12]);frames(1)
        assert api.memory('SRAM',s['actors']+9,1)==b'\0';assert api.memory('SRAM',s['actors']+10,1)==bytes([254])
        report['hiding_zol_sword_no_split']=True
        write('attack',[0]);write('actors',[0,0,3,6,0,0,80,64,16,1,155,10]);write('opening_tick',[0,0])
        write('link_peer',[read('world_room'),0,60,64,70]);write('link_ready',[1]);write('link_peer_age',[0]);write('assist_x',[80]);write('assist_y',[64]);write('assist_pending',[1]);frames(1)
        assert api.memory('SRAM',s['actors']+9,1)==b'\0';frames(17)
        assert api.memory('SRAM',s['actors']+10,1)==bytes([252]);money=read('wallets',2);write('actors',[80,64,0,6,0,0]);frames(18);assert read('wallets',2)==money+1
        report['remote_assist_and_personal_drop']=True
        write('link_ready',[0]);load(0xf4);write('entity_count',[1]);write('physics',[0]*80);press(10)
        write('actors',[0,0,3,6,0,0,80,64,3,2,198,20]);frames(6)
        assert api.memory('SRAM',s['actors']+6,2)==bytes([86,64])
        write('opening_tick',[0,0]);write('actors',[0,0,3,6,0,0,80,64,0,2,198,20]);frames(6)
        assert api.memory('SRAM',s['actors']+6,2)==bytes([80,66])
        write('actors',[64,64,3,6,0,0,80,64,0,2,198,20]);write('attack',[12]);frames(1);assert api.memory('SRAM',s['actors']+9,1)==b'\1'
        frames(12);assert api.memory('SRAM',s['actors']+9,1)==b'\1','One swing hit crab twice'
        frames(20);write('actors',[64,64,3,6,0,0,80,64,0,1,198,20]);press(256);assert api.memory('SRAM',s['actors']+9,1)==b'\0'
        report['crab_asymmetric_speed_and_combat']=True
        load(0x0a);write('entity_count',[1]);write('physics',[0]*80);press(10)
        # Grounded Tektites rest, launch diagonally, arc above their collision
        # anchor, reflect independently at walls, land, then wait 16..79 ticks.
        write('actors',[0,0,3,6,0,0,80,64,0,2,13,5]);frames(4)
        assert api.memory('SRAM',s['actors']+6,2)==bytes([80,64])
        frames(1);e=api.memory('SRAM',s['actors']+6,6);assert e[2]&128 and 34<=e[5]<=48
        duration=e[5];dx=-1 if e[2]&1 else 1;dy=-1 if e[2]&2 else 1
        frames(8);assert api.memory('SRAM',s['actors']+6,2)==bytes([80+dx*8,64+dy*8])
        frames(duration-8);e=api.memory('SRAM',s['actors']+6,6);assert not e[2]&128 and 16<=e[5]<=79
        write('actors',[0,0,3,6,0,0,144,64,128,2,13,20]);frames(1)
        e=api.memory('SRAM',s['actors']+6,6);assert e[0]==144 and e[2]&1 and e[1]==65
        frames(1);assert api.memory('SRAM',s['actors']+6,2)==bytes([143,66])
        report['tektite_rest_diagonal_jump_landing_and_wall_reflection']=True
        write('invincible',[0]);write('actors',[80,64,3,6,0,0,80,64,0,2,13,10]);frames(1)
        assert api.memory('SRAM',s['actors']+3,1)==b'\5'
        write('actors',[64,64,3,6,0,0,80,64,0,2,13,10]);write('attack',[12]);frames(1)
        assert api.memory('SRAM',s['actors']+9,1)==b'\1';frames(12)
        assert api.memory('SRAM',s['actors']+9,1)==b'\1','One swing hit Tektite twice'
        write('attack',[0]);write('actors',[0,0,3,6,0,0,80,64,128,1,13,20])
        write('link_peer',[read('world_room'),0,60,64,70]);write('link_ready',[1]);write('link_peer_age',[0]);write('assist_x',[80]);write('assist_y',[64]);write('assist_pending',[1]);frames(1)
        assert api.memory('SRAM',s['actors']+9,2)==bytes([0,254]);write('link_ready',[0])
        report['tektite_contact_two_hits_cooldown_and_remote_assist']=True
        # All three authored A0 hearts occupy bushes. A sword can collect
        # each heart as soon as it reveals it. Re-entry resets the pickups.
        load(0xa0);assert read('entity_count')==6;press(10)
        for cell in (24,25,26):
            x=cell%10*16;y=cell//10*16
            write('actors',[x-16,y,3,1,0,0]);frames(1)
            heart=next(i for i in range(6) if api.memory('SRAM',s['actors']+6+i*6,2)==bytes([x,y]) and api.memory('SRAM',s['actors']+10+i*6,1)==b'\x2d')
            assert api.memory('SRAM',s['actors']+11+heart*6,1)==b'\0'
            press(256,wait=16);assert api.memory('SRAM',s['physics']+cell,1)==b'\0'
            assert api.memory('SRAM',s['actors']+11+heart*6,1)==b'\1'
            assert api.memory('SRAM',s['actors']+3,1)==b'\3'
            assert api.memory('SRAM',s['actors']+9+heart*6,1)==b'\0'
            write('actors',[x,y]);frames(20)
            assert api.memory('SRAM',s['actors']+3,1)==b'\3'
        load(0xa0);assert read('entity_count')==6
        assert all(api.memory('SRAM',s['actors']+9+i*6,1)==b'\2' for i in range(3,6))
        # Worst recovery-field visibility: three flying butterflies and all
        # three revealed hearts, with Link and a same-room peer present.
        press(10);write('physics',[0]*80);write('actors',[112,96,3,3,0,0]);write('invincible',[255])
        write('link_peer',[read('world_room'),0,128,96,70]);write('link_ready',[1]);write('link_peer_age',[0])
        timings=[];peak=0
        for _ in range(64):
            write('link_peer_age',[0]);begin=run_to('opening_prepare_begin');endcycle=run_to('opening_prepare_end')
            timings.append(endcycle-begin);peak=max(peak,read('live_count'));healthy()
        assert max(timings)<212800,('Six-actor field deadline',max(timings))
        report['authored_hearts_hidden_cut_collected_once_and_respawn']=True
        report['six_actor_field_with_peer']=dict(frames=64,worst_cycles=max(timings),peak_tiles=peak)
        buzz_death();finish()
    except Exception as e:report['error']=repr(e);raise
    finally:
        (out/('fairies-results.json' if fairy_only else 'sword-pickups-results.json' if sword_only else 'controls-results.json' if controls_only else 'rocks-results.json' if rocks_only else 'cukeman-results.json' if cukeman_only else 'powder-results.json' if powder_only else 'witch-results.json' if witch_only else 'toadstool-results.json' if toadstool_only else 'shells-results.json' if shells_only else 'cave-runtime-results.json' if cave_only else 'fish-results.json' if fish_only else 'giants-results.json' if giants_only else 'flowers-results.json' if flowers_only else 'ghini-results.json' if ghini_only else 'buzz-results.json' if quick else 'results.json')).write_text(json.dumps(report,indent=2));print(json.dumps(report),flush=True)
        if api:api.close()
        if proc and proc.poll() is None:proc.terminate();proc.wait()
        fixture.cleanup()

if __name__=='__main__':main()
