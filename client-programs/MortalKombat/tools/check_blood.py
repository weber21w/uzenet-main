from emulator_fixture import startup_info,copy_fixture
"""Blood effects on contact, all-stage clipping, two buffers, trades and pause."""
import json,shutil,socket,subprocess,time,sys
from pathlib import Path
import numpy as np
from PIL import Image
from emulator_api import Api
from hud_reference import overlay_health
from blood_reference import overlay_blood
ROOT=Path(__file__).resolve().parents[1];OUT=ROOT/'build/actors';RUN=OUT/'blood-test';RUN.mkdir(exist_ok=True)
meta=json.loads((OUT/'assets.json').read_text());pack=(OUT/'MK.DAT').read_bytes();pit=np.load(OUT/'pit-reference.npy')
sym={p[-1]:int(p[0],16) for l in (OUT/'MK.sym').read_text().splitlines() if len(p:=l.split()) in (3,4)}
copy_fixture(ROOT/'default/cuzebox-sfa2.exe',RUN/'cuzebox.exe');copy_fixture(OUT/'MORTALK1.UZE',RUN/'MORTALK1.UZE')
with socket.socket() as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
(RUN/'config.cfg').write_text(f'ApiServer=1\nApiServerPort={port}\nDisplayGameOnly=1\nSystemMessages=0\nRenderPath=3\nFrameMerge=0\nFrameRateLimiter=0\nAudioMasterVolume=0\nSpiRamPagesMode=8\n')
startup=startup_info()
api=None;proc=None;report={'passed':False};frames=0;pictures=[];cases=[]
EDGES_ONLY='--edges-only' in sys.argv
def unpack(data,w,h):
    a=np.frombuffer(data,np.uint8).reshape(h,w//2);return np.stack((a>>4,a&15),axis=-1).reshape(h,w)
pal=np.frombuffer(pack[:16],np.uint8).astype(int);colors=np.stack(((pal&7)*255//7,((pal>>3)&7)*255//7,(pal>>6)*85),axis=-1).astype(np.uint8)
try:
    proc=subprocess.Popen([str(RUN/'cuzebox.exe'),str(RUN/'MORTALK1.UZE')],cwd=RUN,startupinfo=startup,stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
    for _ in range(125):
        try:api=Api(port,False);break
        except OSError:time.sleep(.2)
    assert api
    cached=None;command=api.command
    def invalidate(cmd):
        global cached
        if not cmd.startswith(('READ_','GET_')):cached=None
        return command(cmd)
    api.command=invalidate
    def read(n,size=1):
        global cached
        if cached is None:cached=api.memory('SRAM',0,4096)
        address=sym[n]&4095
        return (cached+cached)[address:address+size]
    def write(n,v):api.command(f'WRITE_MEM SRAM {sym[n]&4095} '+' '.join(map(str,v)))
    def run(n):
        global cached
        cached=None;api.command('STEP_INTO');api.command(f'RUN_TO {sym[n]//2}');api.wait()
    def scene(check=True):
        global frames
        run('mk_presented');frames+=1
        if not check:return
        assert read('walk_missed')==b'\0',('video deadline',frames)
        assert read('mk_audio_underflows')==b'\0',('audio starvation',frames)
        if not check:return
        s=read('mk_shown',9);stage=s[0];tick=int.from_bytes(read('mk_stage_shown',2),'little')
        out=unpack(pack[256+stage*10240:256+(stage+1)*10240],160,128).copy();a=meta['stage_animations'][stage]
        for y in range(a['top'],a['bottom']):
            if stage==2:out[y]=pit[((tick+(y-18)//8)//9)%512,y]
            else:
                w=a['right']-a['left'];p=a['offset']+tick*a['frame_bytes']+(y-a['top'])*w//2
                out[y:y+1,a['left']:a['right']]=unpack(pack[p:p+w//2],w,1)
        ids=np.frombuffer(read('mk_pose_shown',4),'<u2')
        for i,pid in enumerate(ids):
            pid=int(pid);x=s[1+i];flip=s[5+i];top=38
            if pid<len(meta['poses']) and meta.get('sprite_storage')!='unified-packed':w=48;h=80;p=meta['pose_offset']+(pid*2+flip)*1920
            else:
                d=(meta['poses']+meta['combat_poses'])[pid];w=d['width'];h=d.get('height',84);top+=d.get('y_offset',0);p=d['offset']+flip*w*h//2
                x+=48-w-d['x_offset'] if flip else d['x_offset']
            pixels=unpack(pack[p:p+w*h//2],w,h);lo=max(0,x);hi=min(160,x+w)
            if hi>lo:
                src=pixels[:,lo-x:hi-x];dst=out[top:top+h,lo:hi];dst[src!=0]=src[src!=0]
        overlay_blood(out,pack,meta,read)
        overlay_health(out,np.frombuffer(read('mk_damage',4),'<u2'),read('mk_timer')[0],read('mk_round_wins',2))
        actual=unpack(api.combat_framebuffer(sym),160,128)
        assert np.array_equal(actual,out),('combat compositing',frames,list(s),ids.tolist(),np.count_nonzero(actual!=out))
        return Image.fromarray(colors[out]).resize((640,320),Image.Resampling.NEAREST)
    run('mk_front_ready');write('mk_front_state',[4]);run('mk_presented');api.fight_ready(sym);api.frames(8)
    write('mk_audio_underflows',[0]);write('mk_auto',[0])
    def reset(fighter,mirror=False,near=True):
        api.command('CLEAR_INPUT 0');api.command('CLEAR_INPUT 1')
        write('mk_timer',[99]);write('clock_fraction',[0]);write('mk_round_state',[0]);write('mk_round_wins',[0,0])
        write('mk_blood_age',[0,0]);write('mk_strike_kind',[0,0]);write('mk_skill_step',[0,0]);write('mk_skill_tick',[0,0]);write('mk_action',[0,0]);write('mk_action_tick',[0,0]);write('mk_hits',[0]*4);write('mk_damage',[0]*4)
        write('mk_fighter',[fighter,(fighter+1)%7]);write('mk_stage',[fighter%3]);write('mk_hold',[0,0])
        write('mk_x',([72,44] if mirror else [44,72]) if near else ([112,0] if mirror else [0,112]))
        for _ in range(3):scene()
    checks=[]
    for stage in range(3):
        for heavy in (False,True):
            for mirror in (False,True):
                reset(1,mirror);write('mk_stage',[stage]);write('mk_x',[112,94] if mirror else [0,18])
                for _ in range(3):scene()
                api.command(f'SET_INPUT 0 {34 if heavy else 2} 4')
                seen=set();bleeding=False
                for tick in range(100):
                    picture=scene(tick%4==0)
                    if tick%4:continue
                    age=read('mk_blood_age',2)[1]
                    if age:
                        bleeding=True;seen.add((age-1)//4)
                        assert read('mk_blood_heavy',2)[1]==heavy
                        assert read('mk_blood_flip',2)[1]==mirror
                        if stage==0 and not mirror and tick%8==0:pictures.append(picture)
                assert bleeding and read('mk_blood_age',2)==bytes(2),(stage,heavy,mirror,seen)
                for _ in range(3):scene()
                checks.append([stage,heavy,mirror,len(seen)])
        print('blood stage',stage,'passed',flush=True)
    reset(1);api.command('SET_INPUT 1 1024 120');api.frames(12);api.command('SET_INPUT 0 2 4')
    for _ in range(20):scene();assert read('mk_blood_age',2)==bytes(2)
    reset(1,near=False);api.command('SET_INPUT 0 2 4')
    for _ in range(20):scene();assert read('mk_blood_age',2)==bytes(2)
    reset(1);write('mk_fighter',[1,1]);api.command('SET_INPUT 0 2 4');api.command('SET_INPUT 1 2 4')
    for _ in range(30):
        scene()
        if all(read('mk_blood_age',2)):break
    assert all(read('mk_blood_age',2)),'Both players must bleed on a trade'
    api.command('SET_INPUT 0 8 4');api.frames(8);assert read('mk_paused')==b'\1'
    frozen=read('mk_blood_age',2);api.frames(60);assert read('mk_blood_age',2)==frozen
    api.command('SET_INPUT 0 1 4');api.frames(10)
    for tick in range(65):scene(tick%4==0)
    assert read('mk_blood_age',2)==bytes(2)
    pictures[0].save(OUT/'blood-demo.gif',save_all=True,append_images=pictures[1:],duration=130,loop=0)
    pictures[len(pictures)//2].save(OUT/'blood-demo.png')
    report.update(passed=True,cases=checks,blocked_and_missed_hits_no_blood=True,simultaneous_sprays=True,pause_freezes_blood=True,expired_blood_erases_both_buffers=True,missed_video_deadlines=0,audio_underflows=0)
finally:
    if api:api.close()
    if proc and proc.poll() is None:proc.terminate();proc.wait(timeout=10)
    (RUN/'MORTALK1.UZE').unlink(missing_ok=True)
    (OUT/'blood-checks.json').write_text(json.dumps(report,indent=2))
print(json.dumps(report,indent=2))
