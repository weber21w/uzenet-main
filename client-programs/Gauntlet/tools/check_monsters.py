"""Measure real AVR monster updates and verify mutable-map consistency."""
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
    if '--player' in sys.argv:
        from check_player import main as check_player
        return check_player()
    player_test=False
    prefix='player' if player_test else 'monsters'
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
        initial=(OUT/'LEVEL1.DAT').read_bytes();colors=meta['palette_dac']
        tiles=initial[32:4128];base=initial[offsets['LEVEL_BASE_MAP']:offsets['LEVEL_BASE_MAP']+3840]
        base_pal=initial[offsets['LEVEL_BASE_ATTR']:offsets['LEVEL_BASE_ATTR']+3840]
        blocked=initial[offsets['LEVEL_BLOCKED']:offsets['LEVEL_BLOCKED']+3840]
        codec=json.loads((ROOT/'tools/codec.json').read_text())['s240_bg_encode']
        pictures=[];animation=[]
        def picture(label,check_world=True):
            step(2)
            # Freeze simulation for presentation checks; profiling above/below
            # measures live updates. Breakpoint resumes can clear CUzeBox's
            # partial frame buffer, so allow complete frames before capture.
            paused=read('monster_paused');write('monster_paused',2)
            step(4)
            live=api.memory('SPIRAM',0,len(initial))
            assert live[offsets['LEVEL_BLOCKED']:offsets['LEVEL_OCCUPANCY']]==blocked,'Collision data changed'
            expected_base=bytearray(base);expected_pal=bytearray(base_pal)
            if player_test:
                for i in range(128):
                    x,y,kind,*_=struct.unpack_from('<6BH',initial,offsets['LEVEL_ACTORS']+i*8)
                    alive=live[offsets['LEVEL_ACTORS']+i*8+2]
                    if kind>=28 and alive<28:
                        for n in range(4):expected_base[(y+n//2)*64+x+n%2]=expected_pal[(y+n//2)*64+x+n%2]=0
            assert live[offsets['LEVEL_BASE_MAP']:offsets['LEVEL_BASE_MAP']+3840]==expected_base
            assert live[offsets['LEVEL_BASE_ATTR']:offsets['LEVEL_BASE_ATTR']+3840]==expected_pal
            refs=live[4128:7968];pal=live[7968:11808]
            occ=bytearray(3840);want_refs=bytearray(expected_base);want_pal=bytearray(expected_pal);active=0
            for i in range(128):
                x,y,kind,direction,hp,flags,due=struct.unpack_from('<6BH',live,offsets['LEVEL_ACTORS']+i*8)
                if not kind:continue
                active+=1;assert x<=62 and y<=58
                for n in range(4):
                    cell=(y+n//2)*64+x+n%2
                    assert not blocked[cell],('actor in wall',i,x,y)
                    assert not occ[cell],('actors overlap',i,x,y)
                    occ[cell]=i+1
                    if kind<28 and flags&1:
                        want_refs[cell]=(128 if kind==18 else 160)+direction*4+n;want_pal[cell]=0
            if player_test:
                px,py=read('player_x'),read('player_y')
                for n in range(4):
                    cell=(py+n//2)*64+px+n%2
                    assert not blocked[cell] and not occ[cell],('player collision',px,py)
                    occ[cell]=129;want_refs[cell]=244+n
                    want_pal[cell]=0 if read('player_invulnerable') or not read('player_health',2) else 1
            assert active==read('monster_active')
            assert live[offsets['LEVEL_OCCUPANCY']:offsets['LEVEL_OCCUPANCY']+3840]==occ,'Occupancy does not match object records'
            x0,y0=read('s240_x',2),read('s240_y',2)
            if not player_test:
                want_refs[((y0+88)//8)*64+(x0+112)//8]=248
                want_pal[((y0+88)//8)*64+(x0+112)//8]=0
            if check_world:
                assert refs==want_refs,('stale or missing actor tiles',sum(a!=b for a,b in zip(refs,want_refs)))
                assert pal==want_pal,'Palette restoration mismatch'
                for y in range(480):
                    for x in range(128):
                        cell=(y//8)*64+x//2;v=tiles[refs[cell]*16+(y&7)*2+x%2]
                        assert live[16384+y*134+x]==codec[v],('panorama mismatch',x,y)
            path=CAPTURES/f'{prefix}-{label}.bmp';api.screenshot(path)
            raw=Image.open(path).convert('RGB');image=Image.new('RGB',(240,192));bad=0
            for y in range(192):
                for x in range(240):
                    xx,yy=x+x0,y+y0;cell=(yy//8)*64+xx//8
                    v=tiles[refs[cell]*16+(yy&7)*2+(xx&7)//4]
                    c=colors[pal[cell]*4+((v>>(6-2*(xx&3)))&3)]
                    expected=((c&7)*255//7,((c>>3)&7)*255//7,(c>>6)*85)
                    actual=raw.getpixel((8+int(((x+.5)*6-2)*624/1440),37+y))
                    bad+=actual!=expected;image.putpixel((x,y),actual)
            image.save(path.with_suffix('.png'));animation.append(image)
            assert not bad,('visible stale pixels',label,bad,stats())
            write('monster_paused',paused)
            pictures.append(label);print(label,stats(),flush=True)
        def profile(count):
            rows=[]
            for _ in range(count):
                begin=run('gauntlet_update_begin');logic=run('gauntlet_monsters_begin')
                end=run('gauntlet_monsters_end');done=run('gauntlet_frame_ready')
                rows.append(dict(total_cycles=done-begin,monster_cycles=end-logic,tiles=read('monster_tiles',2),work=read('monster_work')))
            return dict(frames=count,max_total_cycles=max(r['total_cycles'] for r in rows),
                        max_monster_cycles=max(r['monster_cycles'] for r in rows),
                        mean_total_cycles=round(sum(r['total_cycles'] for r in rows)/count),
                        max_tiles=max(r['tiles'] for r in rows),max_work=max(r['work'] for r in rows))
        api.command('LOAD_ROM WAIT '+(OUT/'GAUNT128.UZE').as_posix())
        run('gauntlet_level_loaded');write('player_enabled',int(player_test))
        if player_test:write('monster_work_limit',0)
        run('gauntlet_frame_ready')
        # Guard the unused SRAM above static data; exclude the active stack.
        guard_start=symbols['__bss_end']&65535
        guard_end=min(4352,api.command('READ_REGS')['sp']-64)
        for a in range(guard_start,guard_end,64):
            api.command(f'WRITE_MEM SRAM {a&4095} '+' '.join(['165']*min(64,guard_end-a)))
        if player_test:
            def pos():return read('player_x'),read('player_y')
            def navigate(goal):
                occupied=api.memory('SPIRAM',offsets['LEVEL_OCCUPANCY'],3840)
                def clear(x,y):
                    return 0<=x<=62 and 0<=y<=58 and all(not blocked[(y+j)*64+x+i] and occupied[(y+j)*64+x+i] in (0,129) for j in (0,1) for i in (0,1))
                start=pos();queue=deque([start]);paths={start:[]}
                while queue:
                    p=queue.popleft()
                    if goal(*p):break
                    for dx,dy,mask in [(1,0,128),(-1,0,64),(0,1,32),(0,-1,16)]:
                        q=p[0]+dx,p[1]+dy
                        if q not in paths and clear(*q):paths[q]=paths[p]+[(q,mask)];queue.append(q)
                else:raise AssertionError('No path to test target')
                for q,mask in paths[p]:
                    step(8);step(3,mask);step(3)
                    assert pos()==q,('movement',q,pos())
            # Profile actual movement before introducing a crowd that may block
            # the player. Then reset for deterministic collision/combat checks.
            write('monster_work_limit',2)
            api.command('SET_INPUT 0 352 80') # left + down + A
            report['moving_profile']=profile(48)
            assert read('player_moves',2)>2 and read('player_attacks',2)>0
            assert not read('s240_missed'),stats()
            report['moving_actions']={k:read('player_'+k,2) for k in ['moves','attacks','hits']}
            picture('moving')
            api.command('LOAD_ROM WAIT '+(OUT/'GAUNT128.UZE').as_posix());run('gauntlet_level_loaded')
            write('monster_work_limit',0);run('gauntlet_frame_ready')
            for a in range(guard_start,guard_end,64):
                api.command(f'WRITE_MEM SRAM {a&4095} '+' '.join(['165']*min(64,guard_end-a)))
            picture('start')
            start=pos();step(160,64);step(8)
            edge=pos();assert edge!=start
            step(40,64);assert pos()==edge,'Player crossed a wall'
            picture('wall')
            # Approach a real captured ghost using controls; no actor injection.
            actors=api.memory('SPIRAM',offsets['LEVEL_ACTORS'],1024)
            gx,gy,kind,_,hp,*_=struct.unpack_from('<6BH',actors,0)
            navigate(lambda x,y:x==gx-2 and y==gy)
            step(3,128);step(8);assert pos()==(gx-2,gy)
            write('monster_work_limit',2);step(35)
            assert read('player_health',2)<9999,'Contact did not damage player'
            write('player_health',10,2);step(70)
            assert read('player_health',2)==0,'Death not reached'
            dead=pos();step(20,64);assert pos()==dead,'Dead player moved'
            step(3,8);step(3);assert read('player_health',2)>0,'Start did not revive player'
            write('monster_work_limit',0)
            step(3,128);step(8);step(12*(hp+2),256);step(8)
            assert not api.memory('SPIRAM',offsets['LEVEL_ACTORS']+2,1)[0],'Melee did not kill ghost'
            assert read('player_kills',2)>0
            picture('combat')
            report['combat']={k:read('player_'+k,2) for k in ['health','moves','attacks','kills','hits']}
            # Locked passages need the future key/door system. Reload with a
            # test-only spawn beside a real generator; retain all original data.
            api.command('LOAD_ROM WAIT '+(OUT/'GAUNT128.UZE').as_posix());run('gauntlet_level_loaded')
            write('monster_work_limit',0)
            actors=initial[offsets['LEVEL_ACTORS']:offsets['LEVEL_ACTORS']+1024]
            occupied=initial[offsets['LEVEL_OCCUPANCY']:offsets['LEVEL_OCCUPANCY']+3840]
            candidates=[]
            for i in range(128):
                gx,gy,kind,_,hp,*_=struct.unpack_from('<6BH',actors,i*8)
                if kind>=28:
                    for px,py,mask in [(gx-2,gy,128),(gx+2,gy,64),(gx,gy-2,32),(gx,gy+2,16)]:
                        if 0<=px<=62 and 0<=py<=58 and all(not blocked[(py+j)*64+px+k] and not occupied[(py+j)*64+px+k] for j in (0,1) for k in (0,1)):
                            candidates.append((i,gx,gy,hp,px,py,mask))
            assert candidates,'No generator spawn fixture'
            i,gx,gy,hp,px,py,mask=candidates[0]
            write('player_x',px);write('player_y',py);run('gauntlet_frame_ready')
            # Reinstall stack guard after reset.
            for a in range(guard_start,guard_end,64):
                api.command(f'WRITE_MEM SRAM {a&4095} '+' '.join(['165']*min(64,guard_end-a)))
            step(3,mask);step(8);step(12*(hp+2),256);step(8)
            assert not api.memory('SPIRAM',offsets['LEVEL_ACTORS']+i*8+2,1)[0],'Generator survived melee'
            navigate(lambda x,y:x==gx and y==gy);picture('generator-destroyed')
            write('monster_work_limit',2);step(3,4);step(150)
            api.command('SET_INPUT 0 416 100')
            report['play_profile']=profile(80);picture('crowd')
            assert read('s240_missed')==0 and read('s240_error')==0,stats()
            guard=api.memory('SRAM',guard_start,guard_end-guard_start)
            untouched=next((i for i,b in enumerate(guard) if b!=165),len(guard));assert untouched>=64
            report.update(passed=True,stats=stats(),player={k:read('player_'+k,2) for k in ['health','moves','attacks','kills','hits']},stack_guard_untouched=untouched,pixels_verified=len(pictures)*240*192)
            print(json.dumps(report,indent=2),flush=True)
            return
        normal_profile=profile(80);report['normal_profile']=normal_profile
        print('normal profile',normal_profile,stats(),flush=True)
        picture('initial');picture('moving')
        assert read('monster_moves',2)>0
        # Pan to the first skull generator and let it run through several cycles.
        write('s240_x',192,2);write('s240_y',32,2);step(160)
        picture('generator');assert read('monster_spawns',2)>0,'Generators did not create monsters'
        # Exercise controls and make sure pause freezes logical time.
        step(2,mask=1);tick=read('monster_tick',2);step(12)
        assert read('monster_tick',2)==tick and read('monster_paused')
        step(2,mask=1);assert not read('monster_paused')
        # A sustained crowded viewport, including actors outside the viewport.
        write('s240_x',0,2);write('s240_y',0,2);step(n=3,mask=4)
        assert read('monster_stress'),stats()
        for i in range(4):step(90);picture(f'stress-{i}')
        stress_profile=profile(120);picture('stress-final')
        assert read('monster_peak')>=40,'Crowding fixture did not generate enough actors'
        # Put the lure on a real enemy to explicitly exercise contact deletion.
        actors=api.memory('SPIRAM',offsets['LEVEL_ACTORS'],1024)
        before=read('monster_contacts',2)
        for i in range(128):
            x,y,kind,*_=struct.unpack_from('<6BH',actors,i*8)
            if kind in (18,19) and 14<=x<=48 and 11<=y<=47:
                write('s240_x',x*8-112,2);write('s240_y',y*8-88,2);break
        else:raise AssertionError('No enemy in reachable lure range')
        step(80);picture('contact')
        assert read('monster_contacts',2)>before,'Targeted contact removal failed'
        assert read('monster_contacts',2)>0,'Contact removal not exercised'
        api.command('SET_INPUT 0 416 80') # diagonal camera movement + pulse sound
        camera_profile=profile(40);picture('camera')
        assert read('s240_missed')==0 and read('s240_error')==0,stats()
        guard=api.memory('SRAM',guard_start,guard_end-guard_start)
        untouched=next((i for i,b in enumerate(guard) if b!=165),len(guard))
        assert untouched>=64,('stack approached static data',untouched)
        animation[0].save(CAPTURES/'monsters-demo.gif',save_all=True,append_images=animation[1:],duration=450,loop=0)
        report.update(passed=True,normal_profile=normal_profile,stress_profile=stress_profile,camera_profile=camera_profile,
                      stats=stats(),world_and_occupancy_checks=len(pictures),pixels_verified=len(pictures)*240*192,
                      stack_guard_untouched=untouched,spi_bytes=len(initial),pictures=pictures)
    except Exception as exc:
        report['error']=repr(exc);raise
    finally:
        (OUT/('player-checks.json' if player_test else 'monster-checks.json')).write_text(json.dumps(report,indent=2)+'\n')
        if api:api.close()
        if proc is not None:
            if proc.poll() is None:proc.terminate()
            proc.wait()
        log.close()
        if old is None:config.unlink(missing_ok=True)
        else:config.write_bytes(old)
    print(json.dumps(report,indent=2))
if __name__=='__main__':main()
