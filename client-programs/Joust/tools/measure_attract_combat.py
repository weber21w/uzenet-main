"""Observe actual ROM combat using debugger entry points; do not modify gameplay."""
from pathlib import Path
import argparse,hashlib,json,os,re,socket,subprocess,time
from emulator_api import Api
from joust_ram_layout import RamLayout
ROOT=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser();p.add_argument('emulator',type=Path);p.add_argument('--runs',type=int,default=3);p.add_argument('--out',type=Path,required=True);a=p.parse_args()
out=a.out.resolve();out.mkdir(parents=True,exist_ok=True)
rom=ROOT/'default/JOUST78.UZE';cart=out/'JOUST78.UZE';cart.write_bytes(rom.read_bytes())
sym={v[2]:int(v[0],16) for line in subprocess.check_output(['avr-nm','-n',str(ROOT/'default/JOUST78.elf')],text=True).splitlines() if len(v:=line.split())==3}
layout=RamLayout.from_symbols(sym)
c={name:int(v,16) for name,v in re.findall(r'#define (\w+) (0x[\dA-F]+)u',(ROOT/'include/joust7800_ram.h').read_text())}
kill=sym['ConvertKilledBirdToEgg']//2;death=sym['StartPlayerDeath']//2
cfg=out/'config.cfg';cfg.write_text('ResidentBootloader=1\nSpiRamPagesMode=3\nSdTimingPreset=3\nAudioMasterVolume=0\n')
with socket.socket() as sock:sock.bind(('127.0.0.1',0));port=sock.getsockname()[1]
log=(out/'emulator.log').open('w');proc=subprocess.Popen([str(a.emulator.resolve()),'--headless','--paused','--config',str(cfg),'--api-port',str(port),str(cart)],cwd=out,stdout=log,stderr=log,env=dict(os.environ,SDL_VIDEODRIVER='dummy',SDL_AUDIODRIVER='dummy'))
api=None;results=[]
try:
 for _ in range(150):
  try:api=Api(port,False);break
  except OSError:time.sleep(.1)
 assert api
 def mode():return api.memory('SRAM',sym['joust_frontend_mode'],1)[0]
 def ram():return api.memory('SRAM',sym['ram'],layout.size)
 def read(name,slot=0):return layout.read(ram(),c[name]+slot)
 api.frames(180);assert mode()==0
 for run in range(a.runs):
  # Let menu and gameplay timing run unchanged, with RNG left by prior runs.
  for target in (6,5):
   for _ in range(120):
    api.frames(30)
    if mode()==target:break
   else:raise AssertionError(('No attract screen',target,mode()))
  result=dict(run=run+1,skill=read('Difficulty'),wave=read('Level')+1,seed=read('IncrementingRandSeed'),kills=[0,0],deaths=[0,0],events=[],initial_lives=[read('P0Lives'),read('P1Lives')])
  print('Starting',result,flush=True)
  for pc in (kill,death):api.command(f'BREAK SET {pc}')
  before=time.monotonic()
  for _ in range(1200):
   api.frames(30)
   regs=api.command('READ_REGS');pc=regs['pc']&65535
   if pc in (kill,death):
    slot=regs['regs'][24];winner=regs['regs'][15]
    if pc==kill:
     assert slot>=2 and winner<2,('Unexpected enemy kill ABI',slot,winner)
     result['kills'][winner]+=1;event=dict(event='enemy_kill',player=winner+1,enemy_slot=slot)
    else:
     assert slot<2,slot
     result['deaths'][slot]+=1;event=dict(event='player_death',player=slot+1)
    data=ram();event['tick']=layout.read(data,c['TimerLo'])+256*layout.read(data,c['TimerHi']);result['events'].append(event)
    api.command(f'BREAK CLEAR {pc}');api.command('STEP_INTO');api.wait();api.command(f'BREAK SET {pc}')
   if mode()!=5:break
   if time.monotonic()-before>180:raise TimeoutError('Combat measurement stalled')
  else:raise AssertionError('Demo did not end')
  for pc in (kill,death):api.command(f'BREAK CLEAR {pc}')
  result['final_lives']=[read('P0Lives'),read('P1Lives')];result['end_mode']=mode();results.append(result)
  print('Finished',result,flush=True);assert mode()==0
 report=dict(rom_sha256=hashlib.sha256(rom.read_bytes()).hexdigest(),runs=results,total_kills=[sum(r['kills'][p] for r in results) for p in range(2)],total_deaths=[sum(r['deaths'][p] for r in results) for p in range(2)],gameplay_modified=False,idle_menu_waits_shortened=False)
 (out/'result.json').write_text(json.dumps(report,indent=2)+'\n');print(report,flush=True)
finally:
 if api:api.close()
 if proc.poll() is None:
  proc.terminate()
  try:proc.wait(timeout=3)
  except subprocess.TimeoutExpired:proc.kill()
 log.close()
