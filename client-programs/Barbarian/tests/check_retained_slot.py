"""Actual AVR no-tick display work versus old renderer, including blood and HUD.

Fixtures freeze canonical time only at the display entry, leaving real raster,
audio and SPI ownership active. Baseline uses its display wrapper when available, otherwise the three original main calls.
"""
from pathlib import Path
import argparse,hashlib,json,os,re,socket,subprocess,sys,time
R=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser();p.add_argument('--baseline-editions',type=Path,required=True);p.add_argument('--editions',type=Path,default=R/'default/editions');p.add_argument('--output',type=Path,required=True);a=p.parse_args();a.output.mkdir(parents=True,exist_ok=True)
sys.path.insert(0,str(R.parent/'SFA2/tools'));from emulator_api import Api
state=re.search(r'typedef struct\{\s*/\* Keep hot fields.*?\} BarbarianState;',(R/'Barbarian.h').read_text(),re.S)[0];fields={};size=0
for t,n in re.findall(r'\b(s8|s16|u16|s32)\s+(\w+)\s*;',state):c={'s8':1,'s16':2,'u16':2,'s32':4}[t];fields[n]=(size,c);size+=c
reports=[];images={}
for edition in ('original','public'):
 for version,folder in [('before',a.baseline_editions),('after',a.editions)]:
  D=folder.resolve()/edition;out=a.output/edition/version;out.mkdir(parents=True,exist_ok=True)
  rom_name='BARBCENS.UZE' if (D/'BARBCENS.UZE').exists() else 'BARBARIN.UZE';rom=(D/rom_name).read_bytes();(out/rom_name).write_bytes(rom);(out/'config.cfg').write_text('SpiRamPagesMode=3\nResidentBootloader=0\nFrameRateLimiter=0\n')
  sym={v[-1]:int(v[0],16)&65535 for l in (D/'Barbarian.sym').read_text().splitlines() if len(v:=l.split())==3}
  if 'BloodUpdate' not in sym:
   sym['BloodUpdate']=next(v for n,v in sym.items() if n.startswith('BloodUpdate.'))
  entry='BarbarianDisplayFrame' if 'BarbarianDisplayFrame' in sym else 'BloodUpdate'
  with socket.socket() as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
  proc=subprocess.Popen(['/home/datastream/dev/cuzebox-ex/cuzebox','--headless','--paused','--config',str((out/'config.cfg').resolve()),'--api-port',str(port),str((out/rom_name).resolve())],cwd=out,env=dict(os.environ,SDL_VIDEODRIVER='dummy',SDL_AUDIODRIVER='dummy'),stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
  api=None
  try:
   for _ in range(100):
    try:api=Api(port);break
    except OSError:time.sleep(.1)
   assert api
   def run(n):api.command('STEP_INTO');api.command(f'RUN_TO {sym[n]//2}');api.wait()
   def write(n,v,c=1):api.command(f'WRITE_MEM SRAM {sym[n]&4095} '+' '.join(map(str,v.to_bytes(c,'little'))))
   def read(n,c=1):return int.from_bytes(api.memory('SRAM',sym[n],c),'little')
   def fixture(**changes):
    vals=dict(frame=2000,temps=2000,chrono=2000,partie=2,jeu=1,GOTOU=16,xA=12,xB=25,yFA=15,yFB=15,sens=6,vieA=12,vieB=12,lancerfin=1,chronometre=45,reftemps=1998,reftempsB=2000,xSPRt=400);vals.update(changes);data=bytearray(size)
    for n,v in vals.items():at,c=fields[n];data[at:at+c]=v.to_bytes(c,'little',signed=v<0)
    api.command(f'WRITE_MEM SRAM {sym["barb"]&4095} '+' '.join(map(str,data)))
   def invoke():
    api.command('STEP_OUT');api.wait()
    if entry=='BloodUpdate':
     run('BarbarianRenderFrame');api.command('STEP_OUT');api.wait()
     run('AudioRefill')
     assert api.command('READ_REGS')['pc']==sym['AudioRefill']//2,'Baseline endpoint must enter the final AudioRefill'
     api.command('STEP_OUT');api.wait()
   def hits(n):return api.command(f'READ_PROFILE {sym[n]//2} 1')['samples'][0]['hits'] if n in sym else 0
   def picture():
    front=read('front',2);cam=read('camera');world=api.memory('SPIRAM',front,13696)
    return b''.join(world[y*107+(13 if y<3 else cam):y*107+(13 if y<3 else cam)+80] for y in range(128))
   api.frames(600);write('barbFrontend',0);run('BarbarianTick');fixture(GOTOU=8,decorS=2);run(entry)
   cases=[]
   for mode in ('idle','wound','hud'):
    run(entry);fixture(joueurA=69 if mode=='wound' else 0,sangA=int(mode=='wound'))
    write('walkValid',0);write('barbHudShown',255);invoke()
    samples=[]
    for i in range(8):
     run(entry);fixture(joueurA=69 if mode=='wound' else 0,sangA=int(mode=='wound'),vieA=7 if mode=='hud' else 12,vieB=8 if mode=='hud' else 12)
     before=api.memory('SRAM',sym['barb'],size);front=read('front',2);blood=read('bloodVersion')
     write('vsync_counter',0,2);api.command('PROFILE OFF');api.command('PROFILE CLEAR');api.command('PROFILE ON')
     begin=api.command('READ_REGS')['cycle'];invoke();end=api.command('READ_REGS')['cycle'];api.command('PROFILE OFF')
     counts={n:hits(n) for n in ('BarbarianRenderFrame','BloodUpdate','BarbCachePose','BarbGraphicsRead','BarbGraphicsWrite','DrawHealth')}
     assert api.memory('SRAM',sym['barb'],size)==before,('Gameplay state',edition,version,mode,i)
     if version=='after':
      assert not any(counts[n] for n in ('BarbarianRenderFrame','BloodUpdate','BarbCachePose','BarbGraphicsRead')),(mode,counts)
      assert read('front',2)==front and read('bloodVersion')==blood
      if mode!='hud':assert not counts['BarbGraphicsWrite']
     samples.append(dict(cycles=end-begin,hits=counts,shown=read('barbHudShown')))
    if mode=='hud':assert read('barbHudShown')==0x87
    image=picture();images[edition,version,mode]=image;(out/(mode+'.raw')).write_bytes(image)
    cases.append(dict(mode=mode,mean_ms=sum(s['cycles'] for s in samples)/len(samples)/28636.36,max_ms=max(s['cycles'] for s in samples)/28636.36,samples=samples))
   # Scene/pause/initial HUD invalidations and a changed canonical frame must
   # force a real render even when the retained slot would otherwise apply.
   if version=='after':
    for reason in ('scene','hud','tick','online'):
     run(entry);fixture()
     write('walkFrame',2000,2);write('walkValid',1);write('barbHudShown',0xcc)
     if reason=='scene':write('walkValid',0)
     if reason=='hud':write('barbHudShown',255)
     if reason=='tick':
      at,c=fields['frame'];api.command(f'WRITE_MEM SRAM {(sym["barb"]+at)&4095} 209 7') # 2001
     if reason=='online':write('barbNetwork',1) # phase is first byte, restored before resuming main
     api.command('PROFILE OFF');api.command('PROFILE CLEAR');api.command('PROFILE ON');invoke();api.command('PROFILE OFF')
     if reason=='online':write('barbNetwork',0)
     assert hits('BarbarianRenderFrame')==1,(edition,reason)
   row=dict(edition=edition,version=version,sha256=hashlib.sha256(rom).hexdigest(),cases=cases,audio_underruns=dict(music=read('audio_music_underruns'),effects=list(api.memory('SRAM',sym['audio_sfx_underruns'],2))))
   reports.append(row);print(edition,version,[(c['mode'],round(c['mean_ms'],3),round(c['max_ms'],3)) for c in cases],row['audio_underruns'],flush=True)
  finally:
   if api:api.close()
   proc.terminate();proc.wait(timeout=10)
for edition in ('original','public'):
 for mode in ('idle','wound','hud'):assert images[edition,'before',mode]==images[edition,'after',mode],('Pixels',edition,mode)
assert all(r['audio_underruns']==dict(music=0,effects=[0,0]) for r in reports)
(a.output/'results.json').write_text(json.dumps(dict(passed=True,exact_final_viewports=6,versions=reports),indent=2)+'\n')
print('PASS: retained paths, urgent invalidations, exact final viewports, immutable game state and audio',flush=True)
