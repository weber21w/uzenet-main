"""Exercise local co-op, independent camera state and the shared monster budget."""
import json,socket,subprocess,time,struct,sys
from check_emulator import Api,ROOT,OUT

def main():
    with socket.socket() as probe:probe.bind(('127.0.0.1',0));port=probe.getsockname()[1]
    config=OUT/'config.cfg';old=config.read_bytes() if config.exists() else None
    config.write_text(f'ApiServer=1\nApiServerPort={port}\nDisplayGameOnly=1\nSystemMessages=0\nRenderPath=3\nFrameMerge=0\nFrameRateLimiter=0\nSpiRamPagesMode=3\nAudioMasterVolume=0\n')
    startup=subprocess.STARTUPINFO();startup.dwFlags|=subprocess.STARTF_USESHOWWINDOW;startup.wShowWindow=0
    proc=None;api=None;report={'passed':False}
    log=(ROOT/'build/coop-emulator.log').open('w')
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

        load();write('monster_work_limit',2)
        api.command('SET_INPUT 1 8 8');frames(3)
        assert read('player_count')==2
        api.command('SET_INPUT 1 0 1000')
        # Open room, two opposing inputs, independent camera coordinates.
        for base in (88384,92224,11840):setmem('SPIRAM',base,bytes(3840))
        setmem('SRAM',sym['active_bits'],bytes(16));write('monster_active',0)
        api.command('SET_INPUT 1 64 1000');frames(20,128)
        other=api.memory('SRAM',sym['other'],25)
        p2x,p2y=struct.unpack_from('<HH',other)
        assert p2x<144 and read('player_px',2)>144,(p2x,position())
        assert struct.unpack_from('<H',other,10)[0]!=read('s240_x',2)
        report['opposing_movement']={'p1':position(),'p2':[p2x,p2y]}
        assert not read('s240_missed'),('two player movement missed',read('s240_missed'))
        # Each player owns one projectile when two players are active.
        api.command('SET_INPUT 1 256 1000');frames(5,256)
        assert all(api.memory('SRAM',sym['shots']+i*6+5,1)[0] for i in range(2))
        report['both_players_shoot']=True
        print('shoot missed',read('s240_missed'),flush=True)
        api.command('SET_INPUT 1 0 1000');frames(70)
        print('idle missed',read('s240_missed'),flush=True)
        write('monster_paused',2);write('view_player',1);frames(3)
        api.frames(2);api.screenshot(ROOT/'build/screenshots/coop-player2.bmp')
        run('gauntlet_frame_ready');write('view_player',0);frames(3)
        print('view missed',read('s240_missed'),flush=True)
        write('monster_paused',0)
        # Enemies in two distant viewports both receive updates.
        place(80,80);setmem('SRAM',sym['other'],struct.pack('<7H11B',400,320,1000,0,0,272,232,50,40,0,0,0,0,0,0,0,0,0))
        actors=bytearray(1024)
        struct.pack_into('<6BH',actors,0,14,10,18,0,3,1,0)
        struct.pack_into('<6BH',actors,8,54,40,18,0,3,1,0)
        setmem('SPIRAM',96064,actors);setmem('SRAM',sym['active_bits'],bytes([3])+bytes(15));write('monster_active',2)
        for x,y,i in [(14,10,1),(54,40,2)]:
            for yy in (y,y+1):setmem('SPIRAM',92224+yy*64+x,bytes([i,i]))
        frames(45)
        after=api.memory('SPIRAM',96064,16)
        assert after[:2]!=actors[:2] and after[8:10]!=actors[8:10],list(after)
        assert not read('s240_missed'),('remote enemies missed',read('s240_missed'))
        report['both_viewports_active']=True
        # Fire protection belongs to the firing player, not the shared world.
        api.command('SET_INPUT 1 0 1000');frames(2,256)
        actors=bytearray(1024);occupancy=bytearray(3840)
        for i,(x,y,hp) in enumerate([(12,10,3),(52,40,1)]):
            struct.pack_into('<6BH',actors,i*8,x,y,18,0,hp,1,read('monster_tick',2))
            for yy in (y,y+1):occupancy[yy*64+x:yy*64+x+2]=bytes([i+1,i+1])
        setmem('SPIRAM',96064,actors);setmem('SPIRAM',92224,occupancy)
        setmem('SRAM',sym['active_bits'],bytes([3])+bytes(15));write('monster_active',2)
        write('player_health',1000,2);setmem('SRAM',sym['other']+4,struct.pack('<H',700))
        api.command('SET_INPUT 1 0 1000');frames(12,256)
        assert read('player_health',2)==1000,read('player_health',2)
        assert int.from_bytes(api.memory('SRAM',sym['other']+4,2),'little')==691
        report['independent_fire_protection']=True
        # 96 actors distributed across the union of two separated cameras.
        actors=bytearray(1024);occupancy=bytearray(3840);positions=[]
        for base_x,base_y in [(0,0),(32,32)]:
            for yy in range(base_y,base_y+16,2):
                for xx in range(base_x,base_x+16,2):
                    if (abs(xx*8-80)<24 and abs(yy*8-80)<24) or (abs(xx*8-400)<24 and abs(yy*8-320)<24):continue
                    positions.append((xx,yy))
                    if len(positions)%48==0:break
                if len(positions)%48==0:break
        assert len(positions)==96,len(positions)
        for i,(x,y) in enumerate(positions):
            struct.pack_into('<6BH',actors,i*8,x,y,18,0,3,1,read('monster_tick',2))
            for yy in (y,y+1):occupancy[yy*64+x:yy*64+x+2]=bytes([i+1,i+1])
        setmem('SPIRAM',96064,actors);setmem('SPIRAM',92224,occupancy)
        setmem('SRAM',sym['active_bits'],bytes([255])*12+bytes(4));write('monster_active',96);write('monster_delay_peak',0,2)
        frames(180)
        assert not read('s240_missed'),('96 actor timing',read('s240_missed'))
        report['crowd']={'actors':96,'updates':180,'delay_peak_frames':read('monster_delay_peak',2),'missed_video_frames':read('s240_missed')}

        report['passed']=True
    except Exception as exc:report['error']=repr(exc);raise
    finally:
        (OUT/'coop-checks.json').write_text(json.dumps(report,indent=2)+'\n')
        if api:api.close()
        if proc is not None:
            if proc.poll() is None:proc.terminate()
            proc.wait()
        log.close()
        if old is None:config.unlink(missing_ok=True)
        else:config.write_bytes(old)
    print(json.dumps(report,indent=2))
if __name__=='__main__':main()

