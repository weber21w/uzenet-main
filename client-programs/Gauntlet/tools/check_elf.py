"""Check elf movement, corridor guidance, pickups, bombs and level exits."""
import json,socket,subprocess,time,struct,sys
from check_emulator import Api,ROOT,OUT

def main():
    with socket.socket() as probe:probe.bind(('127.0.0.1',0));port=probe.getsockname()[1]
    config=OUT/'config.cfg';old=config.read_bytes() if config.exists() else None
    config.write_text(f'ApiServer=1\nApiServerPort={port}\nDisplayGameOnly=1\nSystemMessages=0\nRenderPath=3\nFrameMerge=0\nFrameRateLimiter=0\nSpiRamPagesMode=3\nAudioMasterVolume=0\n')
    startup=subprocess.STARTUPINFO();startup.dwFlags|=subprocess.STARTF_USESHOWWINDOW;startup.wShowWindow=0
    proc=None;api=None;report={'passed':False}
    log=(ROOT/'build/elf-emulator.log').open('w')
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
        def setmem(region,address,data):
            for i in range(0,len(data),128):api.command(f'WRITE_MEM {region} {address+i} '+' '.join(map(str,data[i:i+128])))
        def place(px,py):
            write('player_px',px,2);write('player_py',py,2);write('player_x',px//8);write('player_y',py//8)
            write('s240_x',max(0,min(272,px-112)),2);write('s240_y',max(0,min(288,py-88)),2)
        def position():return read('player_px',2),read('player_py',2)
        def frames(n,mask=0):
            for _ in range(n):step(mask)
        def approach(obj):
            x,y=obj['x'],obj['y']
            for px,py,mask in [(x-2,y,128),(x+2,y,64),(x,y-2,32),(x,y+2,16)]:
                if 0<=px<=62 and 0<=py<=58 and all(not pack[base+(py+j)*64+px+i] for base in (off['LEVEL_BLOCKED'],off['LEVEL_OCCUPANCY']) for i in (0,1) for j in (0,1)):
                    return px*8,py*8,mask
            raise AssertionError(('no approach',obj))
        load();meta=json.loads((OUT/'level1.json').read_text());off=meta['regions'];pack=(OUT/'LVL000.DAT').read_bytes()
        # Input-driven speeds, measured against FCEUX capture_elf.lua.
        for mask,dx,dy in [(64,-3,0),(128,3,0),(16,0,-3),(32,0,3),(80,-2,-2),(144,2,-2),(96,-2,2),(160,2,2)]:
            load();place(144,80);frames(2,mask);start=position();frames(4,mask)
            assert position()==(start[0]+4*dx,start[1]+4*dy),(mask,start,position())
        report['movement_directions']=8;print('Eight movement directions passed',flush=True)
        # Actual level-one food and potion; inventory limits and health clamp.
        for kind,field,n,initial,want in [(50,'player_health',2,500,600),(52,'player_bombs',1,0,1)]:
            load();obj=next(o for o in meta['objects'] if o['kind']==kind);x,y,mask=approach(obj)
            place(x,y);write(field,initial,n);frames(3,mask)
            assert read(field,n)==want,(kind,read(field,n))
            if kind==50:assert read('SpeechEnabled')==1,'Food speech did not start'
            assert api.memory('SPIRAM',off['LEVEL_OBJECT_KIND']+obj['slot'],1)==b'\0'
            frames(8);assert read(field,n)==want
        load();obj=next(o for o in meta['objects'] if o['kind']==50);x,y,mask=approach(obj)
        place(x,y);write('player_health',9950,2);frames(3,mask);assert read('player_health',2)==9999
        load();obj=next(o for o in meta['objects'] if o['kind']==52);x,y,mask=approach(obj)
        place(x,y);write('player_bombs',10);frames(3,mask)
        assert read('player_bombs')==10 and api.memory('SPIRAM',off['LEVEL_OBJECT_KIND']+obj['slot'],1)==bytes([52])
        report['pickups']=['food +100','health cap','potion','potion capacity'];print('Food and potion pickups passed',flush=True)
        # Corridor fixtures isolate the 16px gap from enemy AI. Test both signs
        # on both axes with actual input and unchanged 16x16 collision bounds.
        for vertical in (False,True):
            for sign in (-1,1):
                for error in (-6,6):
                    load();blocked=bytearray(3840)
                    # Two solid rectangles separated by exactly 16px.
                    for yy in range(60):
                        for xx in range(64):
                            forward,cross=(yy,xx) if vertical else (xx,yy)
                            if forward in (20,21) and cross not in (20,21):blocked[yy*64+xx]=1
                    setmem('SPIRAM',off['LEVEL_BLOCKED'],blocked);setmem('SPIRAM',off['LEVEL_OCCUPANCY'],bytes(3840));setmem('SPIRAM',11840,bytes(3840))
                    front=144 if sign>0 else 176;cross=160+error
                    place(cross,front) if vertical else place(front,cross)
                    mask=(32 if sign>0 else 16) if vertical else (128 if sign>0 else 64)
                    frames(18,mask);px,py=position();forward,cross=(py,px) if vertical else (px,py)
                    assert cross==160 and (forward>176 if sign>0 else forward<144),(vertical,sign,error,position())
                    assert not read('s240_missed')
        report['guided_gap_cases']=8;print('Eight corridor approaches passed',flush=True)
        # Potion use: a press consumes one, holding does not repeat, and only
        # supported enemies inside the activation viewport are removed.
        load();write('monster_work_limit',2);write('player_bombs',2)
        actors=bytearray(api.memory('SPIRAM',off['LEVEL_ACTORS'],1024))
        for i in range(128):struct.pack_into('<H',actors,i*8+6,30000)
        setmem('SPIRAM',off['LEVEL_ACTORS'],actors)
        bx,by=read('s240_x',2),read('s240_y',2)
        targets=[];changed={}
        potion=json.loads((ROOT/'build/characters/export.json').read_text())[3]['combat']['potion']
        for i in range(128):
            x,y,kind,d,hp,flags,due=struct.unpack_from('<6BH',actors,i*8)
            if kind in (18,19,28,29,30,31,32,33) and x*8<bx+240 and x*8+16>bx and y*8<by+192 and y*8+16>by+8:
                effect=potion[(0 if kind==18 else 1) if kind<28 else kind-26]
                changed[i]=effect
                if not effect:targets.append(i)
        assert targets
        until(1,lambda:read('player_bombs')==1)
        assert read('game_sfx')==0x15
        frames(48,1);assert read('bomb_cursor')==128 and read('player_bombs')==1
        after=api.memory('SPIRAM',off['LEVEL_ACTORS'],1024)
        for i in range(128):
            assert after[i*8+2]==changed.get(i,actors[i*8+2]),('blast target',i)
            if i in targets:
                x,y=actors[i*8:i*8+2]
                for row in (0,1):assert api.memory('SPIRAM',off['LEVEL_OCCUPANCY']+(y+row)*64+x,2)==bytes(2)
        assert read('player_kills',2)==len(targets)
        frames(3);until(512,lambda:read('player_bombs')==0);frames(48,512)
        frames(3);frames(4,1);assert read('player_bombs')==0
        assert not read('s240_missed') and not read('monster_paused')
        report['bomb_use']={'killed':len(targets),'hold_consumes_once':True,'offscreen_preserved':True,'class_generator_effects':True,'empty_inventory_safe':True}
        print('Bomb use and bounded blast passed',flush=True)
        # Ordinary exit keeps resources and initializes the next level.
        load();obj=next(o for o in meta['objects'] if o['kind']==16);x,y,mask=approach(obj)
        place(x,y);write('player_health',777,2);write('player_keys',3);write('player_bombs',2);write('player_treasure',19,2)
        until(mask,lambda:read('player_transition')>0)
        assert read('game_sfx')==0x22 and read('player_transition'),'Exit whirl and tonal effect did not start'
        poses=set()
        for _ in range(20):step();poses.add(read('player_pose'));assert read('gauntlet_level')==0
        assert len(poses)>=4 and read('gauntlet_level_request')==255,poses
        report['exit_spin_poses']=len(poses)
        run('gauntlet_route_ready');api.command('SET_INPUT 0 0 5');api.frames(5);api.screenshot(OUT/'route-normal.png');api.command('SET_INPUT 0 256 5')
        run('gauntlet_level_loaded');run('gauntlet_frame_ready')
        assert read('gauntlet_level')==1 and read('gauntlet_ready')==1
        assert (read('player_health',2),read('player_keys'),read('player_bombs'),read('player_treasure',2))==(777,3,2,19)
        assert (read('player_px',2),read('player_py',2))==tuple(v*8 for v in json.loads((OUT/'level2.json').read_text())['player_start'])
        report['normal_exit']=True
        # Real hidden wall: shooting reveals exit to level 5, then walking enters.
        load();obj=next(o for o in meta['objects'] if o['kind']==4);x,y,mask=approach(obj);place(x,y);frames(3,mask)
        frames(30,256)
        assert api.memory('SPIRAM',off['LEVEL_OBJECT_KIND']+obj['slot'],1)==bytes([17])
        assert api.memory('SPIRAM',off['LEVEL_OBJECT_STATE']+obj['slot'],1)==bytes([132])
        art=pack[off['LEVEL_OBJECT_ART']+17*5:off['LEVEL_OBJECT_ART']+18*5]
        for row in (0,1):assert api.memory('SPIRAM',4128+(obj['y']+row)*64+obj['x'],2)==art[row*2:row*2+2]
        until(mask,lambda:read('player_transition')>0)
        assert read('game_sfx')==0x22 and read('player_transition'),'Secret exit whirl and tonal effect did not start'
        run('gauntlet_route_ready');api.command('SET_INPUT 0 0 5');api.frames(5);api.screenshot(OUT/'route-secret.png');api.command('SET_INPUT 0 256 5')
        run('gauntlet_level_loaded');run('gauntlet_frame_ready')
        assert read('gauntlet_level')==4 and read('gauntlet_ready')
        report['secret_exit_destination']=5
        assert not read('s240_missed') and not read('s240_error')
        report.update(passed=True,missed_frames=read('s240_missed'))
    except Exception as exc:report['error']=repr(exc);raise
    finally:
        (OUT/'elf-checks.json').write_text(json.dumps(report,indent=2)+'\n')
        if api:api.close()
        if proc is not None:
            if proc.poll() is None:proc.terminate()
            proc.wait()
        log.close()
        if old is None:config.unlink(missing_ok=True)
        else:config.write_bytes(old)
    print(json.dumps(report,indent=2))
if __name__=='__main__':main()
