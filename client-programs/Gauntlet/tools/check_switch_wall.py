"""AVR triggered-wall queue compared with original ROM cases."""
import json,socket,struct,subprocess,time,shutil
from check_emulator import Api,ROOT
OUT=ROOT/'default'

def main():
 d=ROOT/'build/switch-wall1838-avr';d.mkdir(exist_ok=True)
 for pattern in ('*.exe','*.dll','GAUNT128.UZE','LVL*.DAT','MUS*.DAT','SPEECH.DAT','GUI.DAT','HEROES.DAT','PAUSE.DAT','ROUTES.DAT'):
  for p in OUT.glob(pattern):shutil.copy2(p,d/p.name)
 with socket.socket() as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
 (d/'config.cfg').write_text(f'ApiServer=1\nApiServerPort={port}\nSystemMessages=0\nDisplayGameOnly=1\nRenderPath=3\nFrameMerge=0\nFrameRateLimiter=0\nSpiRamPagesMode=3\nAudioMasterVolume=0\n')
 startup=subprocess.STARTUPINFO();startup.dwFlags|=subprocess.STARTF_USESHOWWINDOW;startup.wShowWindow=0
 log=(d/'emulator.log').open('w');proc=subprocess.Popen([str(d/'cuzebox.exe'),str(d/'GAUNT128.UZE')],cwd=d,startupinfo=startup,stdout=log,stderr=log)
 api=None;report={'passed':False}
 try:
  end=time.monotonic()+20
  while api is None:
   try:api=Api(port)
   except OSError:
    if time.monotonic()>end:raise
    time.sleep(.1)
  sym={v[2]:int(v[0],16) for line in (OUT/'Gauntlet.sym').read_text().splitlines() if len(v:=line.split())==3}
  off=json.loads((OUT/'level1.json').read_text())['regions']
  off['LEVEL_INTERACTION']=11840
  def read(n,z=1):return int.from_bytes(api.memory('SRAM',sym[n]&4095,z),'little')
  def put(region,a,data):
   for i in range(0,len(data),128):api.command(f'WRITE_MEM {region} {(a+i)&4095 if region=="SRAM" else a+i} '+' '.join(map(str,data[i:i+128])))
  def write(n,v,z=1):put('SRAM',sym[n]&4095,v.to_bytes(z,'little'))
  def run(n):api.command(f'RUN_TO {sym[n]//2}');api.wait()
  def step(mask=0):
   api.command(f'SET_INPUT 0 {mask} 20');api.command('STEP_INTO');run('gauntlet_update_begin');run('gauntlet_frame_ready')
  api.command('LOAD_ROM WAIT '+(d/'GAUNT128.UZE').as_posix());run('MonstersTick')
  write('player_count',1);write('monster_work_limit',0)
  for name in ('LEVEL_BLOCKED','LEVEL_OCCUPANCY'):
   put('SPIRAM',off[name],bytes(3840))
  put('SPIRAM',11840,bytes(3840));put('SPIRAM',97088+0x100,bytes([128])*32)
  cases=[]
  reference=(ROOT/'build/tas/reference.ram').read_bytes()[1835*2048:1836*2048]
  for case in json.loads((ROOT/'build/switch-wall1838-reference.json').read_text())['cases']:
   slot=case['slot'];head=(case['tail']+case['pending'])&15
   ram=bytearray(reference);ram[0x6e]=head;ram[0x6f]=case['tail']
   put('SPIRAM',97088,ram);put('SPIRAM',15808,ram[0x400:0x480])
   interaction=bytearray(3840)
   for i in range(2,128):
    if ram[0x400+i]:
     cell=(ram[0x500+i]//4)*64+ram[0x480+i]//4
     interaction[cell]=i+1
   put('SPIRAM',11840,interaction)
   groups=bytearray(128);groups[slot]=3;put('SPIRAM',15680,groups)
   put('SPIRAM',120236,bytes(3));put('SPIRAM',120160,bytes(24))
   put('SRAM',sym['shots']&4095,bytes(12))
   write('player_px',64,2);write('player_py',64,2);write('player_x',8);write('player_y',8)
   write('player_health',1000,2);write('health_clock',59);write('player_attack',0)
   write('door_group',3);write('door_cursor',slot);write('player_transition',0)
   api.command('WRITE_REG R24 0');api.command('WRITE_REG R25 0');run('HealthTick')
   actual_kind=api.memory('SPIRAM',15808+slot,1)[0]
   actual_head=api.memory('SRAM',(sym['s240_cache']&4095)+512+8+0x6e-0x60,1)[0]
   draws=(actual_head-head)&15
   assert actual_kind==(0 if case['removed'] else case['kind']),(case,actual_kind)
   assert draws==case['draws'],(case,draws)
   cases.append(dict(**case,actual_draws=draws))
   api.command('STEP_INTO');run('MonstersTick')
  import hashlib
  report=dict(passed=True,binary_sha256=hashlib.sha256((OUT/'GAUNT128.UZE').read_bytes()).hexdigest(),cases=cases,
              scope='Compiled AVR wall deletion and neighbour drawing-queue entries against original ROM; pending-count and wrap controls.')
  (ROOT/'build/switch-wall1838-avr.json').write_text(json.dumps(report,indent=2)+'\n')
  print('Passed',len(cases),'AVR switch-wall cases')
 finally:
  if api:api.close()
  if proc.poll() is None:proc.terminate()
  proc.wait();log.close()
if __name__=='__main__':main()
