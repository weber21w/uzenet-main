"""Exercise the 30-second idle attract mode through the real AVR frontend."""
from pathlib import Path
import hashlib,json,re,shutil,socket,subprocess,sys,time

R=Path(__file__).resolve().parents[1];out=R/'build/attract-native-30';out.mkdir(exist_ok=True)
sys.path.insert(0,str(R.parent/'SFA2/tools'));from emulator_api import Api
for n in ('BARBARIN.UZE','Barbarian.sym'):shutil.copy2(R/'default'/n,out/n)
symbols={v[-1]:int(v[0],16)&65535 for line in (out/'Barbarian.sym').read_text().splitlines() if len(v:=line.split())==3}
state=re.search(r'typedef struct\{\s*/\* Keep hot fields.*?\} BarbarianState;',(R/'Barbarian.h').read_text(),re.S)[0]
fields={};size=0
for kind,name in re.findall(r'\b(s8|s16|u16|s32)\s+(\w+)\s*;',state):
    n={'s8':1,'s16':2,'u16':2,'s32':4}[kind];fields[name]=(size,n);size+=n
source=(R/'Barbarian.c').read_text()
assert 'g->temps >= 1500' in source and 'Advance five simulation steps per six 60 Hz video fields' in (R/'barbarian_clock.h').read_text()
(out/'config.cfg').write_text('SpiRamPagesMode=3\nResidentBootloader=0\nFrameRateLimiter=0\n')
with socket.socket() as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
startup=subprocess.STARTUPINFO();startup.dwFlags|=subprocess.STARTF_USESHOWWINDOW;startup.wShowWindow=0
proc=subprocess.Popen([str(R.parent/'SFA2/default/cuzebox.exe'),'--headless','--paused','--config',str(out/'config.cfg'),
 '--api-port',str(port),str(out/'BARBARIN.UZE')],cwd=out,startupinfo=startup,stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
api=None;report={'passed':False,'rom_sha256':hashlib.sha256((out/'BARBARIN.UZE').read_bytes()).hexdigest()}
try:
    for _ in range(100):
        try:api=Api(port);break
        except OSError:time.sleep(.1)
    assert api
    def read(n,count=1):return int.from_bytes(api.memory('SRAM',symbols[n],count),'little')
    def write(n,v,count=1):api.command(f'WRITE_MEM SRAM {symbols[n]} '+' '.join(map(str,v.to_bytes(count,'little'))))
    def field(n):
        at,n=fields[n];return int.from_bytes(api.memory('SRAM',symbols['barb']+at,n),'little')
    def set_field(n,v):
        at,count=fields[n];api.command(f'WRITE_MEM SRAM {symbols["barb"]+at} '+' '.join(map(str,v.to_bytes(count,'little'))))
    def pad(player,buttons):api.command(f'SET_INPUT {player} {buttons} 20000')
    def tap(button,player=0):pad(player,0);api.frames(2);pad(player,button);api.frames(20);pad(player,0);api.frames(2)
    def run(n):api.command('STEP_INTO');api.command(f'RUN_TO {symbols[n]//2}');api.wait()
    def title():
        for _ in range(30):
            if read('barbFrontend')==2 and field('GOTOU')==100:return
            api.frames(4)
        raise AssertionError({'frontend':read('barbFrontend'),'jump':field('GOTOU')})
    def demo():
        observed={'frontend':read('barbFrontend'),**{n:field(n) for n in ('demo','IA','partie','GOTOU','temps','frame')}}
        assert observed['frontend']==0 and observed['demo']==1 and observed['IA']==4 and observed['partie']==1,observed
    def start_demo():
        for _ in range(30):
            if read('barbFrontend')==0:demo();return
            api.frames(4)
        demo()
    # Hold P2 Up during asset staging, then verify it prevents idle entry.
    pad(1,16);api.frames(600);title();api.screenshot(out/'title.png')
    api.frames(300);title();assert field('temps')<=1
    run('BarbarianReadInput');start=field('frame');pad(1,0)
    waited=None
    for elapsed in range(1,1805):
        api.frames(1)
        if field('GOTOU')!=100:
            waited=elapsed;break
    assert waited is not None and 1798<=waited<=1802,waited
    ticks=(field('frame')-start)&65535;assert ticks==1500,ticks
    start_demo()
    assert read('barbScene')==2 and read('barbNetwork')==0
    before=(field('xA'),field('xB'),field('joueurA'),field('joueurB'))
    actions=set();poses=set()
    for _ in range(24):
        api.frames(15);demo()
        actions.add((field('joueurA'),field('joueurB')));poses.add((field('spriteA'),field('spriteB')))
    assert len(actions)>=3 and len(poses)>=3,(actions,poses,before)
    api.screenshot(out/'demonstration.png')
    report.update(idle_fields=waited,idle_ticks=ticks,idle_seconds=waited*1820*262/28636360,
                  title_activity_resets_wait=True,original_demo_ai=True,distinct_action_pairs=len(actions))
    print('30-second title delay and live demo AI pass',flush=True)
    # Every physical bit, including join chords, must leave demo without
    # starting a match, opening pause, or connecting. Accelerate only later
    # repetitions to the last original title tick after the full timing test.
    exits=[]
    for player in (0,1):
        for buttons in (1,2,4,8,16,32,64,128,12,255):
            if read('barbFrontend')!=0:
                title();run('BarbarianReadInput');set_field('temps',1499);start_demo()
            pad(player,buttons);api.frames(20);title()
            assert read('barbNetwork')==0 and read('pauseState')==0,(player,buttons,read('barbNetwork'),read('pauseState'))
            api.frames(10);title() # The same held press remains consumed.
            pad(player,0);api.frames(2);exits.append({'player':player,'buttons':buttons})
    report['demo_exit_cases']=exits
    # Exercise the natural source round-return label through the real loop.
    run('BarbarianReadInput');set_field('temps',1499);start_demo()
    run('BarbarianReadInput');set_field('GOTOU',100);set_field('temps',0);api.frames(20);title()
    report['natural_demo_return_to_title']=True
    # Controls remain readable indefinitely; returning starts a fresh wait.
    for _ in range(3):tap(32)
    assert read('menuChoice')==3
    tap(1);assert read('barbFrontend')==6
    frozen=api.memory('SRAM',symbols['barb'],size);api.frames(360)
    assert read('barbFrontend')==6 and api.memory('SRAM',symbols['barb'],size)==frozen
    tap(2);title();assert field('temps')<30
    report['controls_never_attract']=True
    # Start a real game from the title and leave B/Y as original fire actions.
    tap(32);assert read('menuChoice')==0
    tap(1);assert read('barbFrontend')==0 and field('demo')==0 and field('IA')==0
    tap(8);assert read('barbFrontend')==7
    frozen=api.memory('SRAM',symbols['barb'],size);api.frames(360)
    assert read('barbFrontend')==7 and api.memory('SRAM',symbols['barb'],size)==frozen
    report.update(real_game_starts_with_demo_off=True,pause_never_attract=True)
    assert not read('walk_missed') and not read('audio_music_underruns')
    assert api.memory('SRAM',symbols['audio_sfx_underruns'],2)==b'\0\0'
    report.update(passed=True,music_underruns=0,effects_underruns=[0,0],raster_misses=0)
finally:
    (out/'results.json').write_text(json.dumps(report,indent=2)+'\n')
    if api:api.close()
    proc.terminate();proc.wait(timeout=10)
print(json.dumps(report,indent=2))
