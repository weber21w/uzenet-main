"""Check actual AVR mixer states against extracted NES audio, including looping.

Uses the debugger only for fixture placement/inspection; all firing, pickup,
pause and sound playback run through the real game loop.
"""
import json,socket,subprocess,time,struct,sys
from check_emulator import Api,ROOT,OUT

def main():
    with socket.socket() as probe:probe.bind(('127.0.0.1',0));port=probe.getsockname()[1]
    config=OUT/'config.cfg';old=config.read_bytes() if config.exists() else None
    config.write_text(f'ApiServer=1\nApiServerPort={port}\nDisplayGameOnly=1\nSystemMessages=0\nRenderPath=3\nFrameMerge=0\nFrameRateLimiter=0\nSpiRamPagesMode=3\nAudioMasterVolume=0\n')
    startup=subprocess.STARTUPINFO();startup.dwFlags|=subprocess.STARTF_USESHOWWINDOW;startup.wShowWindow=0
    proc=None;api=None;report={'passed':False}
    log=(ROOT/'build/av-emulator.log').open('w')
    try:
        proc=subprocess.Popen([str(OUT/'cuzebox.exe'),str(OUT/'GAUNT128.UZE')],cwd=OUT,startupinfo=startup,stdout=log,stderr=log)
        end=time.monotonic()+30
        while time.monotonic()<end:
            try:api=Api(port);break
            except OSError:time.sleep(.2)
        assert api is not None
        sym={v[2]:int(v[0],16)&4095 if v[1].lower() in ('b','d') else int(v[0],16) for line in (OUT/'Gauntlet.sym').read_text().splitlines() if len(v:=line.split())==3}
        def read(name,n=1):return int.from_bytes(api.memory('SRAM',sym[name],n),'little')
        def write(name,value,n=1):api.command(f'WRITE_MEM SRAM {sym[name]} '+' '.join(map(str,value.to_bytes(n,'little'))))
        def run(label):api.command(f'RUN_TO {sym[label]//2}');api.wait()
        def step(mask=0):
            api.command(f'SET_INPUT 0 {mask} 20');run('gauntlet_update_begin');run('gauntlet_frame_ready')
        def until(mask,predicate):
            # Controller latching can trail the debugger boundary by one frame.
            for _ in range(4):
                step(mask)
                if predicate():return
            raise AssertionError(('Input did not take effect',mask))
        def load():
            api.command('SET_INPUT 0 0 1');api.command('LOAD_ROM WAIT '+(OUT/'GAUNT128.UZE').as_posix())
            run('gauntlet_level_loaded');write('monster_work_limit',0);run('gauntlet_frame_ready')
        fields=[['ApuPulse1Amp','ApuPulse1DutyLimit','ApuPulse1StepLo','ApuPulse1StepHi'],
                ['ApuPulse2Amp','ApuPulse2DutyLimit','ApuPulse2StepLo','ApuPulse2StepHi'],
                ['ApuTriAmp',None,'ApuTriStepLo','ApuTriStepHi'],
                ['ApuNoiseAmp','ApuNoiseMode','ApuNoiseReload8',None]]
        lo=min(sym[n] for row in fields for n in row if n);hi=max(sym[n] for row in fields for n in row if n)+1
        def channels():
            data=api.memory('SRAM',lo,hi-lo)
            return [bytes(data[sym[n]-lo] if n else 0 for n in row) for row in fields]
        reference=(ROOT/'build/music-reference.bin').read_bytes();frames=len(reference)//16
        def music_check(ignore=-1):
            frame=read('game_music_frames',2);expected=reference[((frame-1)%frames)*16:((frame-1)%frames+1)*16]
            actual=channels()
            for c in range(4):
                if c==ignore:continue
                want=bytearray(expected[c*4:c*4+4])
                if c==3:want[1]=bool(want[1]);want[2]=max(1,want[2])
                assert actual[c]==want,('music',frame,c,actual[c].hex(),want.hex())
        load();pack=(OUT/'LVL000.DAT').read_bytes();music=(OUT/'MUSIC.DAT').read_bytes()
        assert api.memory('SPIRAM',len(pack),len(music))==music
        for _ in range(120):music_check();step()
        print('Verified 120 music frames against NES extraction',flush=True)
        api.command('SET_INPUT 0 0 5000')
        duration=15 if '--quick' in sys.argv else frames+15
        for n in range(0,duration,300):api.frames(min(300,duration-n))
        run('gauntlet_frame_ready');music_check()
        print('Verified music loop',flush=True)
        if '--quick' not in sys.argv:assert read('game_music_frames',2)>frames
        report['music_loop_frames']=frames;report['music_spi_bytes']=len(music);report['music_samples_checked']=121
        until(8,lambda:read('monster_paused'))
        assert not any(c[0] for c in channels()),channels()
        before=read('game_music_frames',2)
        step();assert read('game_music_frames',2)==before
        step();until(8,lambda:not read('monster_paused'));music_check()
        report['pause_resume']=True
        # Fire in every direction in the clear starting room. A projectile
        # must travel well beyond the old melee probe's reach.
        directions=[(0,1,32),(1,1,160),(1,0,128),(1,-1,144),(0,-1,16),(-1,-1,80),(-1,0,64),(-1,1,96)]
        poses=set();shotref=(ROOT/'build/sfx-18-reference.bin').read_bytes()
        for d,(dx,dy,mask) in enumerate(directions):
            load();until(mask,lambda:read('player_moves',2)>0 and read('player_direction')==d)
            step();step();px,py=read('player_px',2),read('player_py',2)
            until(256,lambda:read('player_shots',2)>0)
            assert read('player_shots',2)==1 and read('game_sfx')==0x18
            assert read('player_pose')==((read('player_moves',2)//8)&1)*8+d;poses.add(read('player_pose'))
            assert channels()[0]==shotref[:4];music_check(ignore=0)
            bx,by,bd,life=struct.unpack('<HHBB',api.memory('SRAM',sym['shots'],6))
            assert (bx,by,bd,life)==(px+6+dx*2,py+6+dy*2,d,63)
            for f in range(1,8):
                step();assert channels()[0]==shotref[f*16:f*16+4]
            bx,by,bd,life=struct.unpack('<HHBB',api.memory('SRAM',sym['shots'],6))
            assert life and (bx,by)==(px+6+dx*16,py+6+dy*16)
            for _ in range(4):step()
            assert not read('game_sfx');music_check()
        report['shooting_directions']=8;report['firing_poses']=sorted(poses)
        print('Verified eight firing directions and shooting SFX',flush=True)
        # Moving alternates original poses; stopping freezes the walk cycle.
        load();until(64,lambda:read('player_direction')==6);walk=set()
        for _ in range(20):step(64);walk.add(read('player_pose'))
        assert walk=={6,14},walk
        step();step();pose=read('player_pose');step();step();assert read('player_pose')==pose
        report['walking_poses']=sorted(walk)
        meta=json.loads((OUT/'level1.json').read_text());offsets=meta['regions']
        def approach(x,y):
            for px,py,mask in [(x-2,y,128),(x+2,y,64),(x,y-2,32),(x,y+2,16)]:
                if 0<=px<=62 and 0<=py<=58 and all(not pack[base+(py+j)*64+px+i] for base in (offsets['LEVEL_BLOCKED'],offsets['LEVEL_OCCUPANCY']) for i in (0,1) for j in (0,1)):
                    return px,py,mask
            return None
        def place(a):
            px,py,_=a
            write('player_px',px*8,2);write('player_py',py*8,2);write('player_x',px);write('player_y',py)
            write('s240_x',max(0,min(272,px*8-112)),2);write('s240_y',max(0,min(288,py*8-88)),2)
        def effect_check(sound):
            data=(ROOT/f'build/sfx-{sound:02x}-reference.bin').read_bytes();channel=3 if sound in (27,28) else 0
            assert read('game_sfx')==sound,('missing effect',sound,read('game_sfx'))
            for f in range(len(data)//16):
                want=bytearray(data[f*16+channel*4:f*16+channel*4+4])
                if channel==3:want[1]=bool(want[1]);want[2]=max(1,want[2])
                assert channels()[channel]==want,('effect',sound,f,channels()[channel].hex(),want.hex())
                music_check(ignore=channel);step()
            assert not read('game_sfx');music_check()
        for kind,sound in [(0x35,0x1a),(0x2e,0x16),(13,0x1c),(0x34,0x0f)]:
            load()
            for obj in meta['objects']:
                if obj['kind']==kind and (a:=approach(obj['x'],obj['y'])):break
            else:raise AssertionError(('No sound fixture',kind))
            place(a)
            if kind==13:write('player_keys',1)
            until(a[2],lambda:read('game_sfx')==sound);effect_check(sound)
        load();food=next(o for o in meta['objects'] if o['kind']==0x32 and approach(o['x'],o['y']))
        a=approach(food['x'],food['y']);place(a)
        until(a[2],lambda:read('SpeechEnabled')==1)
        until(8,lambda:read('monster_paused'));assert read('SpeechEnabled')==2
        address=read('SpeechPosition',2);step();assert read('SpeechPosition',2)==address
        step();until(8,lambda:not read('monster_paused'));assert read('SpeechEnabled')==1
        api.frames(60);run('gauntlet_frame_ready');assert not read('SpeechEnabled')
        load()
        for actor in meta['initial_actors']:
            if actor['kind']==18 and (a:=approach(actor['x'],actor['y'])):break
        else:raise AssertionError('No impact fixture')
        place(a);write('player_direction',{32:0,128:2,16:4,64:6}[a[2]])
        until(256,lambda:read('player_shots',2)>0)
        for _ in range(12):
            if read('game_sfx')==0x1b:break
            step()
        assert read('shot_hits',2)>0;effect_check(0x1b)
        report['effects_checked']=['shot','key','treasure','door','food pickup cue','potion','impact']
        assert not read('s240_missed') and not read('s240_error')
        report.update(passed=True,missed_frames=read('s240_missed'))
    except Exception as exc:report['error']=repr(exc);raise
    finally:
        (OUT/'av-checks.json').write_text(json.dumps(report,indent=2)+'\n')
        if api:api.close()
        if proc is not None:
            if proc.poll() is None:proc.terminate()
            proc.wait()
        log.close()
        if old is None:config.unlink(missing_ok=True)
        else:config.write_bytes(old)
    print(json.dumps(report,indent=2))
if __name__=='__main__':main()
