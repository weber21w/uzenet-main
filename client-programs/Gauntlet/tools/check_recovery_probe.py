"""Native melee-recovery movement-probe scratch regression."""
import json,socket,struct,subprocess,time,shutil
from check_emulator import Api,ROOT
OUT=ROOT/'default'

def main():
 d=ROOT/'build/order3119-avr';d.mkdir(exist_ok=True)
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
  api.command('LOAD_ROM WAIT '+(d/'GAUNT128.UZE').as_posix());run('PlayerTick')
  regs=api.command('READ_REGS');sp=regs['sp'];pc=sym['PlayerTick']//2
  put('SPIRAM',97088+0x100,bytes([128])*32);put('SPIRAM',11840,bytes(3840))
  cursor=(sym['s240_cache']&4095)+520+0x75-0x60
  cases=[]
  for who in (0,1):
   for attack in (18,180):
    for buttons in (0,64,80,320):
     write('player_health',1000,2);write('player_px',208,2);write('player_py',184,2)
     write('player_attack',attack);write('player_transition',0);write('player_exit',0)
     write('interaction_work',0);write('player_dirty',0)
     put('SRAM',sym['shots'],bytes([0,0,0,0,0,20])*2)
     put('SRAM',cursor,bytes([67]));put('SRAM',sp+1,pc.to_bytes(2,'big'))
     api.command(f'WRITE_REG R24 {buttons&255}');api.command(f'WRITE_REG R25 {buttons>>8}');api.command(f'WRITE_REG R22 {who}')
     api.command('STEP_INTO');run('PlayerTick')
     expected=who if attack==18 and buttons in (64,80) else 67
     actual=api.memory('SRAM',cursor,1)[0]
     assert actual==expected and (read('player_px',2),read('player_py',2))==(208,184),(who,attack,buttons,actual,expected)
     cases.append(dict(who=who,attack=attack,buttons=buttons,cursor=actual))
     api.command('WRITE_MEM IO 93 '+str(sp&255)+' '+str(sp>>8))
  import hashlib
  report=dict(passed=True,binary_sha256=hashlib.sha256((OUT/'GAUNT128.UZE').read_bytes()).hexdigest(),cases=cases,scope='16 native recovery/stun/idle/fire fixtures, both player indices; recovery updates shared cursor without displacement. ROM write observed independently at $8723.')
  (ROOT/'build/order3119-avr.json').write_text(json.dumps(report,indent=2)+'\n');print('Passed',len(cases),'recovery probe cases')
 finally:
  if api:api.close()
  if proc.poll() is None:proc.terminate()
  proc.wait();log.close()
if __name__=='__main__':main()
