"""Capture frontend SPI pixels, native display and first-row guest beam."""
from pathlib import Path
import argparse,json,socket,subprocess,sys,time,hashlib
from PIL import Image
R=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser();p.add_argument('--rom-dir',type=Path,default=R/'default');p.add_argument('--output',type=Path,required=True);a=p.parse_args()
out=a.output.resolve();out.mkdir(exist_ok=True)
sys.path.insert(0,str(R.parent/'SFA2/tools'));from emulator_api import Api
sym={v[-1]:int(v[0],16)&65535 for line in (a.rom_dir/'Barbarian.sym').read_text().splitlines() if len(v:=line.split())==3}
with socket.socket() as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
(out/'config.cfg').write_text('SpiRamPagesMode=8\nResidentBootloader=0\nFrameRateLimiter=0\n')
start=subprocess.STARTUPINFO();start.dwFlags|=subprocess.STARTF_USESHOWWINDOW;start.wShowWindow=0
proc=subprocess.Popen([str(R.parent/'SFA2/default/cuzebox.exe'),'--headless','--paused','--config',str(out/'config.cfg'),'--api-port',str(port),str(a.rom_dir.resolve()/'BARBARIA.uze')],cwd=out,startupinfo=start,stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
api=None;report=dict(rom_sha256=hashlib.sha256((a.rom_dir/'BARBARIA.uze').read_bytes()).hexdigest(),screens=[])
try:
 for i in range(100):
  try:api=Api(port);break
  except OSError:time.sleep(.1)
 assert api
 def read(name,n=1):return int.from_bytes(api.memory('SRAM',sym[name],n),'little')
 def run(name):api.command('STEP_INTO');api.command(f'RUN_TO {sym[name]//2}');api.wait()
 def capture(name):
  api.frames(20);api.screenshot(out/(name+'.png'))
  front=read('front',2);cam=read('camera');world=api.memory('SPIRAM',front,13696)
  view=b''.join(world[y*107+13:y*107+93] for y in range(128))
  (out/(name+'.raw')).write_bytes(view)
  palette=api.memory('SRAM',sym['walk_palette'],16);(out/(name+'-palette.raw')).write_bytes(palette)
  row=dict(name=name,front=front,camera=cam,first_rows=[list(view[y*80:(y+1)*80]) for y in range(3)])
  display=Image.open(out/(name+'.png')).convert('RGB')
  assert display.size in ((640,480),(620,456)),display.size
  row['display_size']=list(display.size)
  row['settled_top_edge_black']=all(v==(0,0,0) for v in display.crop((0,0,display.width,104)).getdata())
  assert row['settled_top_edge_black'],name+' has a stray native-capture top row'
  report['screens'].append(row)
 api.frames(600);capture('title')
 api.command('SET_INPUT 0 8 5');api.frames(30);capture('modes')
 api.command('SET_INPUT 0 0 3');api.frames(3)
 for i in range(3):
  api.command('SET_INPUT 0 32 3');api.frames(12);api.command('SET_INPUT 0 0 3');api.frames(4)
 api.command('SET_INPUT 0 1 4');api.frames(20);capture('controls')
 # Inspect exact first-row output separately from display sampling/screenshot.
 run('walk_video');report['entry_beam']=api.command('VIDEO_BEAM')
 report['trace_status']=api.command('LOGIC_TRACE STATUS')
 api.command('LOGIC_TRACE MASK ALL');api.command('LOGIC_TRACE CLEAR');api.command('LOGIC_TRACE ENABLE')
 run('walk_line');report['line_entry']=api.command('READ_REGS')
 run('walk_end');report['line_end']=api.command('READ_REGS');report['beam']=api.command('VIDEO_BEAM')
 api.command('LOGIC_TRACE DISABLE');status=api.command('LOGIC_TRACE STATUS');events=[]
 for at in range(status['first_seq'],status['first_seq']+status['count'],256):events+=api.command(f'LOGIC_TRACE READ {at} 256')['events']
 (out/'first-row-events.json').write_text(json.dumps(events,indent=2)+'\n')
 assert not any(v['type']=='PORTC' and v['value'] for v in events),'Nonblack guest first-row DAC output'
 api.frames(2);api.command('SET_INPUT 0 2 3');api.frames(20)
 api.command('SET_INPUT 0 0 3');api.frames(3);api.command('SET_INPUT 0 32 3');api.frames(12)
 api.command('SET_INPUT 0 0 3');api.frames(3);api.command('SET_INPUT 0 1 3');api.frames(100)
 report['game_frontend']=read('barbFrontend');assert report['game_frontend']==0
 packed=(a.rom_dir/'BARBARIA.uze').read_bytes()[61952:]
 assert api.memory('SPIRAM',27392,13696)==packed[13696:27392],'Battle background changed'
 api.frames(4);api.screenshot(out/'gameplay.png')
 report['battle_background_exact']=True
 report['missed']=read('walk_missed');assert not report['missed'];report['passed']=True
finally:
 (out/'results.json').write_text(json.dumps(report,indent=2)+'\n')
 if api:api.close()
 proc.terminate();proc.wait(timeout=10)
