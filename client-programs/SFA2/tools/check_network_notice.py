"""Check the asset-independent desync notice and return to title on real AVR."""
from pathlib import Path
import hashlib,json,os,shutil,socket,subprocess,time
from emulator_api import Api
R=Path(__file__).resolve().parents[1];O=R/'build/audio-fifo';D=R/'build/network-client/notice'
D.mkdir(exist_ok=True);rom=D/'SFA2.uze';shutil.copy2(O/'SFA2.uze',rom)
sym={p[-1]:int(p[0],16) for l in (O/'SFA2-walk.sym').read_text().splitlines() if len(p:=l.split()) in (3,4)}
with socket.socket() as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
(D/'config.cfg').write_text(f'ApiServer=1\nApiServerPort={port}\nRenderPath=3\nFrameRateLimiter=0\nSpiRamPagesMode=8\nAudioMasterVolume=0\n')
a=None
with (D/'emulator.log').open('w') as log:
    proc=subprocess.Popen([str(R/'build/network-stack/emulator/cuzebox'),str(rom)],cwd=D,
        env={**os.environ,'SDL_VIDEODRIVER':'dummy','SDL_AUDIODRIVER':'dummy'},stdout=log,stderr=log)
    try:
        for _ in range(150):
            try:a=Api(port,False);break
            except OSError:time.sleep(.1)
        assert a;a.combat_boot(sym)
        a.command(f'RUN_TO {sym["walk_presented"]//2}');a.wait()
        a.command(f'WRITE_MEM SRAM {sym["network"]&4095} 6 0 6')
        a.command(f'WRITE_MEM SRAM {sym["game_net_hold"]&4095} 128')
        a.command('STEP_INTO');a.command(f'RUN_TO {sym["NetworkError"]//2}');a.wait()
        a.command('STEP_INTO')
        observations=[]
        for batch in range(40):
            a.frames(10)
            regs=a.command('READ_REGS')
            state={n:list(a.memory('SRAM',sym[n],3 if n=='network' else 1)) for n in
                ('network','game_menu','walk_error','render_lines_count','first_render_line','sync_phase','sync_pulse')}
            observations.append(dict(fields=(batch+1)*10,pc=regs['pc'],state=state))
            print(observations[-1],flush=True)
            if batch==2:a.screenshot(D/'desync.png')
            if state['network'][0]==0:break
        assert state['network'][0]==0,observations[-1]
        (O/'network-notice-checks.json').write_text(json.dumps(dict(passed=True,
            rom_sha256=hashlib.sha256(rom.read_bytes()).hexdigest(),observations=observations),indent=2)+'\n')
    finally:
        if a:
            try:a.command('QUIT');a.close()
            except Exception:pass
        try:proc.wait(timeout=3)
        except subprocess.TimeoutExpired:proc.terminate();proc.wait()
