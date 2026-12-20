"""Boot the shipping CONTRA.UZE and check every way into and out of level 2:
from the menu, after Jungle (lives and weapon carried), game over, retry, clear."""
import ctypes as C,json,os,random,shutil,socket,subprocess,time
from pathlib import Path
from emulator_api import Api
from build_jungle import UZEBOX
from gameplay_types import Game
R=Path(__file__).resolve().parents[1];O=R/'build/jungle'
UP,DOWN,START,SELECT,RIGHT,LEFT=16,32,8,4,128,64
def syms(p):return {f[-1]:int(f[0],16)&0xffff for l in p.read_text().splitlines() if len(f:=l.split())==3}
L,J,B=(syms(O/p) for p in('launcher/LAUNCHER.sym','CONTRA.sym','base/BASE.sym'))
lbin,jbin,bbin=((O/p).read_bytes() for p in('launcher/LAUNCHER.bin','CONTRA.bin','base/BASE.bin'))
d=O/'bundle-base-emulator';shutil.rmtree(d,ignore_errors=True);d.mkdir();shutil.copy2(R/'default/CONTRA.UZE',d/'CONTRA.UZE')
with socket.socket() as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
(d/'config.cfg').write_text('RenderPath=3\nSpiRamPagesMode=3\nFrameRateLimiter=0\nResidentBootloader=1\n')
p=subprocess.Popen([os.environ.get('CUZEBOX',str(UZEBOX/'tools/CUzeboxEX/cuzebox')),'--headless','--paused','--unthrottled','--api-port',str(port),'--data-dir',str(d/'user'),str(d/'CONTRA.UZE')],cwd=d,env={**os.environ,'SDL_VIDEODRIVER':'dummy','SDL_AUDIODRIVER':'dummy'},stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
try:
    for _ in range(200):
        try:a=Api(port);break
        except OSError:time.sleep(.05)
    ram=lambda s,n,k=1:int.from_bytes(a.memory('SRAM',s[n],k),'little')
    flash=lambda b:a.memory('FLASH',0,256)==b[:256] and a.memory('FLASH',len(b)-256,256)==b[-256:]
    def pad(v):a.command(f'SET_INPUT 0 {v} 65535')
    def press(v):pad(v);a.frames(6);pad(0);a.frames(8)
    def until(what,f,limit=4000):
        for n in range(0,limit,10):
            if f():return n
            a.frames(10)
        a.screenshot(d/'timeout.png');raise AssertionError(('timeout',what,a.command('READ_REGS')))
    def in_launcher():return flash(lbin) and ram(L,'launcher_ready')==1
    def in_base():return flash(bbin) and ram(B,'playing')==1 and ram(B,'video_ready')==1 and ram(B,'base_presented',2)>20
    def poke(s,n,v,o=0):a.command(f'WRITE_MEM SRAM {s[n]+o} {v}')
    P=47;LIVES,OVER,WEAPON=6,7,22
    player=lambda i:a.memory('SRAM',B['nes_P']+i*P,P)
    a.command('LOAD_ROM WAIT '+str(d/'CONTRA.UZE'));until('launcher',in_launcher);a.frames(5);a.screenshot(d/'menu1.png')
    for two in(0,1):
        if two:press(DOWN);assert ram(L,'choice')==1
        if not ram(L,'level'):press(RIGHT)
        assert ram(L,'level')==1;a.screenshot(d/f'menu-{two}.png');press(START);n=until('base',in_base)
        q=[player(i) for i in(0,1)];print('menu to base: fields',n,'two',two,'lives',[v[LIVES] for v in q],'over',[v[OVER] for v in q],'mode',ram(B,'nes_022'))
        assert q[0][LIVES]==2 and q[1][OVER]==(0 if two else 1)
        a.frames(200);a.screenshot(d/f'base-{two}.png')
        pad(START|SELECT);a.frames(6);pad(0);until('launcher again',in_launcher);a.frames(4);assert ram(L,'level')==1 and ram(L,'choice')==two
    # Jungle, declared cleared, two players with their own lives and weapons
    press(LEFT);assert ram(L,'level')==0;press(START)
    until('jungle',lambda:flash(jbin) and ram(J,'runtime_mode')==1 and ram(J,'video_ready')==1 and ram(J,'jungle_loading')==0);a.frames(120)
    g=J['jungle_game']
    for f,v in((Game.lives,4),(Game.lives2,1)):a.command(f'WRITE_MEM SRAM {g+f.offset} {v}')
    T=type(Game().player)
    for o,w,r in((0,3,1),(Game.player2.offset,4,0)):
        a.command(f'WRITE_MEM SRAM {g+o+T.weapon.offset} {w}');a.command(f'WRITE_MEM SRAM {g+o+T.rapid.offset} {r}')
    a.command(f'WRITE_MEM SRAM {g+Game.boss_phase.offset} 9')
    n=until('base after jungle',in_base);q=[player(i) for i in(0,1)]
    print('jungle clear to base: fields',n,'lives',[v[LIVES] for v in q],'weapons',[hex(v[WEAPON]) for v in q],'over',[v[OVER] for v in q])
    assert [v[LIVES] for v in q]==[4,1] and [v[WEAPON] for v in q]==[0x13,4] and [v[OVER] for v in q]==[0,0]
    a.frames(150);a.screenshot(d/'base-after-jungle.png')
    # game over and retry: take the lives, let the enemies do the rest
    for i in(0,1):poke(B,'nes_P',0,i*P+LIVES)
    until('one player out',lambda:player(0)[OVER] or player(1)[OVER],20000);a.frames(8);a.screenshot(d/'hud-over.png')
    until('game over',lambda:ram(B,'playing')==2,20000);a.frames(20);a.screenshot(d/'over.png')
    press(START);until('retry',in_base);assert player(0)[LIVES]==2 and player(1)[OVER]==0 and ram(B,'nes_064')==0;a.frames(60);a.screenshot(d/'retry.png')
    poke(B,'nes_02c',5);until('clear',lambda:ram(B,'playing')==2);a.frames(20);a.screenshot(d/'clear.png');press(START);until('menu after clear',in_launcher)
    a.frames(5);assert ram(L,'level')==1;a.screenshot(d/'menu-after.png');print('passed')
finally:
    try:a.command('QUIT')
    except Exception:pass
    p.terminate();p.wait(timeout=5)
