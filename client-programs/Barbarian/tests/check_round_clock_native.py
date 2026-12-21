"""Run a complete idle local round through the real AVR scheduler and timer."""
from pathlib import Path
import argparse,hashlib,json,os,re,socket,subprocess,sys,time
R=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser();p.add_argument('--output',type=Path,required=True)
p.add_argument('--emulator',type=Path,default=R/'build/network-emulator/cuzebox')
a=p.parse_args();a.output.mkdir(parents=True,exist_ok=True)
sys.path.insert(0,str(R.parent/'SFA2/tools'));from emulator_api import Api
state=re.search(r'typedef struct\{\s*/\* Keep hot fields.*?\} BarbarianState;',(R/'Barbarian.h').read_text(),re.S)[0]
fields={};size=0
for kind,name in re.findall(r'\b(s8|s16|u16|s32)\s+(\w+)\s*;',state):
    n={'s8':1,'s16':2,'u16':2,'s32':4}[kind];fields[name]=(size,n);size+=n
rows=[]
for edition,name in [('original','BARBARIN.UZE'),('public','BARBCENS.UZE')]:
    d=R/'default/editions'/edition;out=a.output/edition;out.mkdir(exist_ok=True)
    rom=(d/name).read_bytes();(out/name).write_bytes(rom)
    sym={v[-1]:int(v[0],16)&65535 for line in (d/'Barbarian.sym').read_text().splitlines() if len(v:=line.split())==3}
    cfg=out/'config.cfg';cfg.write_text('SpiRamPagesMode=3\nResidentBootloader=0\nFrameRateLimiter=0\n')
    with socket.socket() as sock:sock.bind(('127.0.0.1',0));port=sock.getsockname()[1]
    proc=subprocess.Popen([str(a.emulator.resolve()),'--headless','--paused','--config',str(cfg.resolve()),'--api-port',str(port),str((out/name).resolve())],cwd=out,env=dict(os.environ,SDL_VIDEODRIVER='dummy',SDL_AUDIODRIVER='dummy'),stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
    api=None
    try:
        for _ in range(100):
            try:api=Api(port);break
            except OSError:time.sleep(.1)
        assert api
        api.frames(600)
        api.command(f'WRITE_MEM SRAM {sym["barbFrontend"]&4095} 0')
        api.command('STEP_INTO');api.command(f'RUN_TO {sym["BarbarianTick"]//2}');api.wait()
        values=dict(frame=1000,temps=1000,chrono=1000,reftemps=1000,reftempsB=1000,
                    partie=2,jeu=1,xA=12,xB=25,yFA=15,yFB=15,sens=6,vieA=12,vieB=12,
                    lancerfin=1,chronometre=45,chronoPart=0,xSPRt=400)
        image=bytearray(size)
        for key,value in values.items():
            offset,n=fields[key];image[offset:offset+n]=value.to_bytes(n,'little')
        api.command(f'WRITE_MEM SRAM {sym["barb"]&4095} '+' '.join(map(str,image)))
        end=sym['barb']+fields['tempsfini'][0]
        api.command(f'WATCH SET 0 SRAM W {end&4095}')
        for batch in range(50):
            api.frames(100)
            hit=api.command('WATCH HIT')
            if hit['hit']:break
        assert hit['hit'] and hit['value']==1,hit
        image=api.memory('SRAM',sym['barb'],size)
        def value(key):
            at,n=fields[key];return int.from_bytes(image[at:at+n],'little',signed=True)
        assert value('temps')==4150,('Wrong timeout',edition,value('temps'))
        assert value('chronometre')==value('chronoPart')==0
        assert value('sortieA')==value('sortieB')==1
        rows.append(dict(edition=edition,sha256=hashlib.sha256(rom).hexdigest(),
                         logical_ticks_to_timeout=3150,timer_units=450,fields_per_unit=7,
                         exact_final_fraction=True,both_fighters_released=True))
        print(rows[-1],flush=True)
    finally:
        if api:api.close()
        proc.terminate();proc.wait(timeout=10)
(a.output/'results.json').write_text(json.dumps(rows,indent=2)+'\n')
