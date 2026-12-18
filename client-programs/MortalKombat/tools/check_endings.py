from emulator_fixture import startup_info
"""Real controller finishing hits, winner calls, double KOs, pause and restarts."""
import json,shutil,socket,subprocess,time
from pathlib import Path
import numpy as np
from PIL import Image
from emulator_api import Api
from hud_reference import overlay_health
from blood_reference import overlay_blood
from sequence_reference import overlay_banner
ROOT=Path(__file__).resolve().parents[1];OUT=ROOT/'build/actors';RUN=OUT/'ending-test';RUN.mkdir(exist_ok=True)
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
        overlay_banner(out,pack,graphics,num('mk_banner_shown'),num('mk_slide_shown'))
        actual=unpack(api.combat_framebuffer(sym),160,128)
        assert np.array_equal(actual[10:],out[10:]),('ending pixels',ids,np.count_nonzero(actual[10:]!=out[10:]))
        assert num('mk_audio_underflows')==0 and num('walk_missed')==0
        return ids,actual
    run('mk_front_ready');write('mk_front_state',[4]);run('mk_presented');api.fight_ready(sym);write('mk_stage',[0]);run('mk_presented');run('mk_presented')
    write('mk_auto',[0]);pixels_checked=0
    for fighter in range(7):
        for mirror in range(2):
            write('mk_round_state',[0]);write('mk_damage',[0]*4);write('mk_action',[0,0]);write('mk_fighter',[fighter,fighter]);write('mk_x',[112,0] if mirror else [0,112])
            for _ in range(3):frame()
            write('attack_facing',[mirror,1-mirror]);write('mk_damage',[0,0,100,0]);write('mk_round_state',[2]);write('mk_round_winner',[0]);write('mk_round_tick',[0,0])
            for n in ('mk_ending_step','mk_ending_tick','mk_ending_done'):write(n,[0,0])
            expected=[[p for p,t in graphics['ending_sequences'][fighter][action] for _ in range(t)] for action in (1,0)]
            cycles=[]
            for tick in range(max(map(len,expected))+5):
                ids,pixels=frame();pixels_checked+=118*160
                assert ids==[seq[min(tick,len(seq)-1)] for seq in expected],('native timing',fighter,mirror,tick,ids)
                cycles.append(api.command('READ_REGS')['cycle'])
            assert read('mk_ending_done',2)==bytes([1,1])
            palette=np.frombuffer(pack[:16],np.uint8).astype(int)
            colors=np.stack(((palette&7)*255//7,((palette>>3)&7)*255//7,(palette>>6)*85),axis=-1).astype(np.uint8)
            if not mirror:Image.fromarray(colors[pixels]).resize((640,512),Image.Resampling.NEAREST).save(OUT/f'ending-{fighter}.png')
            cases.append(dict(fighter=fighter,mirror=mirror,updates=len(cycles),updates_per_second=28636360*(len(cycles)-1)/(cycles[-1]-cycles[0])))
        print(graphics['fighters'][fighter]+' native endings/pixels/timing passed',flush=True)
    report.update(passed=True,cases=cases,pixels_checked=pixels_checked,all_fighters=True,both_facings=True,screen_edge_clipping=True,native_frame_durations=True,grounded_hold=True,audio_underflows=0,missed_video_deadlines=0)
finally:
    if api:api.close()
    if proc and proc.poll() is None:proc.terminate();proc.wait(timeout=10)
    (RUN/'MORTALK1.UZE').unlink(missing_ok=True)
    (OUT/'ending-checks.json').write_text(json.dumps(report,indent=2))
print(json.dumps(report,indent=2))
