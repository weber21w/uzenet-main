"""Verify neck swing and immediate defeat laugh in both linked AVR editions."""
from pathlib import Path
import argparse,hashlib,json,os,re,socket,subprocess,sys,time
R=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser()
p.add_argument('--editions',type=Path,default=R/'default/editions')
p.add_argument('--emulator',type=Path,default=Path('/home/datastream/dev/cuzebox-ex/cuzebox'))
p.add_argument('--output',type=Path)
a=p.parse_args();out=a.output or R/'build/restore-cues-20261106/native';out.mkdir(parents=True,exist_ok=True)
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
        def clean_effects():
            write('spiram_adpcm_sfx_active',0,2)
            write('barbAudioRemaining',0,4)
        def hits():
            return api.command(f'READ_PROFILE {sym["AudioPlay"]//2} 1')['samples'][0]['hits']
        def profile_to(n):
            api.command('PROFILE OFF');api.command('PROFILE CLEAR');api.command('PROFILE ON')
            run(n);api.command('PROFILE OFF');return hits()
        # Source attack cue is sample 18 at >14 ticks; sample 5 is the result.
        for player in (0,1):
            side='B' if player else 'A'
            for reverse in (0,1):
                run('BarbarianLogicPostB' if player else 'BarbarianLogicPostAPreB')
                fixture(**{'GOTOU':24 if player else 26,'joueur'+side:58+reverse,'temps':115})
                clean_effects()
                count=profile_to('BarbarianPostDisplayLogic' if player else 'BarbarianLogicPostB')
                lengths=api.memory('SRAM',sym['barbAudioLengths'],4)
                assert count==1 and 1496 in [int.from_bytes(lengths[k:k+2],'little') for k in (0,2)],(edition,side,reverse,count,lengths)
                cases.append(dict(event='neck-swing',player=side,reverse=reverse,sample=18))
        for player in (0,1):
            side='B' if player else 'A'
            for death in ((78,79) if public else (78,79,80,81)):
                run('BloodUpdate');write('bloodVictim',0)
                fixture(**{'joueur'+side:death,'frame':3000,'temps':100,'gnome':0})
                clean_effects()
                count=profile_to('BarbarianRenderFrame')
                lengths=api.memory('SRAM',sym['barbAudioLengths'],4)
                assert count==1 and 11299 in [int.from_bytes(lengths[k:k+2],'little') for k in (0,2)],(edition,side,death,'missing immediate laugh',count,lengths)
                assert val('barbDeathBellRings')==8
                for age,gnome in ((1,0),(2,0),(300,1),(301,1)):
                    run('BloodUpdate')
                    fixture(**{'joueur'+side:death,'frame':3000+age,'temps':100+age,'gnome':gnome,'xGNOME':25})
                    clean_effects();count=profile_to('BarbarianRenderFrame')
                    assert count==0,(edition,side,death,age,'laugh restarted',count)
                cases.append(dict(event='defeat-laugh',player=side,state=death,immediate=True,arrival_restarts=False))
        if not public:
            # A corrected death type is still the same defeated player.
            run('BloodUpdate');write('bloodVictim',0);fixture(joueurA=78,frame=4000);clean_effects()
            assert profile_to('BarbarianRenderFrame')==1
            run('BloodUpdate');fixture(joueurA=80,frame=4001,temps=101);clean_effects()
            assert profile_to('BarbarianRenderFrame')==0,'KO/decap correction restarted laugh'
        # Undoing a predicted defeat must stop its dedicated laugh channel.
        run('BloodUpdate');write('bloodVictim',0);fixture(joueurA=78,frame=4500);clean_effects()
        assert profile_to('BarbarianRenderFrame')==1
        run('BloodUpdate');fixture(joueurA=0,joueurB=0,frame=4501)
        assert profile_to('BarbarianRenderFrame')==0
        active=api.memory('SRAM',sym['spiram_adpcm_sfx_active'],2)
        channels=api.memory('SRAM',sym['channels'],2)
        assert all(not active[i] for i in (0,1) if channels[i]==5),'Undone defeat kept laugh active'
        run('BloodUpdate');write('bloodVictim',0);fixture(joueurA=78,frame=5000,temps=130);clean_effects()
        assert profile_to('BarbarianRenderFrame')==0,'Old corpse started laugh late'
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
            periods=periods,low_widths=sorted(widths),immediate_defeat_laugh=True)
        print(edition,'PASS:',len(cases),'sound fixtures; sync',periods,sorted(widths),flush=True)
    finally:
        if api:api.close()
        proc.terminate();proc.wait(timeout=10)
assert (a.editions/'public/network_compat.h').read_bytes()!=(a.editions/'original/network_compat.h').read_bytes()
(out/'results.json').write_text(json.dumps(reports,indent=2)+'\n')
