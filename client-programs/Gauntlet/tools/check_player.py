"""Measure real AVR monster updates and verify mutable-map consistency."""
from level_pack import read_level_pack
from pathlib import Path
import json
import socket
import struct
import subprocess
import time
import sys
from collections import deque
from PIL import Image
from check_emulator import Api,ROOT,OUT,CAPTURES

def main():
    prefix='player'
    with socket.socket() as probe:
        probe.bind(('127.0.0.1',0));port=probe.getsockname()[1]
    config=OUT/'config.cfg';old=config.read_bytes() if config.exists() else None
    config.write_text(f'ApiServer=1\nApiServerPort={port}\nDisplayGameOnly=1\nSystemMessages=0\nRenderPath=3\nFrameMerge=0\nFrameRateLimiter=0\nSpiRamPagesMode=3\nAudioMasterVolume=0\n')
    startup=subprocess.STARTUPINFO();startup.dwFlags|=subprocess.STARTF_USESHOWWINDOW;startup.wShowWindow=0
    proc=None;api=None;log=(OUT/'monster-emulator.log').open('w');report={'passed':False}
    try:
        proc=subprocess.Popen([str(OUT/'cuzebox.exe'),str(OUT/'GAUNT128.UZE')],cwd=OUT,startupinfo=startup,stdout=log,stderr=log)
        end=time.monotonic()+30
        while time.monotonic()<end:
            try:api=Api(port);break
            except OSError:
                if proc.poll() is not None:raise RuntimeError(('emulator exit',proc.returncode))
                time.sleep(.2)
        if api is None:raise RuntimeError('API unavailable')
        assert Path(api.command('GET_ROM_INFO')['path']).resolve()==(OUT/'GAUNT128.UZE').resolve()
        symbols={v[2]:int(v[0],16) for line in (OUT/'Gauntlet.sym').read_text().splitlines() if len(v:=line.split())==3}
        def read(name,n=1):return int.from_bytes(api.memory('SRAM',symbols[name]&4095,n),'little')
        def write(name,value,n=1):
            api.command(f'WRITE_MEM SRAM {symbols[name]&4095} '+' '.join(map(str,value.to_bytes(n,'little'))))
        def run(label):
            api.command(f'RUN_TO {symbols[label]//2}');api.wait()
            return api.command('READ_REGS')['cycle']
        def step(n=1,mask=0):
            api.command(f'SET_INPUT 0 {mask} {n+2}');api.frames(n);run('gauntlet_frame_ready')
        def stats():
            names=['monster_active','monster_peak','monster_work','monster_paused','monster_stress','s240_missed','s240_error']
            result={k:read(k) for k in names}
            result.update({k:read(k,2) for k in ['monster_tick','monster_moves','monster_spawns','monster_contacts','monster_tiles_peak','monster_delay_peak']})
            return result
        meta=json.loads((OUT/'level1.json').read_text());offsets=meta['regions']
        def pos():return read('player_px',2),read('player_py',2)
        guard_state={}
        guard_samples=[]
        def sample_guard():
            if guard_state:
                start,end=guard_state['start'],guard_state['end']
                data=api.memory('SRAM',start,end-start)
                untouched=next((i for i,b in enumerate(data) if b!=165),len(data))
                guard_samples.append(untouched)
                assert untouched>=64,('stack guard',untouched)
        def load(level=0):
            sample_guard()
            api.command('SET_INPUT 0 0 1')
            api.command('LOAD_ROM WAIT '+(OUT/'GAUNT128.UZE').as_posix())
            if level:
                run('gauntlet_frame_ready');write('gauntlet_level_request',level)
            run('gauntlet_level_loaded');write('monster_work_limit',0)
            run('gauntlet_frame_ready')
            start=symbols['__bss_end']&65535;end=min(4352,api.command('READ_REGS')['sp']-64)
            for address in range(start,end,64):
                api.command(f'WRITE_MEM SRAM {address&4095} '+' '.join(['165']*min(64,end-address)))
            guard_state.update(start=start,end=end)
            return json.loads((OUT/f'level{level+1}.json').read_text())
        def place(x,y):
            write('player_px',x*8,2);write('player_py',y*8,2)
            write('player_x',x);write('player_y',y)
            write('s240_x',max(0,min(272,x*8-112)),2)
            write('s240_y',max(0,min(288,y*8-88)),2);step(3)
        def adjacent(meta,obj):
            blocked=api.memory('SPIRAM',offsets['LEVEL_BLOCKED'],3840)
            occupied=api.memory('SPIRAM',offsets['LEVEL_OCCUPANCY'],3840)
            x,y=obj['x'],obj['y']
            for px,py,mask in [(x-2,y,128),(x+2,y,64),(x,y-2,32),(x,y+2,16)]:
                if 0<=px<=62 and 0<=py<=58 and all(not blocked[(py+j)*64+px+i] and not occupied[(py+j)*64+px+i] for j in (0,1) for i in (0,1)):
                    return px,py,mask
            return None
        def choose(meta,kind):
            for obj in meta['objects']:
                if obj['kind'] in kind and (a:=adjacent(meta,obj)):return obj,a
            raise AssertionError(('No adjacent fixture',kind))
        def gone(obj):
            for j in (0,1):
                cell=(obj['y']+j)*64+obj['x']
                for base in (11840,offsets['LEVEL_BLOCKED'],offsets['LEVEL_BASE_MAP'],offsets['LEVEL_BASE_ATTR'],4128,7968):
                    assert api.memory('SPIRAM',base+cell,2)==bytes(2),('object not erased',obj,base)
        def profile(count,mask=0):
            api.command(f'SET_INPUT 0 {mask} {count*8+100}')
            rows=[]
            for _ in range(count):
                b=run('gauntlet_update_begin');e=run('gauntlet_frame_ready');rows.append(e-b)
            return dict(frames=count,max_cycles=max(rows),mean_cycles=round(sum(rows)/count))
        def picture(label,meta):
            paused=read('monster_paused');write('monster_paused',2);step(4);api.frames(2);time.sleep(.05)
            path=CAPTURES/f'player-{label}.bmp';api.screenshot(path)
            raw=Image.open(path).convert('RGB');out=Image.new('RGB',(240,192))
            pack=read_level_pack((OUT/f"LVL{meta['id']:03d}.DAT"));tiles=pack[32:4128]
            live=api.memory('SPIRAM',4128,7680);refs=live[:3840];pal=live[3840:]
            x0,y0=read('s240_x',2),read('s240_y',2);px,py=pos();bad=0;checked=0
            colors=meta['palette_dac'];hurt=(read('player_invulnerable') or not read('player_health',2)) and read('monster_tick',2)&4
            pose=read('player_pose');art=pack[offsets['LEVEL_PLAYER_FRAMES']+pose*64:offsets['LEVEL_PLAYER_FRAMES']+(pose+1)*64]
            missiles=[struct.unpack_from('<HHBB',api.memory('SRAM',symbols['shots']&4095,12),i*6) for i in range(2)]
            for y in range(192):
                for x in range(240):
                    actual=raw.getpixel((8+int(((x+.5)*6-2)*624/1440),37+y));out.putpixel((x,y),actual)
                    xx,yy=x+x0,y+y0;cell=yy//8*64+xx//8
                    # Fixed top row is checked for stability across fine scrolling.
                    if y<8:continue
                    b=tiles[refs[cell]*16+(yy&7)*2+(xx&7)//4]
                    c=pal[cell]*4+((b>>(6-2*(xx&3)))&3)
                    sx,sy=xx-px,yy-py
                    if 0<=sx<16 and 0<=sy<16:
                        b=art[((sy//8)*2+sx//8)*16+(sy&7)*2+(sx&7)//4]
                        sp=(b>>(6-2*(sx&3)))&3
                        if sp:c=16+(2 if hurt else sp-1)
                    for bx,by,bd,life in missiles:
                        ax,ay=xx-bx+2,yy-by+2
                        if life and 0<=ax<8 and 0<=ay<8:
                            arrow=pack[offsets['LEVEL_ARROWS']+bd*16+ay*2+ax//4]
                            sp=(arrow>>(6-2*(ax&3)))&3
                            if sp:c=15+sp
                    c=(colors+meta['player_palette_dac'])[c];want=((c&7)*255//7,((c>>3)&7)*255//7,(c>>6)*85)
                    bad+=actual!=want;checked+=1
            out.save(path.with_suffix('.png'))
            if label.startswith('fine-'):
                row=out.crop((0,0,240,8)).tobytes()
                if 'hud' in guard_state:assert row==guard_state['hud'],'HUD moved with camera'
                else:guard_state['hud']=row
            run('gauntlet_frame_ready');write('monster_paused',paused)
            assert not bad,('render mismatch',label,bad,pos(),x0,y0)
            assert not read('s240_missed'),('missed frames',label,stats())
            print('verified',label,'missed',read('s240_missed'),flush=True)
            report.setdefault('pictures',[]).append(label)
            report['pixels_verified']=report.get('pixels_verified',0)+checked
        meta=load()
        guard_start=symbols['__bss_end']&65535
        guard_end=min(4352,api.command('READ_REGS')['sp']-64)
        for a in range(guard_start,guard_end,64):
            api.command(f'WRITE_MEM SRAM {a&4095} '+' '.join(['165']*min(64,guard_end-a)))
        report['idle_profile']=profile(8)
        write('monster_work_limit',2)
        report['moving_profile']=profile(40,352)
        print(report,stats(),flush=True)
        if '--probe' in sys.argv:
            picture('probe',meta);return
        assert read('player_moves',2)>5 and read('player_shots',2)>0
        assert not read('s240_missed'),stats()
        picture('moving',meta)
        write('monster_work_limit',0)
        # Elf movement: cardinal speed is three pixels per update.
        place(*meta['player_start'])
        api.command('SET_INPUT 0 64 1000');positions=[]
        for _ in range(12):run('gauntlet_update_begin');run('gauntlet_frame_ready');positions.append(pos())
        deltas=[a[0]-b[0] for a,b in zip(positions,positions[1:])]
        assert deltas.count(3)>=8 and max(deltas)<=3,positions
        report['smooth_positions']=positions
        picture('fine',meta)
        step(200,64);wall=pos();step(30,64);assert pos()==wall,'Wall penetration'
        # Fine-aligned positions and all scroll residues, including final row.
        write('monster_paused',2)
        for fine in range(1 if '--quick' in sys.argv else 8):
            write('player_px',144+fine,2);write('player_py',80+fine,2)
            write('s240_x',24+fine,2);write('s240_y',8+fine,2);picture(f'fine-{fine}',meta)
        write('s240_x',272,2);write('s240_y',288,2);picture('world-edge',meta)
        # Original directional arrow art at sub-tile positions, over live BG.
        for direction in range(8):
            write('player_px',144,2);write('player_py',80,2)
            write('s240_x',32,2);write('s240_y',8,2)
            data=struct.pack('<HHBB',182+direction%4,96+direction%4,direction,60)+bytes(6)
            api.command(f"WRITE_MEM SRAM {symbols['shots']&4095} "+' '.join(map(str,data)))
            picture(f'arrow-{direction}',meta)
        write('monster_paused',0)
        # Reload actual map, then place beside real objects to isolate mechanics.
        meta=load();door,da=choose(meta,{13,14});key,ka=choose(meta,{0x35})
        place(*da[:2]);before=pos();step(12,da[2]);assert pos()==before and read('player_doors',2)==0
        place(*ka[:2]);report['pickup_profile']=profile(20,ka[2]);assert read('player_keys')==1;gone(key)
        step(10);assert read('player_keys')==1
        picture('key',meta)
        place(*da[:2]);step(2,da[2]);assert read('player_keys')==0
        step(160);gone(door)
        original=read_level_pack((OUT/'LVL000.DAT'));group=original[15680+door['slot']]
        members=[o for o in meta['objects'] if original[15680+o['slot']]==group]
        for obj in members:gone(obj)
        assert read('player_doors',2)==len(members)
        before=pos();step(16,da[2]);assert pos()!=before,'Opened door still blocked'
        picture('door',meta);report['doors_in_group']=len(members)
        chest,ca=choose(meta,{0x2e});place(*ca[:2]);step(20,ca[2]);gone(chest)
        assert read('player_treasure',2)==1;step(10);assert read('player_treasure',2)==1
        picture('treasure',meta)
        # Ghost contact, death/revival, projectiles, and generator destruction.
        actors=api.memory('SPIRAM',offsets['LEVEL_ACTORS'],1024)
        for slot in range(128):
            x,y,kind,d,hp,flags,due=struct.unpack_from('<6BH',actors,slot*8)
            obj={'x':x,'y':y,'kind':kind}
            if kind==18 and (a:=adjacent(meta,obj)):break
        place(*a[:2]);write('player_health',1,2);step(3,a[2]);write('monster_work_limit',2);step(65)
        assert read('player_hits',2)>0 and read('player_health',2)==0
        assert api.memory('SPIRAM',offsets['LEVEL_ACTORS']+slot*8+2,1)==b'\0'
        dead=pos();step(8,64);assert pos()==dead
        step(3,8);assert read('player_health',2)>0
        write('monster_work_limit',0)
        report['combat']=True;picture('combat',meta)
        actors=api.memory('SPIRAM',offsets['LEVEL_ACTORS'],1024)
        for slot in range(128):
            x,y,kind,d,hp,flags,due=struct.unpack_from('<6BH',actors,slot*8)
            obj={'x':x,'y':y,'kind':kind}
            if kind>=28 and (a:=adjacent(meta,obj)):break
        else:raise AssertionError('No generator approach')
        place(*a[:2]);step(3,a[2]);step(12*(hp+2),256)
        assert api.memory('SPIRAM',offsets['LEVEL_ACTORS']+slot*8+2,1)==bytes(1)
        step(17,a[2]);assert pos()!=(a[0]*8,a[1]*8),'Destroyed generator still blocked'
        picture('generator-destroyed',meta)

        # Golden treasure is a five-unit pickup, from a captured later level.
        found=False
        for f in sorted(OUT.glob('level[0-9]*.json')):
            m=json.loads(f.read_text())
            if not any(o['kind']==0x30 for o in m['objects']):continue
            meta=load(m['id'])
            try:obj,a=choose(meta,{0x30})
            except AssertionError:continue
            place(*a[:2]);step(20,a[2]);gone(obj);assert read('player_treasure',2)==5
            report['gold_level']=meta['id'];picture('gold',meta);found=True;break
        assert found
        # Long connected door run: bounded edits and exactly one key consumed.
        best=None
        for f in OUT.glob('level[0-9]*.json'):
            m=json.loads(f.read_text());pack=read_level_pack((OUT/f"LVL{m['id']:03d}.DAT"));groups=pack[15680:15808]
            for group in set(groups)-{0}:
                count=groups.count(group)
                if best is None or count>best[0]:best=(count,m['id'],group)
        count,level,group=best;meta=load(level)
        pack=read_level_pack((OUT/f'LVL{level:03d}.DAT'))
        members=[o for o in meta['objects'] if pack[15680+o['slot']]==group]
        for obj in members:
            if a:=adjacent(meta,obj):break
        else:raise AssertionError('No long-door approach')
        place(*a[:2]);write('player_keys',1)
        step(2,a[2]);report['door_profile']=profile(count+12)
        for obj in members:gone(obj)
        assert read('player_keys')==0 and read('player_doors',2)==count,(count,read('player_keys'),read('player_doors',2),pos())
        report['long_door_count']=count;picture('long-door',meta)
        # Isolate the stress scene from exits reached in the door fixture.
        meta=load();write('monster_work_limit',2);step(3,4);step(500)
        report['crowd_profile']=profile(80,416)
        assert read('monster_peak')>=60,('insufficient crowd',stats())
        picture('crowd',meta)
        assert not read('s240_missed') and not read('s240_error'),stats()
        sample_guard()
        report.update(passed=True,stats=stats(),stack_guard_untouched=min(guard_samples))
    except Exception as exc:
        report['error']=repr(exc);raise
    finally:
        (OUT/'player-checks.json').write_text(json.dumps(report,indent=2)+'\n')
        if api:api.close()
        if proc is not None:
            if proc.poll() is None:proc.terminate()
            proc.wait()
        log.close()
        if old is None:config.unlink(missing_ok=True)
        else:config.write_bytes(old)
    print(json.dumps(report,indent=2),flush=True)
if __name__=='__main__':main()
