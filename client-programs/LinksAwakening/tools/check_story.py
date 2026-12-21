"""Exercise original shield/sword cue ordering and the death/continue flow."""
import json,os,re,shutil,subprocess,time
from emulator_test import Api,ROOT
from paths import emulator_command
from test_scanout import symbols
from check_link import free_port

def main():
    src=ROOT/'default/combat';out=ROOT/'default/story-test';out.mkdir(exist_ok=True)
    sym=symbols('combat');port=free_port();api=proc=None;report=dict(passed=False)
    for p in [*src.glob('*.DAT'),*src.glob('*.GBR')]:
        if not re.fullmatch(r'R[0-9A-F]{2}\.DAT',p.name) and p.name!='sfx-source.gbr':shutil.copy2(p,out/p.name)
    shutil.copy2(ROOT/'default/LINKAWAK.UZE',out/'LINKAWAK.UZE')
    (out/'eeprom.bin').write_bytes(bytes([255])*2048)
    (out/'config.cfg').write_text(f'ApiServer=1\nApiServerPort={port}\nFrameRateLimiter=0\nAudioMasterVolume=0\nSpiRamPagesMode=3\n')
    startup=None
    if os.name=='nt':startup=subprocess.STARTUPINFO();startup.dwFlags|=subprocess.STARTF_USESHOWWINDOW;startup.wShowWindow=0
    try:
        with (out/'emulator.log').open('w') as log:
            proc=subprocess.Popen(emulator_command(out/'LINKAWAK.UZE'),cwd=out,startupinfo=startup,stdout=log,stderr=log)
            for _ in range(200):
                try:api=Api(port,pad8='ReadButtons8' in symbols('combat'));break
                except OSError:assert proc.poll() is None;time.sleep(.1)
            assert api
            api.command('LOAD_ROM WAIT '+(out/'LINKAWAK.UZE').as_posix())
            def read(n,k=1):return int.from_bytes(api.memory('SRAM',sym[n],k),'little')
            def write(n,v,offset=0):api.command(f'WRITE_MEM SRAM {sym[n]+offset} '+' '.join(map(str,v)))
            def healthy():
                assert not read('live_error') and not read('live_missed') and not read('music_underruns',2),{n:read(n,k) for n,k in [('live_error',1),('live_missed',1),('music_underruns',2),('music_track',1),('music_running',1),('music_head',1),('music_tail',1),('music_cached',2),('music_read',2),('music_write',2),('music_prefetch',4),('music_bytes',4),('GbStreamFrameIndex',4),('sync_phase',1),('sync_pulse',1),('entity_count',1)]}
            def frames(n):api.frames(n);healthy()
            def press(mask,n=2,wait=4):api.command(f'SET_INPUT 0 {mask} {n}');frames(n+wait)
            def until(test,limit=4000):
                for _ in range(limit//4):
                    if test():return
                    frames(4)
                raise AssertionError({n:read(n) for n in ('screen','opening_phase','dialogue','music_track','interior','world_room')})
            def close():
                for _ in range(60):
                    if not read('dialogue'):return
                    press(256)
                raise AssertionError('Dialogue stuck')
            frames(300);until(lambda:read('live_enabled') and read('screen')==0)
            start=sym['__bss_end'];end=min(4096,api.command('READ_REGS')['sp']-48)
            for at in range(start,end,64):api.command(f'WRITE_MEM SRAM {at} '+' '.join(['165']*min(64,end-at)))
            write('created',[1]);press(8,wait=120);press(256,wait=80)
            until(lambda:read('dialogue')==1);assert read('music_track')==0x1c
            close();assert read('opening_phase')==2
            press(128,24);until(lambda:read('opening_phase')==3)
            write('actors',[96,80,1,6,0,0]);press(256);assert read('dialogue')==4
            close();until(lambda:read('opening_phase')==4 and read('music_track')==0x10)
            assert not read('shields')
            until(lambda:read('dialogue')==5);assert read('shields')&1
            close();until(lambda:read('opening_phase')==3)
            report['shield_fanfare_and_grant']=True
            write('actors',[72,95,0,6,0,0]);press(32,wait=160)
            assert read('opening_room') and read('world_room')==0xa2
            press(10);assert read('exploration')
            write('world_room',[0xf1]);write('actors',[144,32,3,6,0,0]);press(128,1,0)
            until(lambda:read('world_room')==0xf2 and not read('scroll_state'))
            write('entity_count',[0]);press(10);assert not read('exploration')
            write('actors',[56,52,0,6,0,0]);press(0)
            until(lambda:read('dialogue')==7);assert read('music_track')==0x22
            close();until(lambda:not read('dialogue') and read('music_track')==0x1d)
            report['owl_music_and_restore']=True
            write('actors',[80,68,0,6,0,0]);press(32)
            until(lambda:read('opening_phase')==7 and read('music_track')==0x0f)
            assert read('swords')&1 and not read('dialogue') and not read('music_resume')
            position=api.memory('SRAM',sym['actors'],2);press(128,40)
            assert api.memory('SRAM',sym['actors'],2)==position and not read('dialogue')
            until(lambda:read('dialogue')==8);frames(400)
            assert read('music_track')==0x0f and not read('music_resume'),'Held fanfare resumed before its script'
            api.screenshot(out/'sword-held.bmp')
            close();until(lambda:read('opening_phase')==5 and read('music_track')==0x31)
            frames(100);assert read('opening_phase')==3
            before=read('GbStreamFrameIndex',4)
            press(10);write('actors',[144,64,3,6,0,0]);press(128,1,0)
            until(lambda:read('world_room')==0xf3 and not read('scroll_state'))
            assert read('music_track')==0x31 and read('GbStreamFrameIndex',4)>before
            report['sword_script_and_intro']=True
            write('music_request',[0x10]);until(lambda:read('music_track')==0x10)
            until(lambda:read('music_track')==5 and not read('music_resume'))
            report['later_item_resumes_regular_overworld']=True
            write('swords',[0]);write('music_request',[0x1d]);until(lambda:read('music_track')==0x1d)
            write('music_resume',[0]);write('link_slot',[read('selection')]);write('link_events',[2,0])
            until(lambda:read('swords')&1 and read('music_track')==5);write('link_events',[0,0])
            report['shared_sword_updates_field_music']=True
            write('swords',[0]);write('music_request',[0x1d]);until(lambda:read('music_track')==0x1d)
            write('music_resume',[0]);write('music_request',[0x10]);until(lambda:read('music_track')==0x10)
            write('link_events',[2,0]);frames(4)
            assert read('music_track')==0x10 and read('music_resume')==5,'Shared sword interrupted personal reward cue'
            until(lambda:read('music_track')==5 and not read('music_resume'));write('link_events',[0,0])
            report['shared_sword_defers_until_personal_cue_ends']=True
            def die():
                write('actors',[0],3);frames(2);assert read('opening_phase')==8
                until(lambda:read('music_track')==255)
                frames(112);assert read('opening_graphic')==101
                effect=next(e for e in json.loads((src/'sfx.json').read_text()) if e['name']=='HURT')
                channel=effect['channel'];offset=effect['offset']
                packed=(src/'SFX.DAT').read_bytes();write('sfx_ready',[0])
                write('sfx_buffer',list(packed[offset:offset+16]),8)
                write('sfx_position',list((offset+16).to_bytes(2,'little')),channel*2)
                write('sfx_left',[effect['frames']],channel)
                before=read('sfx_frames',2);frames(4)
                assert read('sfx_frames',2)>before and read('music_track')==255,'Muted music froze sound effects'
                until(lambda:read('screen')==5 and read('live_enabled') and read('music_track')==3)
                frames(40);assert read('screen')==5 and not read('actors',6)>>24&255
            die();api.screenshot(out/'game-over.bmp')
            assert read('swords')&1 and read('shields')&1
            updates=read('live_updates',2);press(256)
            until(lambda:read('screen')==4 and read('opening_phase')==3 and read('live_updates',2)!=updates)
            assert not read('opening_room') and api.memory('SRAM',sym['actors']+3,1)==b'\x06'
            report['death_game_over_and_continue']=True
            if not read('exploration'):press(10)
            press(520);until(lambda:read('interior')==240 and not read('scroll_state'))
            die();press(256);until(lambda:read('screen')==4 and read('interior')==240 and not read('scroll_state'))
            starts=[int(x) for x in re.search(r'dungeon_starts\[\].*?\{([^}]+)',(src/'dungeons.h').read_text())[1].split(',')]
            assert read('world_room')==starts[0] and api.memory('SRAM',sym['actors']+3,1)==b'\x06'
            report['dungeon_entrance_checkpoint']=True
            die();press(32);press(8);until(lambda:read('screen')==1 and read('music_track')==0x11)
            assert read('swords')&1 and read('shields')&1
            guard=api.memory('SRAM',start,end-start);untouched=next((i for i,v in enumerate(guard) if v!=165),len(guard))
            assert untouched>=64,('Story stack guard',untouched)
            report.update(passed=True,quit_to_file_select=True,effects_continue_while_music_muted=True,stack_guard_untouched_bytes=untouched,missed_frames=0,music_underruns=0)
            api.command('QUIT')
    except Exception as e:report['error']=repr(e);raise
    finally:
        (out/'results.json').write_text(json.dumps(report,indent=2));print(json.dumps(report),flush=True)
        if api:api.close()
        if proc and proc.poll() is None:proc.terminate();proc.wait()

if __name__=='__main__':main()
