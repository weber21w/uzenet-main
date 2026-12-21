"""Isolated AVR Moldorm arena: controls, tail combat and full-render deadlines."""
import hashlib,json,os,shutil,subprocess,time,sys
from PIL import Image
from export_ladx import rgb_dac
from emulator_test import Api,ROOT
from paths import emulator_command
from check_link import free_port
from test_scanout import symbols

def main():
    src=ROOT/'default/boss';out=ROOT/'default/boss-test';out.mkdir(exist_ok=True)
    manifest=json.loads((src/'manifest.json').read_text())
    for f in manifest['files']:shutil.copy2(src/f['name'],out/f['name'])
    shutil.copy2(src/'boss.uze',out/'boss.uze');(out/'eeprom.bin').write_bytes(bytes([255])*2048)
    port=free_port();s=symbols('boss');api=proc=None;report={'passed':False,'rom_sha256':hashlib.sha256((src/'boss.uze').read_bytes()).hexdigest()}
    (out/'config.cfg').write_text(f'ApiServer=1\nApiServerPort={port}\nFrameRateLimiter=0\nAudioMasterVolume=0\nSpiRamPagesMode=3\n')
    startup=None
    if os.name=='nt':startup=subprocess.STARTUPINFO();startup.dwFlags|=subprocess.STARTF_USESHOWWINDOW;startup.wShowWindow=0
    try:
        proc=subprocess.Popen(emulator_command(out/'boss.uze'),cwd=out,startupinfo=startup,stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
        for _ in range(200):
            try:api=Api(port,pad8='ReadButtons8' in s);break
            except OSError:assert proc.poll() is None;time.sleep(.1)
        api.command('LOAD_ROM WAIT '+(out/'boss.uze').as_posix())
        def read(n,k=1):return int.from_bytes(api.memory('SRAM',s[n],k),'little')
        def write(n,data):api.command(f'WRITE_MEM SRAM {s[n]} '+' '.join(map(str,data)))
        def spi(at,data):api.command(f'WRITE_MEM SPIRAM {at} '+' '.join(map(str,data)))
        raw=(src/'ARENAREF.DAT').read_bytes();main_art=(ROOT/'default/combat/SPRITES.DAT').read_bytes();boss_art=(src/'BOSSREF.DAT').read_bytes()
        bg=[(raw[(y//8*20+x//8)*32+(y&7)*4+(x&7)//2]>>(0 if x&1 else 4))&15 for y in range(128) for x in range(160)]
        def pixels_check(save=False):
            expected=bg[:];attrs=api.memory('SRAM',s['attributes'],360);pal=api.memory('SRAM',s['live_palette'],128)
            assert pal==raw[11960:12088],('Arena palette changed',[(i,a,b) for i,(a,b) in enumerate(zip(pal,raw[11960:12088])) if a!=b][:12])
            def draw(x,y,g):
                remote=128<=g<160
                if remote:g&=31
                elif g>=160:g-=32
                art,base,index=(boss_art,0xa000,g-152) if g>=152 else (main_art,0x6c00,g)
                at=int.from_bytes(art[index*150+148:index*150+150],'little')-base
                v=[c for b in art[at:at+128] for c in (b>>4,b&15)]
                for yy in range(16):
                    for xx in range(16):
                        px=x+xx;py=y+yy
                        if not(0<=px<160 and 0<=py<128):continue
                        c=v[yy*16+xx]
                        if c:
                            p=py*160+px;a=attrs[py//8*20+px//8]
                            if not(a&128 and 8<=expected[p]<=11):expected[p]=c|8 if remote else c
            tick=read('opening_tick',2);a=api.memory('SRAM',s['actors'],18);bx,by=a[6:8]
            for part,delta in ((4,46),(3,36),(2,24),(1,12)):
                x,y=api.memory('SPIRAM',0x14d00+((read('boss_index')-delta)&127)*2,2)
                draw(x,y,216+(0 if part<3 else 1 if part==3 else 2+((tick>>3)&1)))
            for q in range(4):draw(bx-8+(q&1)*16,by-8+(q>>1)*16,184+read('boss_pose')*4+q)
            for who in (0,2):
                x,y,d,hp,swing,inv=a[who*6:who*6+6]
                if not hp or inv&4:continue
                if swing:
                    f=api.memory('FLASH',s['swing_frames']+(d*3+(0 if swing>11 else 1 if swing>8 else 2))*6,6)
                    for i in range(2):
                        dx=int.from_bytes(f[2+i*2:3+i*2],'little',signed=True);dy=int.from_bytes(f[3+i*2:4+i*2],'little',signed=True)
                        draw(max(0,min(144,x+dx)),max(0,min(112,y+dy)),f[i])
                else:draw(x,y,(128 if who else 0)+13+d*2+((tick>>3)&1))
            actual=[c for b in api.memory('SPIRAM',0x12000,10240) for c in (b>>4,b&15)]
            diffs=[i for i,(a,b) in enumerate(zip(actual,expected)) if pal[attrs[i//160//8*20+(i%160)//8]*16+a]!=pal[attrs[i//160//8*20+(i%160)//8]*16+b]]
            if save or diffs:
                tag=read('cached_graphic',2);graphic=tag&255;data,base,index=(boss_art,0xa000,graphic-152) if graphic>=152 else (main_art,0x6c00,graphic)
                at=int.from_bytes(data[index*150+148:index*150+150],'little')-base if tag&256 else index*150+20
                report['sprite_probe']=dict(tag=tag,actual=list(api.memory('SRAM',s['sprite'],32)),expected=list(data[at:at+32]))
                for name,v in [('native',actual),('expected',expected)]:
                    im=Image.new('RGB',(160,128));im.putdata([rgb_dac(pal[attrs[i//160//8*20+(i%160)//8]*16+c]) for i,c in enumerate(v)]);im.resize((640,512),Image.Resampling.NEAREST).save(out/f'moldorm-{name}.png')
            assert not diffs,('Boss/source pixels',len(diffs),[(i%160,i//160,actual[i],expected[i]) for i in diffs[:12]])
        def healthy():assert not read('live_error') and ('--characterize' in sys.argv or '--combat' in sys.argv or (not read('live_missed') and not read('music_underruns',2))),{n:read(n,2 if n=='music_underruns' else 1) for n in ('live_error','live_missed','music_underruns')}
        def frames(n):api.frames(n);healthy()
        def run_to(name):
            api.command(f'RUN_TO {s[name]//2}')
            for _ in range(500):
                st=api.command('RUN_STATUS')
                if st['paused'] and not st['run_target_active']:return api.command('READ_REGS')['cycle']
                time.sleep(.002)
            raise TimeoutError(name)
        def profile_totals(updates):
            nm='C:/Program Files (x86)/Atmel/Studio/7.0/toolchain/avr8/avr8-gnu-toolchain/bin/avr-nm.exe'
            totals={}
            for line in subprocess.check_output([nm,'-S',str(src/'boss.elf')],text=True).splitlines():
                a=line.split()
                if len(a)!=4 or a[3] not in ('Draw','Cache','Fetch','BlitRows','Flush','FlushRows','BossRender','SpiRamReadInto','SpiRamReadU32','SpiRamReadU8','spiram_address','BlitBossRows','ReadPacked','ArenaDrain','ArenaRead','ArenaRestore','ArenaFinish'):continue
                first=int(a[0],16)//2;count=int(a[1],16)//2;total=0
                for at in range(first,first+count,48):total+=sum(v['cycles'] for v in api.command(f'READ_PROFILE {at} {min(48,first+count-at)}')['samples'])
                totals[a[3]]=total/updates
            report['profile_cycles_per_update']=totals
        if '--probe' in sys.argv:
            api.frames(300);report['boot']={n:read(n,2 if n=='music_underruns' else 1) for n in ('live_error','live_missed','live_peak','live_count','music_underruns')}
            api.screenshot(out/'moldorm-probe.bmp')
            timings=[]
            for _ in range(16):
                begin=run_to('boss_prepare_begin');update=run_to('BossUpdate');render=run_to('BossRender');music=run_to('Music');service=run_to('MusicService') if 'MusicService' in s else None
                phase={n:read(n) for n in ('sync_phase','sync_pulse','sync_flags')}
                endcycle=run_to('boss_prepare_end');deadline=run_to('live_render')
                if service is None:service=endcycle
                timings.append(dict(cycles=endcycle-begin,budget=deadline-begin,tiles=read('live_count'),control=update-begin,update_hud=render-update,render=music-render,music=service-music,service=endcycle-service,phase=phase))
            report['probe']=timings
            api.command('PROFILE CLEAR');api.command('PROFILE ON');before=read('live_updates',2);api.frames(64);after=read('live_updates',2);api.command('PROFILE OFF')
            profile_totals(after-before)
            return
        frames(300);assert read('live_enabled')
        if '--audio' in sys.argv:
            from export_music import decode
            from check_audio import expected
            def verify_music(name):
                f,loop=decode((src/(name+'.GBR')).read_bytes());i=read('GbStreamFrameIndex',4);loops=read('GbStreamLoops',4)
                h,w=expected(f,loop,i,loops)
                assert read('GbStreamWriteHash',2)==h and read('GbStreamWrites',4)==w,(name,i,loops)
                assert not read('music_underruns',2)
                return dict(frames=i,loops=loops,writes=w,hash=h)
            write('boss_pause',[1]);write('actors',[48,80,0,0,0,0]);api.command(f'WRITE_MEM SRAM {s["actors"]+12} 96 80 0 0 0 0')
            for _ in range(10):api.frames(240)
            healthy();report['boss_music']=verify_music('MOLDORM');assert report['boss_music']['loops']>=1
            print('Resident boss music loop and register hash passed',flush=True)
            write('music_request',[0xde])
            for _ in range(4):api.frames(250)
            assert read('music_track')==0x5e
            report['defeat_music']=verify_music('DEFEAT');assert report['defeat_music']['loops']>=1
            report.update(passed=True,scope='resident music stream correctness only',audio_underruns=read('music_underruns',2),sd_reads_during_play=read('music_sd_reads',2))
            return
        if '--combat' in sys.argv:
            def press(player,mask,n=2,wait=2):api.command(f'SET_INPUT {player} {mask} {n}');frames(n+wait)
            def fixture(player=0,hp=4):
                write('boss_pause',[0]);write('boss_death',[0,0]);write('boss_index',[0]);write('opening_tick',[8,0]);write('boss_x',[0,6]);write('boss_y',[0,2])
                write('actors',[64 if not player else 16,80 if not player else 96,3,6,0,255,96,32,0,hp,0,0,64 if player else 128,80 if player else 96,3,6,0,255])
                for at in range(0,256,64):spi(0x14d00+at,[80,80]*32)
                write('arena_previous',[0,0,0,0]);api.command('CLEAR_INPUT 0');api.command('CLEAR_INPUT 1')
            press(0,8,2,8);assert api.memory('SRAM',s['actors']+9,1)==bytes([4])
            write('boss_pause',[1]);x=api.memory('SRAM',s['actors'],1)[0];press(0,128,4)
            assert api.memory('SRAM',s['actors'],1)[0]>x,'Controller movement did not work'
            report['controller_move_and_restart']=True
            fixture();press(0,256);assert api.memory('SRAM',s['actors']+9,1)==bytes([3]),'Tail did not take sword damage'
            frames(12);assert api.memory('SRAM',s['actors']+9,1)==bytes([3]),'One swing hit twice during recovery'
            report['tail_only_damage_and_hit_recovery']=True
            fixture();write('actors',[80,32,3,6,0,255]);press(0,256)
            assert api.memory('SRAM',s['actors']+9,1)==bytes([4]),'Armored head took sword damage'
            assert api.memory('SRAM',s['sfx_id'],1)==bytes([8]),'Armored head did not clink'
            report['head_armor_and_clink']=True
            fixture();write('actors',[80,80,0,6,0,0]);press(0,1,1,0)
            assert api.memory('SRAM',s['actors']+3,1)==bytes([4]),'Boss contact was blocked by the shield'
            report['unblockable_one_heart_body_contact']=True
            fixture(1);press(1,256);assert api.memory('SRAM',s['actors']+9,1)==bytes([3]),'Second controller cannot hit tail'
            assert api.memory('SRAM',s['actors']+3,1)==bytes([6]),'Partner attack caused friendly fire'
            report['second_controller_tail_assistance_without_friendly_fire']=True
            fixture(hp=1);frames(1);assert read('boss_index')==2,'Enraged boss did not take two recorded movement steps'
            report['one_hp_enraged_double_step_history']=True
            fixture(hp=1);press(0,256,2,2);assert read('boss_death',2) and api.memory('SRAM',s['actors']+9,1)==bytes([0])
            write('actors',[0,96,0,0,0,0]);api.command(f'WRITE_MEM SRAM {s["actors"]+12} 128 96 0 0 0 0')
            frames(240);assert read('boss_death',2)==224 and read('music_track')==0x5e,'Defeat sequence or source defeat music did not complete'
            actual=[c for b in api.memory('SPIRAM',0x12000,10240) for c in (b>>4,b&15)]
            assert actual==bg,'Defeat left boss pixels on the floor'
            press(0,8,2,8);assert not read('boss_death',2) and api.memory('SRAM',s['actors']+9,1)==bytes([4]) and read('music_track')==0x19
            assert not read('music_underruns',2)
            report.update(passed=True,scope='combat correctness only; 60 Hz is checked separately',defeat_removes_all_segments_and_poofs=True,source_defeat_music=True,restart_after_defeat=True,audio_underruns=read('music_underruns',2))
            return
        api.screenshot(out/'moldorm-start.bmp')
        if '--stress' not in sys.argv:
            for _ in range(32):frames(32)
            report['natural_movement_1024_fields']=True
        start=s['__bss_end'];end=min(4096,api.command('READ_REGS')['sp']-48)
        for at in range(start,end,64):api.command(f'WRITE_MEM SRAM {at} '+' '.join(['165']*min(64,end-at)))
        # Frozen AI, but real complete rendering/music/preparation. Every head
        # pose and X/Y alignment, with four history-sourced body/tail sections.
        write('boss_pause',[1]);write('boss_index',[0]);write('boss_death',[0,0]);write('live_peak',[0])
        run_to('boss_prepare_end')
        write('vram',[255]*360);write('previous_count',[0]) # Setup discards the distant natural probe's footprint.
        backing=bytes(bg[i]*16+bg[i+1] for i in range(0,len(bg),2))
        for at in range(0,len(backing),128):spi(0x12000+at,backing[at:at+128])
        write('sync_flags',[read('sync_flags')&~1])
        timings=[];peak=unique=passes=verified=0;missed=last_missed=read('live_missed')
        if '--trace' in sys.argv:api.command('PROFILE CLEAR');api.command('PROFILE ON')
        active_ai='--active-ai' in sys.argv
        if active_ai:write('boss_pause',[0])
        report['active_ai']=active_ai
        offsets=(10,26,27,29,31,41,43,52,63) if '--focused' in sys.argv else range(64)
        for pose in range(8):
            for offset in offsets:
                x,y=80+(offset&7),24+(offset>>3)
                write('actors',[32,96,3,6,12,0,x,y,0,4,0,0,112,96,2,6,12,0]);write('boss_pose',[pose])
                for delta,dy in ((12,12),(24,24),(36,36),(46,46)):
                    spi(0x14d00+((-delta)&127)*2,[x,y+dy])
                if active_ai:
                    write('boss_index',[0]);write('boss_x',list((x*16).to_bytes(2,'little')));write('boss_y',list((y*16).to_bytes(2,'little')))
                    write('actors',[32,96,3,6,12,0,x,y,0,1,0,0,112,96,2,6,12,0])
                begin=run_to('boss_prepare_begin')
                if active_ai:
                    # Charge real one-HP AI/steering/contact/audio work, then
                    # restore exact render geometry while the CPU is paused.
                    run_to('BossRender')
                    write('actors',[32,96,3,6,11,0,x,y,0,1,0,0,112,96,2,6,11,0]);write('boss_pose',[pose]);write('boss_index',[0])
                    for delta,dy in ((12,12),(24,24),(36,36),(46,46)):spi(0x14d00+((-delta)&127)*2,[x,y+dy])
                    if 'boss_parts' in s:write('boss_parts',[v for dy in (12,24,36,46) for v in (x,y+dy)])
                if '--trace' in sys.argv:
                    st={n:read(n) for n in ('sync_phase','sync_pulse','sync_flags')};u=run_to('BossUpdate');r=run_to('BossRender');m=run_to('Music');ss=run_to('MusicService') if 'MusicService' in s else None;endcycle=run_to('boss_prepare_end')
                    if ss is None:ss=endcycle
                    report.setdefault('case_trace',[]).append(dict(pose=pose,offset=offset,start=st,control=u-begin,update=r-u,render=m-r,music=ss-m,service=endcycle-ss))
                    if offset==7:
                        api.command('PROFILE OFF');profile_totals(8);return
                else:endcycle=run_to('boss_prepare_end')
                timings.append(endcycle-begin);peak=max(peak,read('live_peak'))
                unique=max(unique,read('arena_used'));passes=max(passes,read('arena_passes'))
                now=read('live_missed');missed+=(now-last_missed)&255;last_missed=now
                if endcycle-begin>=212800 and 'first_overrun' not in report:report['first_overrun']=dict(pose=pose,offset=offset,elapsed=endcycle-begin,unique=read('arena_used'),scratch_peak=read('live_peak'),passes=read('arena_passes'))
                if '--all-pixels' in sys.argv or offset in (0,7,27,63):pixels_check(pose==7 and offset==63);verified+=1
                healthy()
        if '--characterize' not in sys.argv:assert max(timings)<212800,('Boss deadline',max(timings))
        report['all_head_poses_offsets_two_players_and_swords']=dict(cases=len(timings),worst_cycles=max(timings),peak_tiles=peak,unique_tiles=unique,flush_passes=passes,source_pixel_cases=verified,overruns=sum(t>=212800 for t in timings))
        guard=api.memory('SRAM',start,end-start);untouched=next((i for i,v in enumerate(guard) if v!=165),len(guard))
        assert untouched>=64,('Stack guard',untouched)
        report.update(passed=max(timings)<212800 and not missed and not read('music_underruns',2),stack_guard_untouched_bytes=untouched,missed_fields_total=missed,missed_counter_mod256=read('live_missed'),audio_underruns=read('music_underruns',2))
        (out/('active-ai-timings.json' if active_ai else 'timings.json')).write_text(json.dumps(timings))
        api.screenshot(out/'moldorm-stress.bmp')
    except Exception as e:report['error']=repr(e);raise
    finally:
        name='audio-results.json' if '--audio' in sys.argv else 'combat-results.json' if '--combat' in sys.argv else 'probe-results.json' if '--probe' in sys.argv else 'trace-results.json' if '--trace' in sys.argv else 'active-ai-results.json' if '--active-ai' in sys.argv else 'results.json'
        (out/name).write_text(json.dumps(report,indent=2));print(json.dumps(report),flush=True)
        if api:api.close()
        if proc and proc.poll() is None:proc.terminate();proc.wait()
    if '--characterize' in sys.argv and not report['passed']:raise SystemExit(1)

if __name__=='__main__':main()
