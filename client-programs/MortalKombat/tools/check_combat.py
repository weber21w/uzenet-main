from emulator_fixture import startup_info,copy_fixture
"""Controller-driven attacks, contact rules, native poses and dirty restoration."""
import json,shutil,socket,subprocess,time,sys
from pathlib import Path
import numpy as np
from PIL import Image
from emulator_api import Api
from hud_reference import overlay_health
from blood_reference import overlay_blood
ROOT=Path(__file__).resolve().parents[1];OUT=ROOT/'build/actors';RUN=OUT/'combat-test';RUN.mkdir(exist_ok=True)
meta=json.loads((OUT/'assets.json').read_text());pack=(OUT/'MK.DAT').read_bytes();pit=np.load(OUT/'pit-reference.npy')
sym={p[-1]:int(p[0],16) for l in (OUT/'MK.sym').read_text().splitlines() if len(p:=l.split()) in (3,4)}
copy_fixture(ROOT/'default/cuzebox-sfa2.exe',RUN/'cuzebox.exe');copy_fixture(OUT/'MORTALK1.UZE',RUN/'MORTALK1.UZE')
with socket.socket() as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
(RUN/'config.cfg').write_text(f'ApiServer=1\nApiServerPort={port}\nDisplayGameOnly=1\nSystemMessages=0\nRenderPath=3\nFrameMerge=0\nFrameRateLimiter=0\nAudioMasterVolume=0\nSpiRamPagesMode=8\n')
startup=startup_info()
api=None;proc=None;report={'passed':False};frames=0;pixel_frames=0;pictures=[];cases=[]
START_FIGHTER=int(sys.argv[sys.argv.index('--start-fighter')+1]) if '--start-fighter' in sys.argv else 0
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
        global frames,pixel_frames
        run('mk_presented');frames+=1
        if not check:return
        assert read('walk_missed')==b'\0',('video deadline',frames)
        assert read('mk_audio_underflows')==b'\0',('audio starvation',frames)
        if not check:return
        pixel_frames+=1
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
        if not np.array_equal(actual,out):
            Image.fromarray(colors[actual]).save(OUT/'strike-actual.png');Image.fromarray(colors[out]).save(OUT/'strike-expected.png')
            np.savez(OUT/'strike-mismatch.npz',actual=actual,expected=out,sram=np.frombuffer(cached,np.uint8))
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
    for fighter in ([] if EDGES_ONLY else range(START_FIGHTER,7)):
        for kind,action,key in [(0,1,2),(1,1,1),(2,2,512),(3,2,256),(4,5,34),(5,16,576),(6,13 if fighter==0 else 7,544),(7,7,288)]:
            for mirror in (False,True):
                reset(fighter,mirror);write('mk_x',[68,44] if mirror else [44,68]);key=(key&~192)|((key&64)<<1)|((key&128)>>1) if mirror else key;api.command(f'SET_INPUT 0 {key} 120')
                reaction=False;seen=set();sound=False;cycles=[]
                for f in range(100):
                    picture=scene(f%4==0)
                    if f in (0,99):cycles.append(api.command('READ_REGS')['cycle'])
                    if f%4:continue
                    ids=np.frombuffer(read('mk_pose_shown',4),'<u2');seen.add(int(ids[0]));reaction|=read('mk_action',2)[1] in (3,4)
                    sound|=read('mk_sfx')[0]==(7 if action==1 else 8)
                    if fighter==0 and not mirror and f%4==0:pictures.append(picture)
                hits=int.from_bytes(read('mk_hits',2),'little')
                assert hits==1 and reaction and sound,(fighter,action,mirror,hits,reaction,sound)
                assert any(i in [p for p,t in meta['strike_sequences'][fighter][kind]] for i in seen)
                assert read('mk_action',2)==b'\0\0','Recovery/held button retrigger failed'
                assert int.from_bytes(read('mk_damage',4)[2:],'little')==((meta['strike_damage'][fighter][kind]*100+60)//120)
                print('strike',fighter,kind,mirror,round(28636360*99/((cycles[-1]-cycles[0])&0xffffffff),2),flush=True)
                cases.append(dict(fighter=meta['fighters'][fighter],action=action,kind=kind,mirrored=mirror,hits=hits,updates_per_second=28636360*99/((cycles[-1]-cycles[0])&0xffffffff)))
        print(meta['fighters'][fighter]+' attacks/reactions passed',flush=True)
    # Both physical buffers must retain full, partial, empty and overkill bars.
    reset(0,near=False)
    for damage in [(0,0),(5,8),(50,75),(99,100),(100,150),(0,0)]:
        write('mk_damage',list(np.array(damage,dtype='<u2').tobytes()))
        for _ in range(3):scene()
    # Misses do not damage or play a hit sound; both pads can attack.
    reset(1,near=False);write('mk_sfx',[255]);api.command('SET_INPUT 0 2 4')
    for _ in range(65):
        scene();assert read('mk_sfx')[0] not in (7,8),'A miss played a contact sound'
    assert read('mk_hits',4)==bytes(4) and read('mk_damage',4)==bytes(4)
    reset(1);api.command('SET_INPUT 1 512 4')
    for _ in range(70):scene()
    assert int.from_bytes(read('mk_hits',4)[2:],'little')==1
    # Same fighters and simultaneous edges must trade without processing bias.
    reset(1);write('mk_fighter',[1,1]);api.command('SET_INPUT 0 2 4');api.command('SET_INPUT 1 2 4')
    for _ in range(65):scene()
    assert read('mk_hits',4)==b'\1\0\1\0','Simultaneous attacks did not trade'
    # Full swings at both screen edges must clip without stale pixels/wraparound.
    for mirror in (False,True):
        reset(4,mirror,near=False);write('mk_x',[0,0] if mirror else [112,112])
        api.command(f'SET_INPUT {1 if mirror else 0} 512 4')
        scene();assert read('attack_facing',2)[1 if mirror else 0]==int(mirror),'Coincident actors face incorrectly'
        for _ in range(64):scene()
    # Hit-stun rejects a defender's attack edge, without queueing it for later.
    reset(1);api.command('SET_INPUT 0 2 4')
    for _ in range(24):
        scene()
        if read('mk_action',2)[1]==3:break
    assert read('mk_action',2)[1]==3
    api.command('SET_INPUT 1 2 4')
    for _ in range(3):scene();assert read('mk_action',2)[1]==3
    for _ in range(65):scene()
    assert int.from_bytes(read('mk_hits',4)[2:],'little')==0,'Attack was queued through hit-stun'
    # Pausing mid-swing freezes the combat clock and resumes the same attack.
    reset(1,near=False);api.command('SET_INPUT 0 512 4');scene();scene()
    api.command('SET_INPUT 0 8 4');api.frames(8);assert read('mk_paused')==b'\1'
    frozen=read('mk_action',2)+read('mk_action_tick',2)+read('mk_presentations',2)
    api.frames(60);assert frozen==read('mk_action',2)+read('mk_action_tick',2)+read('mk_presentations',2)
    api.command('SET_INPUT 0 1 4');api.frames(10);assert read('mk_paused')==b'\0'
    for _ in range(65):scene()
    assert read('mk_action',2)==bytes(2)
    if pictures:pictures[0].save(OUT/'combat-demo.gif',save_all=True,append_images=pictures[1:],duration=50,loop=0)
    report.update(passed=True,start_fighter=START_FIGHTER,cases=cases,frames_checked=frames,pixels_checked=pixel_frames*20480,all_seven_fighters=not EDGES_ONLY and START_FIGHTER==0,both_facings=True,punch_and_kick=True,one_hit_per_swing=True,reactions_and_recovery=True,held_button_no_repeat=True,misses=True,both_controllers=True,simultaneous_trades=True,screen_edge_clipping=True,hit_stun_rejects_input=True,mid_attack_pause=True,missed_video_deadlines=0,audio_underflows=0)
finally:
    if api:api.close()
    if proc and proc.poll() is None:proc.terminate();proc.wait(timeout=10)
    (RUN/'MORTALK1.UZE').unlink(missing_ok=True)
    report['cases']=cases
    (OUT/('combat-edges-checks.json' if EDGES_ONLY else 'combat-checks.json')).write_text(json.dumps(report,indent=2))
print(json.dumps({k:v for k,v in report.items() if k!='cases'},indent=2))
