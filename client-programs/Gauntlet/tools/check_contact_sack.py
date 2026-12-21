"""AVR regression for native sack pickup alongside ordered NES contact lookup."""
import json,socket,struct,subprocess,time,shutil
from check_emulator import Api,ROOT
OUT=ROOT/'build/tas709-prototype'

def main():
 d=ROOT/'build/contact-sack709-avr';d.mkdir(exist_ok=True)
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
  write('player_count',1);write('player_px',64,2);write('player_py',64,2)
  write('player_x',8);write('player_y',8);write('player_health',800,2)
  write('player_keys',0);write('player_bombs',0);write('player_treasure',0,2)
  write('player_attack',0);write('interaction_work',0);write('monster_work_limit',0)
  put('SPIRAM',97088+0x100,bytes([128])*32)
  put('SPIRAM',11840+9*64+9,bytes([2]))
  put('SPIRAM',15808+1,bytes([0x4a]))
  put('SPIRAM',120230,struct.pack('<BBBBH',8,8,2,3,5))
  api.command('WRITE_REG R24 0');api.command('WRITE_REG R25 0')
  run('gauntlet_frame_ready')
  values=[read('player_keys'),read('player_bombs'),read('player_treasure',2)]
  assert values==[2,3,5],values
  assert api.memory('SPIRAM',15809,1)==bytes([0])
  assert api.memory('SPIRAM',120230,6)==bytes(6)
  report=dict(passed=True,inventory=values,scope='Native player2 sack picked up through contact fallback; no NES list entry. Not a full multiplayer test.')
  (ROOT/'build/contact-sack709.json').write_text(json.dumps(report,indent=2))
  print(json.dumps(report))
 finally:
  if api:api.close()
  if proc.poll() is None:proc.terminate()
  proc.wait();log.close()
if __name__=='__main__':main()
