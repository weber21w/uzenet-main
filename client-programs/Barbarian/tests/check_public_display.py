"""Exercise fatal hits, wounds, corpse cleanup and raster timing in both AVR editions."""
from pathlib import Path
import argparse,hashlib,json,os,re,socket,subprocess,sys,time
R=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser()
p.add_argument('--editions',type=Path,default=R/'default/editions')
p.add_argument('--emulator',type=Path,default=Path('/home/datastream/dev/cuzebox-ex/cuzebox'))
p.add_argument('--output',type=Path)
a=p.parse_args();out=a.output or R/'build/public-display-native';out.mkdir(parents=True,exist_ok=True)
sys.path.insert(0,str(R.parent/'SFA2/tools'));from emulator_api import Api
header=(R/'Barbarian.h').read_text()
state=re.search(r'typedef struct\{\s*/\* Keep hot fields.*?\} BarbarianState;',header,re.S)[0]
fields={};size=0
for t,n in re.findall(r'\b(s8|s16|u16|s32)\s+(\w+)\s*;',state):
    c={'s8':1,'s16':2,'u16':2,'s32':4}[t];fields[n]=(size,c);size+=c
sprites={n:int(v) for n,v in re.findall(r'^#define\s+(SPR_\w+)\s+(\d+)',(R/'data/sprite-defs.inc').read_text(),re.M)}
layout=json.loads((R/'data/platform-layout.json').read_text())
background=next(r['address'] for r in layout['regions'] if r['name']=='background')
reports={}
for edition in ('public','original'):
    public=edition=='public';romdir=a.editions/edition;work=out/edition;work.mkdir(exist_ok=True)
    rom_name='BARBCENS.UZE' if (romdir/'BARBCENS.UZE').exists() else 'BARBARIN.UZE'
    # Preserve the filename compiled into this edition's SD reader.
    (work/rom_name).write_bytes((romdir/rom_name).read_bytes())
    sym={v[-1]:int(v[0],16) for line in (romdir/'Barbarian.sym').read_text().splitlines() if len(v:=line.split())==3}
    sym['BloodUpdate']=next(v for n,v in sym.items() if n.startswith('BloodUpdate'))
    with socket.socket() as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
    (work/'config.cfg').write_text('SpiRamPagesMode=3\nResidentBootloader=0\nFrameRateLimiter=0\n')
    startup=None
    if sys.platform=='win32':
        startup=subprocess.STARTUPINFO();startup.dwFlags|=subprocess.STARTF_USESHOWWINDOW;startup.wShowWindow=0
    env=dict(os.environ,SDL_VIDEODRIVER='dummy',SDL_AUDIODRIVER='dummy')
    proc=subprocess.Popen([str(a.emulator.resolve()),'--headless','--paused','--config',str((work/'config.cfg').resolve()),'--api-port',str(port),str((work/rom_name).resolve())],cwd=work,env=env,startupinfo=startup,stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
    api=None;cases=[]
    try:
        for _ in range(100):
            try:api=Api(port);break
            except OSError:time.sleep(.1)
        assert api
        def run(n):
            api.command('STEP_INTO');api.command(f'RUN_TO {sym[n]//2}');api.wait()
        def val(n,c=1):return int.from_bytes(api.memory('SRAM',sym[n],c),'little')
        def write(n,v,c=1):api.command(f'WRITE_MEM SRAM {sym[n]&4095} '+' '.join(map(str,v.to_bytes(c,'little'))))
        def fixture(**changes):
            values=dict(frame=2000,temps=100,reftemps=100,reftempsB=100,chrono=100,chronometre=45,partie=2,jeu=1,
                xA=12,xB=25,yFA=15,yFB=15,yTA=16,yTB=16,yMA=18,yMB=18,yGA=20,yGB=20,
                vieA=12,vieB=12,sens=6,Aoccupe=1,Boccupe=1,randSeed=1234,spriteA=5,spriteB=5,lancerfin=1,distance=13,xSPRt=400)
            values.update(changes);data=bytearray(size)
            for n,v in values.items():
                at,c=fields[n];data[at:at+c]=int(v).to_bytes(c,'little',signed=v<0)
            api.command(f'WRITE_MEM SRAM {sym["barb"]&4095} '+' '.join(map(str,data)))
        def field(n):
            at,c=fields[n];return int.from_bytes(api.memory('SRAM',sym['barb']+at,c),'little')
        api.frames(600);write('barbFrontend',0)
        run('BarbarianTick');fixture(GOTOU=8,decorS=2);run('BarbarianReadInput')
        # Both victims and strike orientations, and ordinary lethal/nonlethal hits.
        for victim in (0,1):
            side='B' if victim else 'A';other='A' if victim else 'B'
            for reverse in (0,1):
                for attack,life in [('fatal',12),('sword',12),('sword',1),('kick',1)]:
                    run('BarbarianLogicPostB' if victim else 'BarbarianLogicPostAPreB')
                    damage=(70 if reverse else 68) if attack!='kick' else (74 if reverse else 72)
                    attacker=(59 if reverse else 58) if attack=='fatal' else (55 if reverse else 54) if attack=='kick' else (51 if reverse else 48)
                    fixture(**{'GOTOU':24 if victim else 26,'joueur'+side:damage,'joueur'+other:attacker,'decapite'+side:1,'vie'+side:life})
                    write('bladeLevel',0,2)
                    run('BarbarianPostDisplayLogic' if victim else 'BarbarianLogicPostB')
                    dead=attack=='fatal' or life==1
                    expected=(78+reverse if public or attack!='fatal' else 80+reverse) if dead else (71 if reverse else 69)
                    assert field('joueur'+side)==expected,(edition,side,reverse,attack,field('joueur'+side),expected)
                    assert field('vie'+side)==(0 if dead else 11)
                    if attack=='fatal':assert field('score'+other)==5000
                    if public:assert val('bladeLevel',2)==0
                    elif attack=='fatal':assert api.memory('SRAM',sym['bladeLevel']+(victim^1),1)==b'\x03'
                    cases.append(dict(victim=side,reverse=bool(reverse),attack=attack,life=life,state=expected))
        # Normal corpse poses stay intact throughout the death and gnome drag.
        for victim in (0,1):
            side='B' if victim else 'A';other='A' if victim else 'B'
            for reverse in (0,1):
                for age in (0,6,18,42,84,96,180,448):
                    run('BloodUpdate')
                    changes={'frame':3000+age,'temps':100+age,'GOTOU':101,'joueur'+side:(78 if public else 80)+reverse,
                        'joueur'+other:66 if public else 64,'sprite'+side:50 if public else 54,'sprite'+other:42,
                        'gnome':int(age>=180),'gnometire':0,'xGNOME':22,'xSPRt':150,'ySPRt':171,'numerotete':3}
                    fixture(**changes)
                    before=api.memory('SPIRAM',background,13696)
                    run('BarbarianRenderFrame')
                    if public:
                        assert api.memory('SPIRAM',background,13696)==before,'Public update stained background'
                        assert val('bloodVersion')==0 and val('bloodEffect')==0
                    canonical=api.memory('SRAM',sym['barb'],size)
                    run('BarbarianReadInput')
                    assert api.memory('SRAM',sym['barb'],size)==canonical,'Rendering changed game state'
                    actors=api.memory('SRAM',sym['spr'],val('nextSprite')*6)
                    poses=list(actors[4::6]);flags=list(actors[5::6])
                    if public:
                        assert sprites['SPR_DEATH3'] in poses,(age,poses)
                        assert not any(sprites['SPR_HEAD1']<=f<=sprites['SPR_HEAD6'] for f in poses)
                        assert not any(sprites['SPR_DECAP1']<=f<=sprites['SPR_DECAP4'] for f in poses)
                        assert all((f&14)==0 for f in flags),flags
                        assert api.memory('SPIRAM',background,13696)==before,'Public rendering stained background'
                    if victim==0 and reverse==0 and age==180:
                        api.frames(2);api.screenshot(work/'corpse.png')
        if public:
            # A wound still damages health but never creates sprays or blade stains.
            for victim in (0,1):
                side='B' if victim else 'A'
                run('BloodUpdate');fixture(**{'joueur'+side:69,'sang'+side:1,'temps':102,'frame':4000,'GOTOU':101})
                bg=api.memory('SPIRAM',background,13696)
                run('BarbarianRenderFrame');run('BarbarianReadInput')
                assert val('bloodEffect')==0 and val('bloodVersion')==0
                assert api.memory('SPIRAM',background,13696)==bg
            # Defensive pose clamp also covers stale debug snapshots.
            run('BarbarianRenderFrame');fixture(joueurA=80,spriteA=54,xSPRt=150,ySPRt=171)
            run('BarbarianReadInput');poses=api.memory('SRAM',sym['spr'],val('nextSprite')*6)[4::6]
            assert sprites['SPR_DEATH3'] in poses and len(poses)==2,poses
            # Death cue still schedules eight chimes, and rollback cancels it.
            run('BloodUpdate');fixture(joueurA=0,joueurB=0);run('BarbarianRenderFrame')
            run('BloodUpdate');fixture(joueurA=78,temps=100,reftemps=100,frame=5000)
            run('BarbarianRenderFrame');assert val('barbDeathBellRings')==8 and val('barbDeathBellFields')==86
            run('BloodUpdate');fixture(joueurA=0,joueurB=0);run('BarbarianRenderFrame')
            assert val('barbDeathBellRings')==0 and val('barbDeathBellFields')==0
        # Real HSYNC/VSYNC timings with active foreground rendering and audio.
        api.command('LOGIC_TRACE MASK 1924');api.command('LOGIC_TRACE CLEAR');api.command('LOGIC_TRACE ENABLE')
        api.frames(6);api.command('LOGIC_TRACE DISABLE');status=api.command('LOGIC_TRACE STATUS')
        events=[];seq=status['first_seq'];end=seq+status['count']
        while seq<end:
            part=api.command(f'LOGIC_TRACE READ {seq} {min(128,end-seq)}');events+=part['events'];seq=part['next_seq']
        falls=[e['abs_cycle'] for e in events if e['type']=='SYNC' and e['value']==0]
        periods=sorted(set(b-c for c,b in zip(falls,falls[1:])));low=None;widths=set()
        for e in events:
            if e['type']=='SYNC':
                if e['value']==0:low=e['abs_cycle']
                elif low is not None:widths.add(e['abs_cycle']-low);low=None
        assert periods and set(periods)<={910,1820},periods
        assert widths and widths<={68,136,774},widths
        reports[edition]=dict(passed=True,sha256=hashlib.sha256((romdir/rom_name).read_bytes()).hexdigest(),combat=cases,
            corpse_fixtures=32,periods=periods,low_widths=sorted(widths),public_blood_suppression=public)
        print(edition,'PASS:',len(cases),'combat fixtures, 32 corpse fixtures; sync',periods,sorted(widths),flush=True)
    finally:
        if api:api.close()
        proc.terminate();proc.wait(timeout=10)
assert (a.editions/'public/network_compat.h').read_bytes()!=(a.editions/'original/network_compat.h').read_bytes()
(out/'results.json').write_text(json.dumps(reports,indent=2)+'\n')
