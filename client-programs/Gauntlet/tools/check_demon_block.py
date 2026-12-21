"""AVR demon projectile absorption and owner exclusion."""
import json,socket,struct,subprocess,time,shutil
from check_emulator import Api,ROOT
OUT=ROOT/'default'

def main():
 d=ROOT/'build/demon1248-avr';d.mkdir(exist_ok=True)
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
  expected_cases=json.loads((ROOT/'build/demon1248-reference.json').read_text())['cases']
  for case in expected_cases:
    owner,x,y=case['owner'],case['x'],case['y']
    write('player_px',64,2);write('player_py',64,2);write('player_x',8);write('player_y',8)
    write('player_health',1000,2);write('health_clock',59);write('player_attack',0);write('door_group',0)
    put('SPIRAM',97088+0x100,bytes([128])*32);put('SPIRAM',97088+0x380,bytes([128])*128);put('SPIRAM',97088+0x400,bytes(128))
    for address,value in ((0x119,83),(0x453,20),(0x553,84)):
     put('SPIRAM',97088+address,bytes([value]))
    put('SPIRAM',96064+83*8,struct.pack('<6BH',50,21,20,0,2,1,255))
    put('SPIRAM',120160,struct.pack('<HHBB',x,y+2,4,owner+1)+bytes(18))
    api.command('WRITE_REG R24 0');api.command('WRITE_REG R25 0');run('gauntlet_frame_ready')
    shot=api.memory('SPIRAM',120160,6);target=api.memory('SPIRAM',96064+83*8,8)
    assert shot[5]==(0 if case['stopped'] else owner+1),(case,list(shot))
    assert target[2]==20 and target[4]==2 and read('player_health',2)==1000
    cases.append(dict(**case,active_owner=shot[5]))
    api.command('STEP_INTO');run('MonstersTick')
  import hashlib
  report=dict(passed=True,binary_sha256=hashlib.sha256((OUT/'GAUNT128.UZE').read_bytes()).hexdigest(),cases=cases,
              scope='Compiled AVR same-family absorption, owner exclusion and edge controls matched to original-ROM execution; owner byte persists for live shots.')
  (ROOT/'build/demon1248-avr.json').write_text(json.dumps(report,indent=2)+'\n')
  print('Passed',len(cases),'AVR demon absorption cases')
 finally:
  if api:api.close()
  if proc.poll() is None:proc.terminate()
  proc.wait();log.close()
if __name__=='__main__':main()
