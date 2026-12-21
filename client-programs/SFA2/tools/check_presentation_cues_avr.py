"""Check pose-timed intro calls through actual AVR presentation and audio code."""
import hashlib,json,os,socket,subprocess,time
from pathlib import Path
from emulator_api import Api
R=Path(__file__).resolve().parents[1];O=Path(os.environ['SFA2_NET_TEST_OUT']);D=O/'intro-cues';D.mkdir(exist_ok=True)
rom=D/'SFA2.uze';rom.unlink(missing_ok=True);os.link(O/'SFA2.uze',rom)
m=json.loads((O/'assets.json').read_text());sym={p[-1]:int(p[0],16) for line in (O/'SFA2-walk.sym').read_text().splitlines() if len(p:=line.split()) in (3,4)}
with socket.socket() as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
(D/'config.cfg').write_text(f'ApiServer=1\nApiServerPort={port}\nRenderPath=3\nFrameRateLimiter=0\nSpiRamPagesMode=8\n')
proc=None;api=None;report=dict(passed=False);cases=[]
try:
    proc=subprocess.Popen([os.environ['CUZEBOX'],str(rom)],cwd=D,stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL,
        env=dict(os.environ,SDL_VIDEODRIVER='dummy',SDL_AUDIODRIVER='dummy'))
    for _ in range(150):
        try:api=Api(port,False);break
        except OSError:time.sleep(.1)
    assert api
    def read(n,k=1):return int.from_bytes(api.memory('SRAM',sym[n],k),'little')
    def put(n,v):api.command(f'WRITE_MEM SRAM {sym[n]&4095} '+' '.join(map(str,v)))
    def goto(n,timeout=180):api.command('STEP_INTO');api.command(f'RUN_TO {sym[n]//2}');api.wait(timeout)
    api.combat_boot(sym);goto('walk_presented')
    for ids in ((15,13),(13,15)):
        api.command('SET_INPUT 0 8 4');goto('GameReset');put('game_player',[ids[0]]);put('game_opponent',[ids[1]]);put('game_mode',[1])
        api.command('SET_INPUT 0 0 2000');api.command('SET_INPUT 1 0 2000');goto('AudioGameEvents')
        api.command('STACK_PROBE CLEAR');seen=[0,0];onsets=[]
        for tick in range(180):
            voices=list(api.memory('SRAM',sym['game_voice'],2));poses=api.memory('SRAM',sym['presentation_pose'],4)
            pending=[]
            for slot,identity in enumerate(ids):
                if voices[slot]==10:
                    expected_pose=m['fighter_registry'][identity][0]+(23 if identity==15 else 24)
                    actual_pose=int.from_bytes(poses[slot*2:slot*2+2],'little')
                    assert actual_pose==expected_pose,(ids,tick,slot,actual_pose,expected_pose)
                    assert read('presentation_mode')==1
                    seen[slot]+=1;pending.append((slot,m['audio_voice_ids'][identity][10]))
                    onsets.append(dict(slot=slot,identity=identity,callback=tick,pose=actual_pose))
            goto('AudioTick')
            for slot,cid in pending:assert api.memory('SRAM',sym['voice_request']+slot,1)[0]==cid,(slot,'voice was not queued')
            goto('walk_presented')
            for slot,cid in pending:
                assert api.memory('SRAM',sym['audio_sfx_current']+slot,1)[0]==cid,(slot,'wrong clip')
                assert api.memory('SRAM',sym['spiram_adpcm_sfx_active']+slot,1)[0],(slot,'clip inactive')
            goto('AudioGameEvents')
        assert seen==[1,1],(ids,seen,onsets)
        assert not read('audio_sfx_underruns',2) and not read('audio_music_underruns')
        stack=api.command('STACK_PROBE');stack['gap_bytes']=stack['minimum_sp']+1-(sym['__bss_end']&65535)
        assert stack['gap_bytes']>=32,stack
        cases.append(dict(fighters=ids,onsets=onsets,stack=stack));print(cases[-1],flush=True)
    report.update(passed=True,cases=cases,minimum_tested_stack_gap=min(v['stack']['gap_bytes'] for v in cases),audio_underruns=0,
        rom_sha256=hashlib.sha256((O/'SFA2.uze').read_bytes()).hexdigest(),code_sha256=hashlib.sha256((O/'SFA2-walk.bin').read_bytes()).hexdigest(),hardware_tested=False)
finally:
    (O/'presentation-cue-avr-checks.json').write_text(json.dumps(report,indent=2)+'\n')
    if api:api.close()
    if proc and proc.poll() is None:proc.terminate();proc.wait(timeout=10)
