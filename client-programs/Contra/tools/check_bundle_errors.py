"""Launcher messages: no Bootloader 5 in flash, and a renamed game file."""
import os,shutil,socket,subprocess,time
from pathlib import Path
from emulator_api import Api
from build_jungle import UZEBOX
R=Path(__file__).resolve().parents[1];O=R/'build/jungle'
sym={f[-1]:int(f[0],16) for l in (O/'launcher/LAUNCHER.sym').read_text().splitlines() if len(f:=l.split())==3}
exe=os.environ.get('CUZEBOX',str(UZEBOX/'tools/CUzeboxEX/cuzebox'))
for name,resident,rom,want in (('no-bootloader',0,'LAUNCHER.hex',1),('renamed',1,'GAME.UZE',4)):
    d=O/('bundle-error-'+name);shutil.rmtree(d,ignore_errors=True);d.mkdir();shutil.copy2(R/'default/CONTRA.UZE' if rom.endswith('UZE') else O/'launcher/LAUNCHER.hex',d/rom)
    (d/'config.cfg').write_text(f'RenderPath=3\nSpiRamPagesMode=3\nFrameRateLimiter=0\nResidentBootloader={resident}\n')
    with socket.socket() as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
    p=subprocess.Popen([exe,'--headless','--paused','--unthrottled','--api-port',str(port),'--data-dir',str(d/'user-data'),str(d/rom)],cwd=d,env={**os.environ,'SDL_VIDEODRIVER':'dummy','SDL_AUDIODRIVER':'dummy'},stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
    try:
        for _ in range(200):
            try:a=Api(port);break
            except OSError:assert p.poll() is None;time.sleep(.05)
        a.command('LOAD_ROM WAIT '+str(d/rom));a.frames(300)
        assert a.memory('SRAM',sym['launcher_ready'],1)==b'\1'
        a.command('SET_INPUT 0 8 65535');a.frames(4);a.command('SET_INPUT 0 0 65535');a.frames(300)
        got=a.memory('SRAM',sym['error'],1)[0];a.screenshot(d/'error.png');print(name,'error',got);assert got==want
    finally:p.terminate();p.wait(timeout=5)
print('passed')
