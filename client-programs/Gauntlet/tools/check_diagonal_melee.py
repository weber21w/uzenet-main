"""AVR blocked-diagonal melee and horizontal control regression."""
import json,socket,struct,subprocess,time,shutil
from check_emulator import Api,ROOT
OUT=ROOT/'default'

def main():
 d=ROOT/'build/diagonal1014-avr';d.mkdir(exist_ok=True)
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
  for hero in range(4):
   for diagonal in (False,True):
    write('player_class',hero);write('player_px',474,2);write('player_py',272,2)
    write('player_x',59);write('player_y',34);write('player_health',1000,2)
    write('player_invulnerable',0);write('health_clock',59);write('game_frame',1)
    write('player_attack',0);write('door_group',0);write('player_transition',0)
    put('SPIRAM',120160,bytes(24))
    put('SPIRAM',96064+48*8,struct.pack('<6BH',60,32,30,0,3,1,255))
    for address,value in ((15808+48,30),(97088+0x430,30),(97088+0x530,128),(97088+0x630,255),(97088+0x100+21,48),(97088+0x3b0,128)):
     put('SPIRAM',address,bytes([value]))
    for y in (32,33):put('SPIRAM',off['LEVEL_OCCUPANCY']+y*64+60,bytes([49,49]))
    mask=144 if diagonal else 128
    api.command(f'WRITE_REG R24 {mask}');api.command('WRITE_REG R25 0')
    run('gauntlet_frame_ready')
    actor=api.memory('SPIRAM',96064+48*8,8)
    actual=dict(x=read('player_px',2),y=read('player_py',2),kind=actor[2],hp=actor[4])
    expected=dict(x=474 if diagonal else 474+[1,2,2,3][hero],y=272,kind=28 if diagonal else 30,hp=1 if diagonal else 3)
    assert actual==expected,(hero,diagonal,actual,expected)
    cases.append(dict(hero=hero,diagonal=diagonal,**actual))
    api.command('STEP_INTO');run('MonstersTick')
  import hashlib
  report=dict(passed=True,binary_sha256=hashlib.sha256((OUT/'GAUNT128.UZE').read_bytes()).hexdigest(),cases=cases,
              scope='Compiled AVR blocked diagonal melee and clear horizontal control for all four base heroes; isolated generator fixture.')
  (ROOT/'build/diagonal1014-avr.json').write_text(json.dumps(report,indent=2)+'\n')
  print('Passed',len(cases),'AVR diagonal melee/control cases')
 finally:
  if api:api.close()
  if proc.poll() is None:proc.terminate()
  proc.wait();log.close()
if __name__=='__main__':main()
