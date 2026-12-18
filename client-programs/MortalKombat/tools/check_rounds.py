"""Real controller finishing hits, winner calls, double KOs, pause and restarts."""
import hashlib,json,shutil,socket,subprocess,time,sys
from pathlib import Path
import numpy as np
from PIL import Image
from emulator_api import Api
from emulator_fixture import copy_fixture,startup_info
from hud_reference import overlay_health
ROOT=Path(__file__).resolve().parents[1];OUT=ROOT/'build/actors';RUN=OUT/'round-test';RUN.mkdir(exist_ok=True)
sym={p[-1]:int(p[0],16) for l in (OUT/'MK.sym').read_text().splitlines() if len(p:=l.split()) in (3,4)}
meta=json.loads((OUT/'audio.json').read_text());graphics=json.loads((OUT/'assets.json').read_text())
pack=(OUT/'MK.DAT').read_bytes()
for src,dst in [(ROOT/'default/cuzebox-sfa2.exe',RUN/'cuzebox.exe'),(OUT/'MORTALK1.UZE',RUN/'MORTALK1.UZE')]:copy_fixture(src,dst)
with socket.socket() as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
(RUN/'config.cfg').write_text(f'ApiServer=1\nApiServerPort={port}\nDisplayGameOnly=1\nSystemMessages=0\nFrameRateLimiter=0\nAudioMasterVolume=100\nSpiRamPagesMode=8\nFrameMerge=0\nRenderPath=3\n')
startup=startup_info()
api=None;proc=None;report=dict(passed=False,rom_sha256=hashlib.sha256((OUT/'MORTALK1.UZE').read_bytes()).hexdigest());cases=[]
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
    def wait_state(state,limit):
        for _ in range(limit):
            if num('mk_round_state')==state:return
            api.frames(1)
        raise AssertionError(('state timeout',state,num('mk_round_state'),list(read('mk_damage',4)),list(read('mk_action',2)),list(read('mk_action_tick',2)),list(read('previous',4)),list(read('mk_x',2)),num('mk_game_mode')))
    def check_bars():
        run('mk_presented')
        raw=np.frombuffer(api.combat_framebuffer(sym)[:800],np.uint8).reshape(10,80)
        actual=np.stack((raw>>4,raw&15),axis=-1).reshape(10,160)
        want=overlay_health(np.zeros((10,160),np.uint8),np.frombuffer(read('mk_damage',4),'<u2'))
        for lo in [3,93]:assert np.array_equal(actual[2:10,lo:lo+64],want[2:10,lo:lo+64])
        wins=read('mk_round_wins',2)
        for i in range(2):
            for win in range(wins[i]):
                x=68+win*3 if i==0 else 90-win*3
                assert np.all(actual[4:8,x:x+2]==0),'Red round win markers'
    # Both pads are scripted here, especially for simultaneous double KOs.
    # Explicitly select versus mode so the CPU cannot replace P2's input.
    run('mk_front_ready');write('mk_game_mode',[1]);write('mk_front_state',[4]);run('mk_presented');api.fight_ready(sym);api.fixture_roster();api.frames(8)
    write('mk_auto',[0]);write('mk_audio_underflows',[0])
    for fighter in ([] if '--double-only' in sys.argv else range(7)):
        for winner in range(2):
            clear();write('mk_round_wins',[0,0]);write('mk_round_number',[1,0]);write('mk_fighter',[fighter,fighter]);write('mk_x',[44,72]);write('mk_stage',[fighter%3])
            write('mk_damage',[0,0,95,0] if winner==0 else [95,0,0,0]);run('mk_presented');run('mk_presented');api.frames(5)
            before=num('mk_round_number',2)
            api.command(f'SET_INPUT {winner} 2 240')
            wait_state(1,60);assert num('mk_round_winner')==winner
            # AudioHit uses either player's lane; the diagnostic mk_sfx only
            # reports the priority lane while an effort voice may coexist.
            channels=read('audio_sfx_current',2);active=read('spiram_adpcm_sfx_active',2)
            impact_lanes=[lane for lane in range(2) if active[lane] and channels[lane]==7]
            assert impact_lanes,('Finishing impact channel',fighter,winner,list(channels),list(active))
            check_bars();damage=read('mk_damage',4);positions=read('mk_x',2)
            # Neither player can move or add damage after the finishing contact.
            api.command(f'SET_INPUT {1-winner} 640 120');api.frames(8)
            assert read('mk_damage',4)==damage and read('mk_x',2)==positions
            api.command(f'CLEAR_INPUT {1-winner}')
            wait_state(2,100);run('mk_presented')
            assert num('mk_sfx')==18+fighter,('wrong winner clip',fighter,winner,num('mk_sfx'))
            assert meta['clips'][18+fighter]['name']=='wins-'+graphics['fighters'][fighter]
            check_bars()
            cue=num('mk_banner_shown');slide=num('mk_slide_shown')
            if cue:
                offset=graphics['banner_offsets'][cue-1]
                raw=np.frombuffer(pack[offset:offset+1536],np.uint8).reshape(24,64)
                mask=np.stack((raw>>4,raw&15),axis=-1).reshape(24,128)!=0
                raw=np.frombuffer(api.combat_framebuffer(sym)[52*80:76*80],np.uint8).reshape(24,80)
                pixels=np.stack((raw>>4,raw&15),axis=-1).reshape(24,160)
                for y in range(24):
                    x=16+(slide if y%2 else -slide);lo=max(0,x);hi=min(160,x+128)
                    if hi>lo:assert np.all(pixels[y,lo:hi][mask[y,lo-x:hi-x]]==graphics['blood_color_index']),'winner text must use bright blood red'
            if fighter==6 and winner==0:
                # RUN_TO pauses before the desktop renderer refreshes. Decode
                # the published framebuffer instead of capturing a stale window.
                packed=np.frombuffer(api.combat_framebuffer(sym),np.uint8).reshape(128,80)
                pixels=np.stack((packed>>4,packed&15),axis=-1).reshape(128,160)
                pal=np.frombuffer(pack[:16],np.uint8).astype(int)
                colors=np.stack(((pal&7)*255//7,((pal>>3)&7)*255//7,(pal>>6)*85),axis=-1).astype(np.uint8)
                Image.fromarray(colors[pixels]).resize((640,512),Image.Resampling.NEAREST).save(OUT/'round-winner.png')
            if fighter==0 and winner==0:
                api.command('SET_INPUT 1 8 4');api.frames(8);assert num('mk_paused')==1
                frozen=read('mk_round_tick',2)+read('mk_round_state')+read('mk_damage',4)
                api.frames(150);assert frozen==read('mk_round_tick',2)+read('mk_round_state')+read('mk_damage',4)
                api.command('SET_INPUT 1 1 4');api.frames(10);assert num('mk_paused')==0
                api.command('CLEAR_INPUT 1')
            # Keep attack held through reset; it must not become a new edge.
            api.command(f'SET_INPUT {winner} 2 240')
            wait_state(0,520)
            assert num('mk_round_number',2)==before+1
            assert read('mk_damage',4)==bytes(4) and read('mk_action',2)==bytes(2)
            assert read('mk_x',2)==bytes([16,96]) and num('mk_sfx')==255
            check_bars();api.frames(8);assert read('mk_action',2)==bytes(2)
            assert num('mk_audio_underflows')==0 and num('walk_missed')==0
            cases.append(dict(fighter=fighter,winner=winner,clip=18+fighter,finishing_impact_lanes=impact_lanes))
            clear();api.frames(5)
        print(graphics['fighters'][fighter]+' KO/winner/reset passed',flush=True)
    write('mk_round_wins',[0,0]);write('mk_fighter',[1,1]);write('mk_x',[44,72]);write('mk_damage',[95,0,95,0]);api.frames(5)
    # Keep both attacks held across a drawing update; a four-field test pulse
    # can expire between input samples when the renderer is busy.
    # Direct blows no longer trade (see check_simultaneous_hits), so each
    # fighter's knife reaches the other on the same field.
    api.command('SET_INPUT 0 2 60');api.command('SET_INPUT 1 2 60')
    run('mk_simulated')
    write('mk_action',[0,0]);write('mk_projectile_age',[12,12]);write('mk_projectile_flip',[0,1]);write('mk_projectile_x',list((74).to_bytes(2,'little')+(42).to_bytes(2,'little')));write('mk_projectile',[2,2])
    wait_state(1,60);assert num('mk_round_winner')==255
    assert all(v>=100 for v in np.frombuffer(read('mk_damage',4),'<u2'));check_bars()
    clear();wait_state(2,100);assert num('mk_sfx')<18 or num('mk_sfx')==255
    check_bars();wait_state(0,520);check_bars()
    assert read('mk_damage',4)==bytes(4) and read('mk_x',2)==bytes([16,96])
    assert num('walk_missed')==0 and num('mk_audio_underflows')==0
    report.update(passed=True,cases=cases,double_ko=True,
                  health_and_result_pixels=True,automatic_reset=True,
                  audio_underflows=0,missed_video_deadlines=0)
    if cases:report.update(held_attack_reset=True,ko_input_lock=True,pause_round_end=True)
finally:
    if api:api.close()
    if proc and proc.poll() is None:proc.terminate();proc.wait(timeout=10)
    (RUN/'MORTALK1.UZE').unlink(missing_ok=True)
    (OUT/('double-round-checks.json' if '--double-only' in sys.argv else 'round-checks.json')).write_text(json.dumps(report,indent=2))
print(json.dumps(report,indent=2))
