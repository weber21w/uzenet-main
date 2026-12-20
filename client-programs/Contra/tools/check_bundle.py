"""Boot the shipping CONTRA.UZE in CUzeBox with the real resident bootloader:
launcher menu -> flash Jungle -> play -> Start+Select -> flash launcher."""
import argparse,ctypes as C,hashlib,json,os,shutil,socket,subprocess,time
from pathlib import Path
from emulator_api import Api
from build_jungle import UZEBOX
from gameplay_types import Game
R=Path(__file__).resolve().parents[1];O=R/'build/jungle'
UP,DOWN,START,SELECT,RIGHT=16,32,8,4,128
def syms(p):return {f[-1]:int(f[0],16) for l in p.read_text().splitlines() if len(f:=l.split())==3}
def main():
    launcher=syms(O/'launcher/LAUNCHER.sym');level=syms(O/'CONTRA.sym')
    lbin=(O/'launcher/LAUNCHER.bin').read_bytes();jbin=(O/'CONTRA.bin').read_bytes()
    d=O/'bundle-emulator';shutil.rmtree(d,ignore_errors=True);d.mkdir()
    shutil.copy2(R/'default/CONTRA.UZE',d/'CONTRA.UZE')
    with socket.socket() as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
    (d/'config.cfg').write_text('RenderPath=3\nSpiRamPagesMode=3\nFrameRateLimiter=0\nResidentBootloader=1\n')
    exe=Path(os.environ.get('CUZEBOX',str(UZEBOX/'tools/CUzeboxEX/cuzebox')))
    with (d/'log.txt').open('w') as log:
        p=subprocess.Popen([str(exe),'--headless','--paused','--unthrottled','--api-port',str(port),'--data-dir',str(d/'user-data'),str(d/'CONTRA.UZE')],cwd=d,env={**os.environ,'SDL_VIDEODRIVER':'dummy','SDL_AUDIODRIVER':'dummy'},stdout=log,stderr=log)
        try:
            for _ in range(200):
                try:a=Api(port);break
                except OSError:assert p.poll() is None;time.sleep(.05)
            def ram(s,n,k=1):return int.from_bytes(a.memory('SRAM',s[n],k),'little')
            def flash(b):return a.memory('FLASH',0,256)==b[:256] and a.memory('FLASH',len(b)-256,256)==b[-256:]
            def pad(v):a.command(f'SET_INPUT 0 {v} 65535')
            def press(v):pad(v);a.frames(4);pad(0);a.frames(4)
            def until(what,f,limit=3000):
                for n in range(0,limit,10):
                    if f():return n
                    a.frames(10)
                a.screenshot(d/'timeout.png')
                raise AssertionError(('timeout',what,a.command('READ_REGS')))
            a.command('LOAD_ROM WAIT '+str(d/'CONTRA.UZE'))
            until('launcher',lambda:flash(lbin) and ram(launcher,'launcher_ready')==1);a.frames(4)
            a.screenshot(d/'launcher.png');report=[]
            for choice in (0,1):
                # The previous choice is kept when a level returns here.
                if choice:press(DOWN)
                press(START)
                n=until('level flashed',lambda:flash(jbin))
                m=until('game running',lambda:ram(level,'runtime_mode')==1 and ram(level,'video_ready')==1 and ram(level,'jungle_loading')==0)
                a.frames(120)
                g=Game.from_buffer_copy(a.memory('SRAM',level['jungle_game'],C.sizeof(Game)))
                assert g.players==choice+1 and not g.paused and g.ticks>60,(g.players,g.paused,g.ticks)
                x=g.player.x;pad(RIGHT);a.frames(60);pad(0)
                g=Game.from_buffer_copy(a.memory('SRAM',level['jungle_game'],C.sizeof(Game)))
                assert g.player.x>x+40;a.screenshot(d/f'level-{choice+1}p.png')
                c={k:ram(level,k,2 if k.startswith('jungle') else 1) for k in ('jungle_fields','jungle_presented','jungle_late_draws','audio_underruns','pcm_underruns','video_misses')}
                assert not any(c[k] for k in ('jungle_late_draws','audio_underruns','pcm_underruns','video_misses')),c
                pad(START|SELECT);a.frames(4);pad(0)
                q=until('launcher again',lambda:flash(lbin) and ram(launcher,'launcher_ready')==1);a.frames(4)
                assert ram(launcher,'choice')==choice,'menu choice'
                report.append(dict(choice=choice,fields_to_flash=n,fields_to_play=m,fields_to_return=q,counters=c))
                a.screenshot(d/f'returned-{choice}.png')
            out=dict(passed=True,uze_sha256=hashlib.sha256((R/'default/CONTRA.UZE').read_bytes()).hexdigest(),runs=report,hardware_tested=False)
            (O/'bundle-checks.json').write_text(json.dumps(out,indent=2)+'\n');print(json.dumps(out,indent=2))
        finally:
            if 'a' in locals():
                try:a.command('QUIT');a.close()
                except Exception:pass
            p.terminate();p.wait(timeout=5)
if __name__=='__main__':main()
