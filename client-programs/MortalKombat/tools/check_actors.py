from emulator_fixture import startup_info,copy_fixture
from pose_storage import base_pixels
"""Verify AVR dirty-region composition against an independent NumPy renderer."""
import json,shutil,socket,subprocess,time,sys
from pathlib import Path
import numpy as np
from PIL import Image
from emulator_api import Api
from hud_reference import overlay_health
ROOT=Path(__file__).resolve().parents[1];OUT=ROOT/'build/actors';RUN=OUT/'standalone';RUN.mkdir(exist_ok=True)
WRAP_ONLY='--wrap-only' in sys.argv
copy_fixture(ROOT/'default/cuzebox-sfa2.exe',RUN/'cuzebox.exe');copy_fixture(OUT/'MORTALK1.UZE',RUN/'MORTALK1.UZE')
assert not list(RUN.glob('*.DAT'))
with socket.socket() as p:p.bind(('127.0.0.1',0));port=p.getsockname()[1]
(RUN/'config.cfg').write_text(f'ApiServer=1\nApiServerPort={port}\nDisplayGameOnly=1\nSystemMessages=0\nRenderPath=3\nFrameMerge=0\nFrameRateLimiter=0\nAudioMasterVolume=0\nSpiRamPagesMode=8\n')
sym={p[-1]:int(p[0],16) for line in (OUT/'MK.sym').read_text().splitlines() if len(p:=line.split()) in (3,4)}
pack=(OUT/'MK.DAT').read_bytes();meta=json.loads((OUT/'assets.json').read_text())
pit_reference=np.load(OUT/'pit-reference.npy')
def unpack(data,w,h):
    a=np.frombuffer(data,np.uint8).reshape(h,w//2)
    return np.stack((a>>4,a&15),axis=-1).reshape(h,w)
def expected(state):
    stage,x0,x1,p0,p1,f0,f1,_,_=state
    out=unpack(pack[256+stage*10240:256+(stage+1)*10240],160,128).copy()
    anim=meta['stage_animations'][stage];tick=int.from_bytes(read('mk_stage_shown',2),'little')
    for y in range(anim['top'],anim['bottom']):
        if stage==2:
            out[y]=pit_reference[((tick+(y-18)//8)//9)%512,y]
            continue
        pose=tick
        width=anim['right']-anim['left'];start=anim['offset']+pose*anim['frame_bytes']+(y-anim['top'])*width//2
        out[y:y+1,anim['left']:anim['right']]=unpack(pack[start:start+width//2],width,1)
    for x,p,f in ((x0,p0,f0),(x1,p1,f1)):
        a=base_pixels(meta,pack,p,f)
        dst=out[38:118,x:x+48];dst[a!=0]=a[a!=0]
    return overlay_health(out,np.frombuffer(read('mk_damage',4),'<u2'),read('mk_timer')[0],read('mk_round_wins',2))
startup=startup_info()
api=None;proc=None;report={'passed':False};records=[];cycles=[];pictures=[]
with (OUT/'emulator.log').open('w') as log:
    try:
        proc=subprocess.Popen([str(RUN/'cuzebox.exe'),str(RUN/'MORTALK1.UZE')],cwd=RUN,startupinfo=startup,stdout=log,stderr=log)
        end=time.monotonic()+25
        while time.monotonic()<end:
            try:api=Api(port,False);break
            except OSError:
                if proc.poll() is not None:raise RuntimeError('Emulator exited')
                time.sleep(.2)
        assert api
        def read(n,count=1):return api.memory('SRAM',sym[n],count)
        def write(n,values):api.command(f'WRITE_MEM SRAM {sym[n]&4095} '+' '.join(map(str,values)))
        def next_scene():
            api.command('STEP_INTO');api.command(f'RUN_TO {sym["mk_presented"]//2}');api.wait()
        api.command(f'RUN_TO {sym["mk_loading_ready"]//2}');api.wait()
        assert read('walk_error')==b'\xff' and read('render_lines_count')==b'\1'
        assert read('mk_load_bitmap',20)==bytes(20) and read('mk_load_pixel')==b'\0'
        api.command('STEP_INTO');api.command(f'RUN_TO {sym["mk_loading_progress"]//2}');api.wait()
        progress=read('mk_load_pixel')[0]
        assert read('mk_load_bitmap',20)==bytes(sum(128>>bit for bit in range(8) if b*8+bit<progress) for b in range(20))
        api.command('STEP_INTO');api.command(f'RUN_TO {sym["mk_front_ready"]//2}');api.wait()
        write('mk_front_state',[4]) # Frontend controls are exercised separately.
        api.command('STEP_INTO');api.command(f'RUN_TO {sym["mk_presented"]//2}');api.wait()
        api.fight_ready(sym)
        assert read('walk_error')==b'\0'
        assert read('mk_load_pixel')==bytes([160]) and read('mk_load_bitmap',20)==bytes([255])*20
        assert api.memory('SPIRAM',0,len(pack))==pack
        write('mk_auto',[0])
        pal=np.frombuffer(pack[:16],np.uint8).astype(int)
        colors=np.stack(((pal&7)*255//7,((pal>>3)&7)*255//7,(pal>>6)*85),axis=-1).astype(np.uint8)
        # Every combination of fighter and stage, including reversed facing,
        # edges, overlap, and movement that exposes the old fighter position.
        for i in range(84):
            if i%4==0:
                case=i//4
                write('mk_stage',[case//7]);write('mk_fighter',[case%7,(case+3)%7])
                positions=[(0,112),(112,0),(48,64),(64,48)][case%4]
                write('mk_x',positions)
            next_scene()
            state=list(read('mk_shown',9));want=expected(state)
            actual=api.combat_framebuffer(sym)
            assert np.array_equal(unpack(actual,160,128),want),('compositor mismatch',i,state)
            assert read('walk_missed')==b'\0',('video deadline',i)
            records.append(state);cycles.append(api.command('READ_REGS')['cycle'])
            pictures.append(Image.fromarray(colors[want]).resize((640,320),Image.Resampling.NEAREST))
        # Hold one actor while the other's animation continues.
        write('mk_fighter',[0,6]);write('mk_hold',[1,0]);write('mk_auto',[0])
        for _ in range(3):next_scene()
        first=read('mk_shown',9)[3];other=set()
        steady=[]
        for _ in range(44):
            next_scene();s=read('mk_shown',9)
            steady.append(api.command('READ_REGS')['cycle'])
            assert s[3]==first,'Held actor animation changed'
            other.add(s[4])
        assert len(other)>1,'Second actor did not animate independently'
        durations=[b-a for a,b in zip(steady,steady[1:])]
        assert min(durations)>0 and max(durations)<1500000,('invalid compositor interval',min(durations),max(durations))
        # Freeze both actors so frontend screenshots cannot race a new pose.
        write('mk_hold',[1,1]);write('mk_stage',[1]);next_scene();next_scene();api.frames(8)
        state=list(read('mk_shown',9));want=colors[expected(state)]
        api.screenshot(OUT/'capture.bmp');raw=np.array(Image.open(OUT/'capture.bmp').convert('RGB'))
        assert raw.shape[:2]==(456,620)
        decoded=raw[100+np.arange(128)*2][:,np.clip(((np.arange(160)+.5)*3.9-3).astype(int),0,619)]
        assert np.array_equal(decoded,want),('scanout mismatch',np.any(decoded!=want,axis=2).sum())
        Image.fromarray(decoded).resize((640,320),Image.Resampling.NEAREST).save(OUT/'emulator-display.png')
        # Sample each animated stage with both actors walking, crossing,
        # and covering the animated strip. Check every published pixel and field.
        report['animated_stages']=[]
        for tested_stage in ([] if WRAP_ONLY else range(3)):
            write('mk_stage',[tested_stage]);write('mk_auto',[1]);write('mk_hold',[0,0]);write('mk_x',[0,112])
            for _ in range(4):next_scene()
            animation_cycles=[];animation_states=set();moving_positions=[set(),set()];animation_pictures=[]
            for i in range(520):
                old_count=int.from_bytes(read('mk_presentations',2),'little');old_front=read('walk_front')[0]
                next_scene();s=list(read('mk_shown',9));want=expected(s)
                assert int.from_bytes(read('mk_presentations',2),'little')==(old_count+1)%65536
                assert read('walk_front')[0]!=old_front,'Completed compositor did not swap buffers'
                actual=api.combat_framebuffer(sym)
                assert np.array_equal(unpack(actual,160,128),want),('animated stage compositor',i,s)
                assert read('walk_missed')==b'\0',('animated stage video deadline',i)
                animation_states.add(int.from_bytes(read('mk_stage_shown',2),'little'));animation_cycles.append(api.command('READ_REGS')['cycle'])
                for actor in range(2):moving_positions[actor].add(s[actor+1])
                if i%4==0:animation_pictures.append(Image.fromarray(colors[want]).resize((640,320),Image.Resampling.NEAREST))
            animation_durations=[b-a for a,b in zip(animation_cycles,animation_cycles[1:])]
            assert len(animation_states)>1 and all(len(p)>40 for p in moving_positions)
            assert min(animation_durations)>0 and max(animation_durations)<1500000,('invalid compositor interval',min(animation_durations),max(animation_durations))
            animation_pictures[0].save(OUT/f'stage-{tested_stage}-animation-demo.gif',save_all=True,append_images=animation_pictures[1:],duration=67,loop=0)
            report['animated_stages'].append(dict(stage=meta['stages'][tested_stage],presentations=520,framebuffer_pixels_checked=520*20480,unique_animation_states=len(animation_states),both_fighters_moving=True,cycles_min=min(animation_durations),cycles_max=max(animation_durations),presentations_per_second=28636360/(sum(animation_durations)/len(animation_durations)),missed_video_deadlines=0,longest_swap_gap_ms=max(animation_durations)/28636.360,updates_over_20ms=sum(d>572727 for d in animation_durations)))
            print(json.dumps(report['animated_stages'][-1]),flush=True)
        # Exercise the far end of the cloud archive and its wrap to frame zero.
        write('mk_stage',[2]);write('mk_auto',[1]);write('mk_hold',[0,0])
        for _ in range(4):next_scene()
        write('background_tick',list((512*9-18).to_bytes(2,'little')))
        wrap_states=set()
        for _ in range(40):
            next_scene();s=list(read('mk_shown',9));want=expected(s)
            actual=api.combat_framebuffer(sym)
            assert np.array_equal(unpack(actual,160,128),want),'Cloud loop wrap compositor'
            wrap_states.add(int.from_bytes(read('mk_stage_shown',2),'little')//9)
        assert {0,511}<=wrap_states
        report['cloud_loop_wrap_verified']=True
        write('mk_auto',[0]);write('mk_hold',[1,1]);write('mk_fighter',[0,6])
        def press(mask):
            api.command(f'SET_INPUT 0 {mask} 8');api.frames(10)
            api.command('CLEAR_INPUT 0');api.frames(8)
        # A/B are combat buttons; fighter choices are covered by frontend tests.
        before=read('mk_stage')[0];press(4);next_scene();next_scene();assert read('mk_stage')[0]==(before+1)%3
        press(1028);assert read('mk_hold',2)==bytes([0,1])
        press(6);assert read('mk_hold',2)==bytes([0,0])
        before=read('mk_x',2);press(2052);assert read('mk_auto')==b'\1' and read('mk_x',2)!=before
        write('mk_auto',[0]);write('mk_hold',[0,0])
        walking_checks=0;walk_pictures=[]
        for fighter in range(7):
            for mirrored in (False,True):
                for forward in (False,True):
                    write('mk_fighter',[fighter,(fighter+1)%7]);write('mk_x',[80,16] if mirrored else [32,96])
                    key=64 if mirrored==forward else 128
                    api.command(f'SET_INPUT 0 {key} 30');api.frames(8)
                    next_scene();s=list(read('mk_shown',9))
                    action=1 if forward else 0
                    assert s[3] in meta['walk_sequences'][fighter][action],('wrong walking direction',fighter,mirrored,forward,s)
                    want=expected(s);actual=api.combat_framebuffer(sym)
                    assert np.array_equal(unpack(actual,160,128),want),('walking compositor',s)
                    assert read('walk_missed')==b'\0'
                    walking_checks+=1
                    walk_pictures.append(Image.fromarray(colors[want]).resize((640,320),Image.Resampling.NEAREST))
                    api.command('CLEAR_INPUT 0');api.frames(8);next_scene()
                    assert read('mk_shown',9)[3] in meta['sequences'][fighter],'Release did not return to idle'
        walk_pictures[0].save(OUT/'walking-demo.gif',save_all=True,append_images=walk_pictures[1:],duration=160,loop=0)
        pictures[0].save(OUT/'compositor-demo.gif',save_all=True,append_images=pictures[1:],duration=100,loop=0)
        report.update(passed=True,scenes=len(records),walking_scenes=walking_checks,loading_progress=True,framebuffer_pixels_checked=(len(records)+walking_checks)*20480,scanout_pixels_checked=20480,missed_video_deadlines=0,independent_clocks=True,controller_controls=True,steady_presentations_per_second=28636360/(sum(durations)/len(durations)),all_seven_fighters=True,all_three_stages=True,states=records)
    finally:
        if api:api.close()
        if proc and proc.poll() is None:proc.terminate();proc.wait(timeout=10)
        (RUN/'MORTALK1.UZE').unlink(missing_ok=True)
        (OUT/('wrap-checks.json' if WRAP_ONLY else 'emulator-checks.json')).write_text(json.dumps(report,indent=2))
print(json.dumps({k:v for k,v in report.items() if k!='states'},indent=2))

