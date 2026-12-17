#!/usr/bin/env python3
"""Play one solo game in headless CUzeBoxEX through its API.

Usage: play_cuzebox.py [seed] [--shots DIR]
Checks menus, saved difficulty, update pacing, pause, results and rematch.
"""
import os,random,re,shutil,socket,subprocess,sys,tempfile,time
from pathlib import Path
from emulator_smoke import EMU,ROOT,WORK,build
sys.path.insert(0,str(EMU/'tools'))
from cuzebox_api import CUzeBoxApi
args=sys.argv[1:];shots=None
if '--shots' in args:
    i=args.index('--shots');shots=Path(args[i+1]).resolve();shots.mkdir(parents=True,exist_ok=True);del args[i:i+2]
limit=90000
if '--fields' in args:i=args.index('--fields');limit=int(args[i+1]);del args[i:i+2]
random.seed(int(args[0]) if args else 3)
build()
L={k:int(v) for k,v in re.findall(r'#define (\w+) (\d+)u',(WORK/'layout.h').read_text())}
B=dict(B=1,Y=2,START=8,UP=16,DOWN=32,LEFT=64,RIGHT=128,A=256,X=512,R=2048)
G=L['ENG_ADDR']

with tempfile.TemporaryDirectory(prefix='baseball-cuzebox-') as directory:
    shutil.copy(ROOT/'dist/ArduBaseball.uze',directory)
    (Path(directory)/'config.cfg').write_text('ApiServer=0\nFrameRateLimiter=0\n')
    with socket.socket() as probe:probe.bind(('127.0.0.1',0));port=probe.getsockname()[1]
    process=subprocess.Popen([str(EMU/'cuzebox'),'--headless','--paused','--unthrottled','--api-port',str(port)],cwd=directory,stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
    api=CUzeBoxApi(port=port)
    def command(text):
        reply=api.command(text);assert reply.get('ok'),(text,reply);return reply
    def memory(at,n=1):
        reply=command(f'READ_MEM SRAM {at} {n}');data=reply.get('data') or reply.get('bytes') or reply.get('values')
        return data if isinstance(data,list) else list(bytes.fromhex(data))
    def run(frames,mask=0):
        command(f'SET_INPUT 0 {mask} {frames}');command(f'RUN_FRAMES {frames}')
        while True:
            state=api.get_state()
            if int(state['paused']) and not int(state['run_frames_remaining']):return
    def press(*keys):
        for key in keys:run(8,B[key]);run(16)
    taken={}
    def shot(name,key=None):
        if shots and (key or name) not in taken:
            taken[key or name]=1;command(f'SCREENSHOT {shots}/{len(taken):02d}_{name}.png')
    def game():return memory(G+L['GAMESTATE'])[0]
    try:
        api.wait_ready(15);command(f'LOAD_ROM WAIT {directory}/ArduBaseball.uze')
        run(400);assert game()==0;shot('menu') # The boot loader runs first.
        settings=G+L['SETTINGS'];before=memory(settings,5)
        press('DOWN','DOWN','DOWN','B','DOWN','B','A');after=memory(settings,5)
        command('RESET');run(400);kept=memory(settings,5)
        assert before[1]!=after[1]==kept[1],(before,after,kept)
        press('B');assert game()==1
        fields=0;last=None;gaps={};since=0;counts={0:0,1:0,2:0,3:0};phase=-1;paused=False;steals=[0,0];picks=0;stealing=False
        def step(mask,n):
            # Time the first minutes field by field; the AVR soak test covers the rest.
            global last,since,fields
            if fields>4000:run(n,mask);fields+=n;return
            for _ in range(n):
                run(1,mask);fields+=1;since+=1
                frame=memory(G+L['FRAMECOUNT'],2)
                if frame!=last and game()==1:
                    if last is not None:gaps[since]=gaps.get(since,0)+1
                    last=frame;since=0
        while fields<limit and game()==1:
            b=memory(L['BASEBALL'],L['BASEBALL_SIZE'])
            v=lambda k:b[L['BB_'+k]]
            s=lambda k:v(k)-256*(v(k)>127)
            ticks=v('TICKS')|b[L['BB_TICKS']+1]<<8;batting=not v('HALF')&1;p=v('PHASE')
            if p!=phase:
                phase=p;counts[p]=counts.get(p,0)+1
                if p==0:
                    wind=random.randint(8,24);late=random.choice([0,0,0,-1,1,-3]);goal=random.randint(-9,9),random.randint(-9,9)
                    kind=random.choice('BXY');bunt=random.random()<.08;steal=random.random()<.4;wrong=random.randint(-3,3),random.randint(-3,3)
            runs=[b[L['BB_RUNNER']+2*n]|b[L['BB_RUNNER']+2*n+1]<<8 for n in range(4)];thief=any(v('BASES')>>n-1&1 and runs[n]&255 for n in (1,2))
            shot(f'{"bat" if batting else "field"}_phase{p}_t{ticks}',(p,batting,v('SWING'),v('CLOSE'),ticks//6 if p==1 else ticks//15 if p==2 else 0,v('WIND')//8,thief) if len(taken)<70 else 1)
            if not paused and p==2 and ticks>5:
                paused=True;press('START');assert game()==4;shot('paused');press('START');assert game()==1;last=None;continue
            toward=lambda x,gx,y,gy:(B['RIGHT'] if x<gx else B['LEFT'] if x>gx else 0)|(B['DOWN'] if y<gy else B['UP'] if y>gy else 0)
            mask=0
            if thief and p<2:steals[batting]+=not stealing
            stealing=thief and p<2
            if batting and p==0 and v('WIND')==4 and steal:mask=1024
            elif batting and p==1:
                if ticks>8:mask=toward(s('BAT_X'),s('AIM')+s('BEND')+wrong[0],s('BAT_Y'),s('AIM_Y')+wrong[1])
                if bunt and ticks>=6:mask|=B['Y']
                elif not bunt and ticks==v('PITCH_LENGTH')-4+late:mask|=B[random.choice('BBX')]
            elif batting and p==2 and v('OWNER')==255:mask=B['A']
            elif not batting and p==0:
                mask=toward(s('AIM'),goal[0],s('AIM_Y'),goal[1])
                if thief and not v('WIND') and ticks%8<4:mask=B['A'];picks+=1
                elif ticks>32 and v('WIND')<wind:mask|=B[kind]
            elif not batting and p==2 and v('OWNER')!=255 and ticks%12<3:mask=B['A']
            step(mask,2)
        if limit<90000:print('stopped after',fields,'fields');sys.exit()
        assert game()==3,('unfinished',fields)
        score=[memory(G+L['TEAMS']+i*L['TEAM_SIZE']+L['SCORE'])[0] for i in (0,1)]
        run(30);shot('results');press('R');shot('stats')
        press('B');assert game()==2;press('B');run(240);assert game()==1
        assert set(gaps)=={2},gaps
        print(f'PASS CUzeBoxEX solo game: {score[0]}-{score[1]}, pitches={counts[1]} plays={counts[2]} steals={steals[True]}+{steals[False]}, {gaps[2]} timed updates all two fields apart, difficulty saved, pause and rematch work')
    finally:
        try:api.command('QUIT')
        except Exception:pass
        time.sleep(.5)
        if process.poll() is None:process.terminate()
