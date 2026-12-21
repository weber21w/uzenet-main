"""Compare AVR health decay with the original 6502 routine, plus pause/death."""
import json,socket,subprocess,shutil,time,struct
from check_emulator import Api,ROOT,OUT
from health_reference import health_step

def main():
 d=ROOT/'build/health-check';d.mkdir(exist_ok=True)
 for pattern in ('*.exe','*.dll','GAUNT128.UZE','LVL000.DAT','MUS*.DAT','SPEECH.DAT','GUI.DAT','HEROES.DAT','PAUSE.DAT'):
  for p in OUT.glob(pattern):shutil.copy2(p,d/p.name)
 with socket.socket() as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
 (d/'config.cfg').write_text(f'ApiServer=1\nApiServerPort={port}\nSystemMessages=0\nRenderPath=3\nFrameMerge=0\nFrameRateLimiter=0\nSpiRamPagesMode=3\nAudioMasterVolume=0\n')
 startup=subprocess.STARTUPINFO();startup.dwFlags|=subprocess.STARTF_USESHOWWINDOW;startup.wShowWindow=0
 log=(d/'emulator.log').open('w');proc=subprocess.Popen([str(d/'cuzebox.exe'),str(d/'GAUNT128.UZE')],cwd=d,startupinfo=startup,stdout=log,stderr=log)
 api=None;report={'passed':False,'cases':[]}
 try:
  for _ in range(100):
   try:api=Api(port);break
   except OSError:time.sleep(.1)
  assert api
  sym={v[2]:int(v[0],16) for line in (OUT/'Gauntlet.sym').read_text().splitlines() if len(v:=line.split())==3}
  regions=json.loads((OUT/'level1.json').read_text())['regions']
  def read(n,z=1):return int.from_bytes(api.memory('SRAM',sym[n],z),'little')
  def put(region,a,data):
   for i in range(0,len(data),128):api.command(f'WRITE_MEM {region} {a+i} '+' '.join(map(str,data[i:i+128])))
  def write(n,v,z=1):put('SRAM',sym[n]&4095,v.to_bytes(z,'little'))
  def other(offset,v,z=1):put('SRAM',(sym['other']+offset)&4095,v.to_bytes(z,'little'))
  def run(n):api.command(f'RUN_TO {sym[n]//2}');api.wait()
  def step(mask=0):api.command(f'SET_INPUT 0 {mask} 1000');api.command('STEP_INTO');run('gauntlet_frame_ready')
  api.command('LOAD_ROM WAIT '+(d/'GAUNT128.UZE').as_posix());run('gauntlet_frame_ready')
  put('SRAM',sym['active_bits']&4095,bytes(16));write('monster_active',0);write('monster_work_limit',0)
  put('SPIRAM',regions['LEVEL_OCCUPANCY'],bytes(3840));put('SPIRAM',11840,bytes(3840))
  for clock in (0,1,30,59):
   for hp in (0,1,255,256,820,9999):
    for frames in (1,2):
     write('player_health',9999,2);write('player_exit',0);write('player_count',1)
     api.command('STEP_INTO');run('HealthTick')
     write('health_clock',clock);write('player_health',hp,2);other(4,256,2);other(27,0);write('player_count',2)
     # Invulnerability must not suppress passive decay.
     write('player_invulnerable',60);api.command(f'WRITE_REG R24 {frames}');run('gauntlet_frame_ready')
     actual=(read('player_health',2),int.from_bytes(api.memory('SRAM',sym['other']+4,2),'little'),read('health_clock'))
     expected=health_step(clock,(hp,256),frames=frames)
     assert actual==expected,(clock,hp,frames,actual,expected)
     report['cases'].append({'clock':clock,'health':hp,'frames':frames,'result':actual})
  # An exited hero is exempt, while the other continues losing health.
  write('player_health',9999,2);write('player_count',1);api.command('STEP_INTO');run('HealthTick')
  write('health_clock',0);write('player_health',20,2);write('player_exit',1);other(4,20,2);other(27,0);write('player_count',2)
  run('gauntlet_frame_ready');assert read('player_health',2)==20 and int.from_bytes(api.memory('SRAM',sym['other']+4,2),'little')==19
  report['exited_player_exempt']=True
  write('player_exit',0);write('player_count',1);write('player_health',100,2);write('health_clock',37)
  for _ in range(3):step(0)
  for _ in range(3):step(8)
  assert read('monster_paused')==1
  frozen=(read('health_clock'),read('player_health',2));api.frames(120);run('gauntlet_frame_ready')
  assert frozen==(read('health_clock'),read('player_health',2));report['pause_freezes_clock']=True
  for _ in range(3):step(0)
  for _ in range(3):step(8)
  assert not read('monster_paused')
  # Terminal passive damage enters the existing death/sack path on the next update.
  write('health_clock',0);write('player_health',1,2);write('dead_players',0)
  step();assert read('player_health',2)==0
  step();assert read('dead_players')&1
  assert api.memory('SPIRAM',15808,1)==bytes([0x4a]);report['starvation_death_sack']=True
  report['missed_frames']=read('s240_missed');assert not report['missed_frames'];report['passed']=True
 finally:
  (d/'report.json').write_text(json.dumps(report,indent=2))
  if api:api.close()
  proc.terminate();proc.wait();log.close()
 print(json.dumps({k:v for k,v in report.items() if k!='cases'},indent=2));print('6502/AVR health cases:',len(report['cases']))
if __name__=='__main__':main()
