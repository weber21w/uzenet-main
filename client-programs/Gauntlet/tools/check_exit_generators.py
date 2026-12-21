"""AVR original generator column placement regression."""
import json,socket,struct,subprocess,time,shutil
from check_emulator import Api,ROOT
OUT=ROOT/'default'

def main():
 d=ROOT/'build/exit-generators1486-avr';d.mkdir(exist_ok=True)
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
  write('monster_work_limit',1)
  expected_cases=json.loads((ROOT/'build/generator1164-reference.json').read_text())['cases']
  for case in expected_cases:
    x,y,wall=case['x'],case['y'],case['wall']
    write('player_transition',40);write('player_exit',1)
    write('player_px',256,2);write('player_py',96,2);write('player_x',32);write('player_y',12)
    write('player_health',1000,2);write('health_clock',59);write('game_frame',8);write('player_attack',0);write('door_group',0)
    put('SPIRAM',off['LEVEL_OCCUPANCY'],bytes(3840))
    put('SPIRAM',97088+0x100,bytes([128])*32);put('SPIRAM',97088+0x300,bytes(128));put('SPIRAM',97088+0x380,bytes([128])*128)
    put('SPIRAM',97088+0x400,bytes(128));put('SPIRAM',97088+0x600,bytes([255])*128)
    put('SPIRAM',96064+10*8,struct.pack('<6BH',32,4,35,0,2,1,0))
    put('SPIRAM',96064+25*8,struct.pack('<6BH',x,y,20,0,2,1,255))
    put('SPIRAM',96064+60*8,bytes(8))
    for address,value in ((0x65,60),(0xc4,0),(0xc7,0),(0x86,0),(0x6e,0),(0x6f,0),(0x110,10),(0x40a,35),(0x50a,16),(0x60a,0),(0x419,20),(0x519,y*4),(0x3bc,61),(0x3bd,128)):
     put('SPIRAM',97088+address,bytes([value]))
    put('SPIRAM',97088+0x100+x//2,bytes([25]));put('SPIRAM',97088+0x399,bytes([10 if x//2==16 else 128]))
    if wall:put('SPIRAM',97088+0x306,bytes([2]))
    for slot,xx,yy in ((10,32,4),(25,x,y)):
     for row in (yy,yy+1):put('SPIRAM',off['LEVEL_OCCUPANCY']+row*64+xx,bytes([slot+1,slot+1]))
    api.command('WRITE_REG R24 0');api.command('WRITE_REG R25 0');run('gauntlet_frame_ready')
    actor=api.memory('SPIRAM',96064+60*8,8);spawned=actor[2]==20
    assert spawned==case['spawned'],(case,list(actor))
    if spawned:assert list(actor[:5])==[34,2,20,0,2],list(actor)
    cases.append(dict(**case,actual_spawned=spawned))
    api.command('STEP_INTO');run('MonstersTick')
  import hashlib
  report=dict(passed=True,binary_sha256=hashlib.sha256((OUT/'GAUNT128.UZE').read_bytes()).hexdigest(),cases=cases,
              scope='Seven AVR generator placement cases during exit animation compared with original ROM rules, including blocked placement controls.')
  (ROOT/'build/exit-generators1486-avr.json').write_text(json.dumps(report,indent=2)+'\n')
  print('Passed',len(cases),'AVR generator placement cases')
 finally:
  if api:api.close()
  if proc.poll() is None:proc.terminate()
  proc.wait();log.close()
if __name__=='__main__':main()
