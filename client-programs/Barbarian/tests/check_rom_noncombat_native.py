"""Measure corrected noncombat transitions in both packaged AVR editions."""
from pathlib import Path
import argparse,hashlib,json,os,re,socket,subprocess,sys,time
R=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser();p.add_argument('--output',type=Path,required=True)
p.add_argument('--emulator',type=Path,default=R/'build/network-emulator/cuzebox');args=p.parse_args()
sys.path.insert(0,str(R.parent/'SFA2/tools'));from emulator_api import Api
args.output.mkdir(parents=True,exist_ok=True)
state=re.search(r'typedef struct\{\s*/\* Keep hot fields.*?\} BarbarianState;',(R/'Barbarian.h').read_text(),re.S)[0]
fields={};size=0
for kind,name in re.findall(r'\b(s8|s16|u16|s32)\s+(\w+)\s*;',state):
 n={'s8':1,'s16':2,'u16':2,'s32':4}[kind];fields[name]=(size,n);size+=n
plan=[
 dict(name='forward_roll',state=32,duration=35,poses=[11]*7+[12]*7+[13]*7+[14]*7+[16]*7+[0],x=[13]*7+[17]*7+[19]*7+[23]*7+[24]*8,end=0),
 dict(name='forward_roll_trip',state=32,duration=35,poses=[11]*7+[12]*7+[13]*7+[14]*7+[16]*7+[0],x=[13]*7+[17]*7+[19]*7+[23]*7+[24]*8,end=0,enemy=17,trip=7),
 dict(name='backward_roll',state=36,duration=35,poses=[16]*7+[14]*7+[13]*7+[12]*7+[11]*7+[0],x=[19]*7+[14]*7+[12]*7+[10]*15,end=0,start=20),
 dict(name='hurt_recovery',state=68,duration=21,poses=[44]*7+[43]*7+[0]*8,x=[10]*7+[8]*15,end=0,health=11),
 dict(name='knockdown_recovery',state=72,duration=28,poses=[45]*7+[46]*7+[47]*7+[59]*7+[0],x=[10]*7+[7]*22,end=0,health=11),
 dict(name='jump',state=24,duration=28,poses=[7]*7+[8]*7+[7]*7+[0]*8,x=[12]*29,end=0),
 dict(name='crouch',state=26,duration=7,poses=[9]*7+[10],x=[12]*8,end=27),
 dict(name='high_guard',state=38,duration=14,poses=[6]*7+[17]*8,x=[11]*7+[10]*8,end=39),
 dict(name='middle_guard',state=42,duration=7,poses=[17]*7+[18],x=[12]*8,end=43),
 dict(name='middle_guard_release',state=43,duration=7,poses=[17]*7+[0],x=[12]*8,end=0,busy=0,guard=1),
 dict(name='repeated_jump_release',state=24,duration=0,poses=[0],x=[12],end=0,latch=5),
];reports=[]
for edition,romname in [('original','BARBARIN.UZE'),('public','BARBCENS.UZE')]:
 d=R/'default/editions'/edition;out=args.output/edition;out.mkdir(exist_ok=True)
 rom=(d/romname).read_bytes();(out/romname).write_bytes(rom)
 sym={v[-1]:int(v[0],16)&65535 for line in (d/'Barbarian.sym').read_text().splitlines() if len(v:=line.split())==3}
 cfg=out/'config.cfg';cfg.write_text('SpiRamPagesMode=3\nResidentBootloader=0\nFrameRateLimiter=0\n')
 with socket.socket() as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
 proc=subprocess.Popen([str(args.emulator.resolve()),'--headless','--paused','--config',str(cfg.resolve()),'--api-port',str(port),str((out/romname).resolve())],cwd=out,env=dict(os.environ,SDL_VIDEODRIVER='dummy',SDL_AUDIODRIVER='dummy'),stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
 api=None;traces=[]
 try:
  for _ in range(100):
   try:api=Api(port);break
   except OSError:time.sleep(.1)
  assert api;api.frames(600)
  api.command(f'WRITE_MEM SRAM {sym["barbFrontend"]&4095} 0')
  api.command('STEP_INTO');api.command(f'RUN_TO {sym["BarbarianTick"]//2}');api.wait()
  for row in plan:
   values=dict(frame=1000,temps=999,chrono=999,reftemps=1000,reftempsB=1000,
      partie=2,jeu=1,xA=row.get('start',12),xB=row.get('enemy',30),yFA=15,yFB=15,yTA=16,yTB=16,yMA=18,yMB=18,yGA=20,yGB=20,
      sens=6,vieA=12,vieB=12,lancerfin=1,chronometre=45,xSPRt=400,
      joueurA=row['state'],Aoccupe=row.get('busy',1),xAttA=12,xAttB=34,
      xFA=16,xTA=16,xMA=16,xGA=16,xFB=row.get('enemy',30),xTB=row.get('enemy',30),xMB=row.get('enemy',30),xGB=row.get('enemy',30),
      protegeDA=row.get('guard',0),spriteavanceA=row.get('latch',0))
   data=bytearray(size)
   for key,v in values.items():at,n=fields[key];data[at:at+n]=v.to_bytes(n,'little')
   api.command(f'WRITE_MEM SRAM {sym["barb"]&4095} '+' '.join(map(str,data)))
   samples=[]
   for tick in range(row['duration']+1):
    api.command(f'RUN_TO {sym["BarbarianLogicPostB"]//2}');api.wait()
    data=api.memory('SRAM',sym['barb'],size)
    def value(key):at,n=fields[key];return int.from_bytes(data[at:at+n],'little',signed=True)
    age=value('temps')-1000
    assert age==tick,(edition,row['name'],age,tick)
    sample={k:value(k) for k in ['temps','joueurA','joueurB','spriteA','Aoccupe','xA','xB','xAttA','yGA','yGB','decapiteA']};samples.append(sample)
    assert value('spriteA')==row['poses'][tick],(edition,row['name'],tick,sample)
    if 'trip' not in row or tick<=row['trip']:assert value('xA')==row['x'][tick],(edition,row['name'],tick,sample)
    assert value('Aoccupe')==(tick<row['duration']),(edition,row['name'],tick,sample)
    assert value('vieB')==12
    assert value('vieA')==row.get('health',12)
    if 'trip' in row and row['trip']<tick<35:
     assert value('reftempsB')==1000+row['trip'],(edition,row['name'],tick,value('reftempsB'))
     assert value('joueurB')==73,(edition,row['name'],tick,value('joueurB'))
     assert value('scoreA')==0 and value('scoreB')==0
    if tick==row['duration']:assert value('joueurA')==row['end'],(edition,row['name'],sample)
    if row['name']=='jump':
     assert value('yGA')==(20 if tick>=21 else 18)
     assert value('decapiteA')==(tick>=21)
     if tick==28:assert value('spriteavanceA')==5
    if row['name']=='repeated_jump_release':assert value('yGA')==20 and value('decapiteA')==1
    if row['name']=='middle_guard_release':assert value('protegeDA')==(2 if tick<7 else 0)
    api.command('STEP_INTO')
   traces.append(dict(name=row['name'],ticks=samples));print(edition,row['name'],'PASS',flush=True)
   api.command(f'RUN_TO {sym["BarbarianTick"]//2}');api.wait()
  (out/'traces.json').write_text(json.dumps(traces,indent=2)+'\n')
  reports.append(dict(edition=edition,sha256=hashlib.sha256(rom).hexdigest(),scenarios=len(traces),logical_states=sum(len(x['ticks']) for x in traces)))
 finally:
  if api:api.close()
  proc.terminate();proc.wait(timeout=10)
(args.output/'results.json').write_text(json.dumps(reports,indent=2)+'\n')
