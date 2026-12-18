from emulator_fixture import startup_info
"""Native movement pixels and timing; controller-driven guards, evasion and jumps."""
import json,shutil,socket,subprocess,time
from pathlib import Path
import numpy as np
from PIL import Image
from emulator_api import Api
from hud_reference import overlay_health
from blood_reference import overlay_blood
ROOT=Path(__file__).resolve().parents[1];OUT=ROOT/'build/actors';RUN=OUT/'movement-test';RUN.mkdir(exist_ok=True)
sym={p[-1]:int(p[0],16) for l in (OUT/'MK.sym').read_text().splitlines() if len(p:=l.split()) in (3,4)}
meta=json.loads((OUT/'audio.json').read_text());graphics=json.loads((OUT/'assets.json').read_text())
pack=(OUT/'MK.DAT').read_bytes()
for src,dst in [(ROOT/'default/cuzebox-sfa2.exe',RUN/'cuzebox.exe'),(OUT/'MORTALK1.UZE',RUN/'MORTALK1.UZE')]:shutil.copy2(src,dst)
with socket.socket() as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
(RUN/'config.cfg').write_text(f'ApiServer=1\nApiServerPort={port}\nDisplayGameOnly=1\nSystemMessages=0\nFrameRateLimiter=0\nAudioMasterVolume=100\nSpiRamPagesMode=8\nFrameMerge=0\nRenderPath=3\n')
startup=startup_info()
api=None;proc=None;report=dict(passed=False);cases=[]
try:
    proc=subprocess.Popen([str(RUN/'cuzebox.exe'),str(RUN/'MORTALK1.UZE')],cwd=RUN,startupinfo=startup,stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
    for _ in range(125):
        try:api=Api(port,False);break
        except OSError:time.sleep(.2)
    assert api
    def read(n,size=1):return api.memory('SRAM',sym[n],size)
    def num(n,size=1):return int.from_bytes(read(n,size),'little')
    def write(n,values):api.command(f'WRITE_MEM SRAM {sym[n]&4095} '+' '.join(map(str,values)))
    def run(n):api.command('STEP_INTO');api.command(f'RUN_TO {sym[n]//2}');api.wait()
    def clear():
        for player in range(2):api.command(f'CLEAR_INPUT {player}')
    def unpack(data,w,h):
        a=np.frombuffer(data,np.uint8).reshape(h,w//2)
        return np.stack((a>>4,a&15),axis=-1).reshape(h,w)
    def frame():
        run('mk_presented')
        state=read('mk_shown',9);stage=state[0];tick=num('mk_stage_shown',2)
        out=unpack(pack[256+stage*10240:256+(stage+1)*10240],160,128).copy()
        a=graphics['stage_animations'][stage];w=a['right']-a['left']
        p=a['offset']+tick*a['frame_bytes']
        out[a['top']:a['bottom'],a['left']:a['right']]=unpack(pack[p:p+a['frame_bytes']],w,a['bottom']-a['top'])
        ids=np.frombuffer(read('mk_pose_shown',4),'<u2').tolist()
        for i,pid in enumerate(ids):
            x=state[1+i];flip=state[5+i];top=38
            if pid<len(graphics['poses']) and graphics.get('sprite_storage')!='unified-packed':w=48;h=80;p=graphics['pose_offset']+(pid*2+flip)*1920
            else:
                d=(graphics['poses']+graphics['combat_poses'])[pid];w=d['width'];h=d.get('height',84);top+=d.get('y_offset',0)
                p=d['offset']+flip*w*h//2;x+=48-w-d['x_offset'] if flip else d['x_offset']
            pixels=unpack(pack[p:p+w*h//2],w,h);lo=max(0,x);hi=min(160,x+w);yt=max(10,top);yb=min(128,top+h)
            if hi>lo and yb>yt:
                src=pixels[yt-top:yb-top,lo-x:hi-x];dst=out[yt:yb,lo:hi];dst[src!=0]=src[src!=0]
        overlay_blood(out,pack,graphics,read)
        actual=unpack(api.combat_framebuffer(sym),160,128)
        assert np.array_equal(actual[10:],out[10:]),('ending pixels',ids,np.count_nonzero(actual[10:]!=out[10:]))
        assert num('mk_audio_underflows')==0 and num('walk_missed')==0
        return ids,actual
    run('mk_front_ready');write('mk_front_state',[4]);run('mk_presented');api.fight_ready(sym);write('mk_stage',[0]);run('mk_presented');run('mk_presented')
    write('mk_auto',[0]);pixels_checked=0;cases=[];max_height=0
    guard=sym['__bss_end']&65535
    assert int.from_bytes(api.memory('IO',0x5d,2),'little')>guard+288
    api.command(f'WRITE_MEM SRAM {guard&4095} '+' '.join(['165']*256))
    def reset(fighter=1,mirror=False,near=False):
        clear()
        for n,values in [('mk_round_state',[0]),('mk_action',[0,0]),('mk_blood_age',[0,0]),('mk_skill_step',[0,0]),('mk_skill_tick',[0,0]),('mk_strike_kind',[0,0]),('mk_damage',[0]*4),('mk_hits',[0]*4),('mk_blocks',[0]*4),('mk_stance',[0,0]),('mk_guard_stun',[0,0]),('mk_jump_height',[0,0]),('mk_movement_step',[0,0]),('mk_movement_tick',[0,0]),('mk_movement_done',[0,0])]:write(n,values)
        write('mk_fighter',[fighter,fighter]);write('mk_x',([72,44] if mirror else [44,72]) if near else ([112,0] if mirror else [0,112]))
        for _ in range(3):frame()
    def frames(n):
        global pixels_checked
        for _ in range(n):frame();pixels_checked+=118*160
    for fighter in range(7):
        for mirror in range(2):
            for action,key in enumerate((32,1024,1056,16)):
                reset(fighter,mirror);api.command(f'SET_INPUT 0 {key} 240')
                expected=[p for p,t,h in graphics['movement_sequences'][fighter][action] for _ in range(t)]
                for _ in range(5):
                    ids,pixels=frame()
                    if num('mk_stance')==action+1:break
                else:raise AssertionError(('input',fighter,action))
                actual=[ids[0]];cycles=[api.command('READ_REGS')['cycle']]
                for _ in range(len(expected)-1):
                    ids,pixels=frame();actual.append(ids[0]);cycles.append(api.command('READ_REGS')['cycle']);max_height=max(max_height,num('mk_jump_height'))
                assert actual==expected,('movement timing',fighter,mirror,action)
                pixels_checked+=len(actual)*118*160
                frames(5)
                assert num('mk_stance')==(0 if action==3 else action+1),'Jump must land without retriggering; held stances must persist'
                if action!=3:assert int.from_bytes(read('mk_pose_shown',2),'little')==expected[-1]
                clear();frames(3);assert num('mk_stance')==0
                cases.append(dict(fighter=fighter,mirror=mirror,action=action,updates=len(actual),updates_per_second=28636360*(len(cycles)-1)/(cycles[-1]-cycles[0])))
        print(graphics['fighters'][fighter]+' crouch/block/jump poses passed',flush=True)
    assert max_height>35
    for mirror in (False,True):
        reset(mirror=mirror,near=True);api.command('SET_INPUT 1 1024 240');frames(14)
        api.command('SET_INPUT 0 2 4')
        for _ in range(45):
            frame()
            if num('mk_blocks',4):break
        assert read('mk_damage',4)==bytes(4) and read('mk_hits',4)==bytes(4) and int.from_bytes(read('mk_blocks',4)[2:],'little')==1
        assert read('mk_guard_stun',2)[1]>0
        api.command('CLEAR_INPUT 1');frame();assert read('mk_stance',2)[1]==2,'Guard release bypassed block stun'
        frames(60);assert read('mk_stance',2)==bytes(2)
        # Crouching avoids high punches; standing kicks hit an unguarded crouch.
        reset(mirror=mirror,near=True);api.command('SET_INPUT 1 32 240');frames(12);api.command('SET_INPUT 0 2 4');frames(65)
        assert read('mk_damage',4)==bytes(4)
        api.command('SET_INPUT 0 256 4');frames(65);assert int.from_bytes(read('mk_damage',4)[2:],'little')==(graphics['strike_damage'][1][3]*100+60)//120
        reset(mirror=mirror,near=True);api.command('SET_INPUT 1 1056 240');frames(30);api.command('SET_INPUT 0 256 4');frames(65)
        assert read('mk_damage',4)==bytes(4) and int.from_bytes(read('mk_blocks',4)[2:],'little')==1
    # Both pads jump, diagonal movement clips at edges, and airborne opponents
    # escape a standing punch during the high part of the arc.
    reset(near=True);api.command('SET_INPUT 1 16 240');frames(12);api.command('SET_INPUT 0 2 4');frames(65)
    assert read('mk_damage',4)==bytes(4),'Standing punch reached the high jump'
    for key in (80,144):
        reset();write('mk_x',[48,96]);api.command(f'SET_INPUT 0 {key} 240');frames(65)
        assert num('mk_x')==(0 if key==80 else 112) and num('mk_stance')==0
    # Pausing freezes the native jump cursor and height, then resumes it.
    reset();api.command('SET_INPUT 0 16 4');frames(15);api.command('SET_INPUT 1 8 4');api.frames(8)
    assert num('mk_paused')==1
    frozen=read('mk_movement_step',2)+read('mk_movement_tick',2)+read('mk_jump_height',2)
    api.frames(90);assert frozen==read('mk_movement_step',2)+read('mk_movement_tick',2)+read('mk_jump_height',2)
    api.command('SET_INPUT 1 1 4');api.frames(8);assert num('mk_paused')==0;frames(65)
    assert num('mk_stance')==0 and num('walk_missed')==0 and num('mk_audio_underflows')==0
    untouched=api.memory('SRAM',guard,256);safe=next((i for i,v in enumerate(untouched) if v!=165),256);assert safe>=128
    report.update(passed=True,cases=cases,pixels_checked=pixels_checked,standing_block=True,crouching_block=True,block_stun=True,crouch_evades_punch=True,kick_hits_crouch=True,airborne_evasion=True,diagonal_jumps=True,both_controllers=True,held_jump_no_repeat=True,pause_jump=True,stack_guard_untouched_bytes=safe,audio_underflows=0,missed_video_deadlines=0)
finally:
    if api:api.close()
    if proc and proc.poll() is None:proc.terminate();proc.wait(timeout=10)
    (RUN/'MORTALK1.UZE').unlink(missing_ok=True)
    (OUT/'movement-checks.json').write_text(json.dumps(report,indent=2))
print(json.dumps(report,indent=2))
