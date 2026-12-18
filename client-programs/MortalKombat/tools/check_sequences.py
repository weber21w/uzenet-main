from emulator_fixture import startup_info
"""Real controller finishing hits, winner calls, double KOs, pause and restarts."""
import json,shutil,socket,subprocess,time,sys
from pathlib import Path
import numpy as np
from PIL import Image
from emulator_api import Api
from hud_reference import overlay_health
from blood_reference import overlay_blood
from sequence_reference import overlay_banner
ROOT=Path(__file__).resolve().parents[1];OUT=ROOT/'build/actors';RUN=OUT/'sequence-test';RUN.mkdir(exist_ok=True)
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
        health=overlay_health(np.zeros((10,160),np.uint8),np.frombuffer(read('mk_damage',4),'<u2'))
        for lo in (3,93):assert np.array_equal(actual[2:10,lo:lo+64],health[2:10,lo:lo+64]),'Sequence health bars'
        for i,wins in enumerate(read('mk_round_wins',2)):
            for win in range(wins):
                xx=68+win*3 if i==0 else 90-win*3
                assert np.all(actual[4:8,xx:xx+2]==2),'Round win markers'
        assert np.array_equal(actual[10:],out[10:]),('ending pixels',ids,np.count_nonzero(actual[10:]!=out[10:]))
        assert num('mk_audio_underflows')==0 and num('walk_missed')==0
        return ids,actual
    def until(state,limit=600):
        for _ in range(limit):
            frame()
            if num('mk_round_state')==state:return
        raise AssertionError(('sequence timeout',state,num('mk_round_state'),num('mk_round_tick',2)))
    def fixture(wins=(0,0),damage=(0,95),fighters=(1,1),number=1):
        clear();write('mk_round_state',[0]);write('mk_round_wins',wins);write('mk_round_number',[number,0])
        write('mk_fighter',fighters);write('mk_x',[44,72]);write('mk_flawless',[0]);write('mk_match_done',[0])
        write('mk_damage',list(int(damage[0]).to_bytes(2,'little')+int(damage[1]).to_bytes(2,'little')))
        for n in ('mk_action','mk_action_tick','mk_hit_latched','mk_stance','mk_jump_height','mk_guard_stun','mk_ending_step','mk_ending_tick','mk_ending_done'):write(n,[0,0])
        for _ in range(12):frame()
    def punch(player=0):
        api.command(f'SET_INPUT {player} 2 4')
        frame();api.command(f'CLEAR_INPUT {player}')
    run('mk_front_ready');write('mk_front_state',[4]);run('mk_presented');write('mk_stage',[0])
    seen=set();slides=set();captures=[]
    api.command('SET_INPUT 0 130 180')
    for _ in range(160):
        _,pixels=frame();seen.add(num('mk_banner_shown'));slides.add(num('mk_slide_shown'))
        if num('mk_round_state') in (3,4):
            assert read('mk_x',2)==bytes([16,96]) and read('mk_action',2)==bytes(2),'Opening input lock'
        if num('mk_banner_shown'):captures.append(pixels)
        if num('mk_round_state')==0:break
    assert {1,4}<=seen and {0,20,40,60,80,100,120,140,160}<=slides
    clear()
    for _ in range(12):frame()
    assert num('mk_banner_shown')==0
    assert read('mk_action',2)==bytes(2),'Held intro attack leaked into fight'
    # All seven original dizzy loops, exact timing and wrap, with banner overlay.
    for fighter in ([] if '--flow-only' in sys.argv else range(7)):
        fixture(wins=(1,0),damage=(0,100),fighters=(1,fighter),number=2)
        write('mk_round_state',[5]);write('mk_round_winner',[0]);write('mk_round_tick',[0,0]);write('attack_facing',[0,1])
        seq=[p for p,t,h in graphics['dizzy_sequences'][fighter][0] for _ in range(t)]
        for tick in range(len(seq)+5):
            ids,pixels=frame();assert ids[1]==seq[tick%len(seq)],('dizzy timing',fighter,tick,ids[1])
        assert num('mk_banner_shown')==(6 if fighter==3 else 5)
        assert num('mk_round_state')==5
        cases.append(dict(fighter=fighter,dizzy_updates=len(seq)+5))
        print(graphics['fighters'][fighter]+' dizzy/banner passed',flush=True)
    # A complete 2-1 match: first win, hurt winner, final finish, flawless call.
    fixture();punch();until(1);assert num('mk_round_winner')==0
    until(2);assert num('mk_sfx')==19 and read('mk_round_wins',2)==bytes([1,0])
    until(6);assert num('mk_sfx')==28 and num('mk_banner_shown')==7
    until(3);assert num('mk_round_number',2)==2 and num('mk_banner_shown')==2
    until(0)
    fixture(wins=(1,0),damage=(95,8),number=2);punch(1);until(1);until(2)
    assert num('mk_round_winner')==1 and num('mk_flawless')==0
    until(3);assert num('mk_round_number',2)==3 and num('mk_banner_shown')==3
    until(0)
    fixture(wins=(1,1),fighters=(6,3),number=3);punch();until(5)
    assert num('mk_sfx')==27 and num('mk_banner_shown')==6,'FINISH HER'
    # Loser cannot attack; winning player can finish with a fresh ordinary hit.
    api.command('SET_INPUT 1 640 20');old=read('mk_damage',4)
    for _ in range(20):frame()
    assert read('mk_damage',4)==old and num('mk_round_state')==5
    clear();write('mk_x',[44,72]);punch();until(1)
    assert read('spiram_adpcm_sfx_active',2)[0] and read('audio_sfx_current',2)[0]==27,'Finishing hit interrupted announcer'
    until(2)
    assert num('mk_sfx')==24 and read('mk_round_wins',2)==bytes([2,1])
    until(6);assert num('mk_sfx')==28
    run('mk_front_ready');assert num('mk_front_state')==2,'Completed match must return to selection'
    # Start another match and let a male finisher time out into a knockdown.
    write('mk_front_state',[4]);run('mk_presented');api.fight_ready(sym);write('mk_stage',[0])
    fixture(wins=(1,0),damage=(8,95));punch();until(5)
    assert num('mk_sfx')==26 and num('mk_banner_shown')==5,'FINISH HIM'
    until(1,200);until(2);assert num('mk_flawless')==0
    run('mk_front_ready');assert num('mk_front_state')==2
    palette=np.frombuffer(pack[:16],np.uint8).astype(int)
    colors=np.stack(((palette&7)*255//7,((palette>>3)&7)*255//7,(palette>>6)*85),axis=-1).astype(np.uint8)
    ims=[Image.fromarray(colors[p]).resize((640,512),Image.Resampling.NEAREST) for p in captures]
    ims[0].save(OUT/'sequence-demo.gif',save_all=True,append_images=ims[1:],duration=20,loop=0)
    report.update(passed=True,cases=cases,round_1_2_3=True,line_in_out_pixels=True,opening_input_lock=True,
                  first_to_two=True,finish_him_her=True,finish_hit_and_timeout=True,flawless_only_when_unhurt=True,
                  return_to_selection=True,missed_video_deadlines=num('walk_missed'),audio_underflows=num('mk_audio_underflows'))
finally:
    if api:api.close()
    if proc and proc.poll() is None:proc.terminate();proc.wait(timeout=10)
    (RUN/'MORTALK1.UZE').unlink(missing_ok=True)
    (OUT/('sequence-flow-checks.json' if '--flow-only' in sys.argv else 'sequence-checks.json')).write_text(json.dumps(report,indent=2))
print(json.dumps(report,indent=2))
