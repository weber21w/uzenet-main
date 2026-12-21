"""Physical SELECT+attack inputs remain normal attacks and keep music audible."""
import hashlib,json,os,socket,subprocess,time
from pathlib import Path
from emulator_api import Api
R=Path(__file__).resolve().parents[1];O=Path(os.environ.get('SFA2_NET_TEST_OUT',R/'build/audio-fifo'));D=O/'production-controls';D.mkdir(exist_ok=True)
rom=D/'SFA2.uze';rom.unlink(missing_ok=True);os.link(O/'SFA2.uze',rom)
sym={p[-1]:int(p[0],16) for line in (O/'SFA2-walk.sym').read_text().splitlines() if len(p:=line.split()) in (3,4)}
assert 'audio_music_muted' not in sym
layout=json.loads((O/'gen-test-layout.json').read_text())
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
    def poke(offset,v):api.command(f'WRITE_MEM SRAM {(sym["game"]+offset)&4095} '+' '.join(map(str,v)))
    def goto(n):api.command('STEP_INTO');api.command(f'RUN_TO {sym[n]//2}');api.wait(180)
    api.combat_boot(sym);goto('walk_presented')
    for slot in (0,1):
        for button in (2,512,1024,1,256,2048):
            api.command('SET_INPUT 0 8 4');goto('GameReset');put('game_mode',[1])
            api.command('SET_INPUT 0 0 2000');api.command('SET_INPUT 1 0 2000');goto('walk_presented')
            while not read('walk_ready'):goto('walk_presented')
            put('game_prefight',[0,0]);put('presentation_mode',[0]);put('presentation_mask',[0]);api.frames(160)
            poke(0,[64,0]);poke(layout['fighter_bytes'],[220,0]);poke(layout['super_offset'],[144,144])
            volume=read('spiram_adpcm_music_volume');assert volume>0
            api.command('STACK_PROBE CLEAR')
            api.command(f'SET_INPUT {slot} {4|button} 12');api.frames(3)
            state=api.memory('SRAM',sym['game'],layout['game_bytes'])
            expected=2 if button in (2,512,1024) else 3
            assert state[slot*layout['fighter_bytes']+2]==expected,(slot,button,state.hex())
            assert state[layout['super_offset']+slot]==144,(slot,button,'meter spent')
            assert read('spiram_adpcm_music_volume')==volume,(slot,button,'SELECT changed music')
            api.command(f'SET_INPUT {slot} 4 10');api.frames(4)
            assert read('spiram_adpcm_music_volume')==volume
            assert not read('audio_music_underruns') and not read('audio_sfx_underruns',2)
            stack=api.command('STACK_PROBE');stack['gap_bytes']=stack['minimum_sp']+1-(sym['__bss_end']&65535)
            assert stack['gap_bytes']>=32,stack
            cases.append(dict(slot=slot,physical_button=button,state=expected,music_volume=volume,meter=144,stack=stack));print(cases[-1],flush=True)
            api.command(f'SET_INPUT {slot} 0 2000')
    report.update(passed=True,cases=cases,minimum_tested_stack_gap=min(v['stack']['gap_bytes'] for v in cases),audio_underruns=0,
        rom_sha256=hashlib.sha256((O/'SFA2.uze').read_bytes()).hexdigest(),code_sha256=hashlib.sha256((O/'SFA2-walk.bin').read_bytes()).hexdigest(),hardware_tested=False)
finally:
    (O/'production-control-avr-checks.json').write_text(json.dumps(report,indent=2)+'\n')
    if api:api.close()
    if proc and proc.poll() is None:proc.terminate();proc.wait(timeout=10)
