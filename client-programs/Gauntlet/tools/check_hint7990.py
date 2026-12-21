"""Orb-hint intermission input and clock regression."""
import json,socket,struct,subprocess,time,shutil
from check_emulator import Api,ROOT
OUT=ROOT/'default'

def main():
 d=ROOT/'build/hint7990-native';d.mkdir(exist_ok=True)
 for pattern in ('*.exe','*.dll','GAUNT128.UZE','LVL000.DAT','MUS*.DAT','SPEECH.DAT','GUI.DAT','HEROES.DAT','PAUSE.DAT','ROUTES.DAT'):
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
  off['LEVEL_MAP']=4128
  def read(n,z=1):return int.from_bytes(api.memory('SRAM',sym[n]&4095,z),'little')
  def put(region,a,data):
   for i in range(0,len(data),128):api.command(f'WRITE_MEM {region} {(a+i)&4095 if region=="SRAM" else a+i} '+' '.join(map(str,data[i:i+128])))
  def write(n,v,z=1):put('SRAM',sym[n]&4095,v.to_bytes(z,'little'))
  def run(n):api.command(f'RUN_TO {sym[n]//2}');api.wait()
  def step(mask=0):
   api.command(f'SET_INPUT 0 {mask} 20');api.command('STEP_INTO');run('gauntlet_update_begin');run('gauntlet_frame_ready')
  import hashlib,itertools
  cases=[]
  def poll(mask):
   run('ReadJoypad');write('joypad1_status_lo',mask,2);write('joypad2_status_lo',0,2);api.command('STEP_INTO')
  for flags,phase,delay,held in itertools.product((128,144),(0,254),(0,1,5),(0,3)):
   api.command('LOAD_ROM WAIT '+(d/'GAUNT128.UZE').as_posix());run('gauntlet_frame_ready')
   write('gauntlet_level',25);write('gauntlet_level_request',26);write('player_transition',1);write('game_frame',phase)
   put('SPIRAM',97088+0xc4,bytes([flags]));api.command('STEP_INTO');run('gauntlet_hint_ready')
   before=read('game_frame')
   # Initial display NMI precedes input acceptance, even when Start is held.
   poll(8);run('RouteTick');assert read('game_frame')==(before+1)&255
   for _ in range(delay):poll(0);run('RouteTick')
   poll(8);run('RouteTick');expected=(before+delay+2)&255
   assert read('game_frame')==expected
   for _ in range(held):poll(8);run('RouteTick');assert read('game_frame')==expected
   poll(0);run('gauntlet_route_ready');assert read('game_frame')==expected
   assert read('gauntlet_level_request')==26
   cases.append(dict(flags=flags,start=before,delay=delay,release_hold=held,phase=expected))
  report=dict(passed=True,cases=cases,binary_sha256=hashlib.sha256((d/'GAUNT128.UZE').read_bytes()).hexdigest(),scope='Hint flag wins over results flag; initial display NMI plus input polls advance phase modulo256; Start release wait freezes phase; map receives unchanged destination. Artwork remains the existing stats placeholder.')
  (ROOT/'build/hint7990-native.json').write_text(json.dumps(report,indent=2)+'\n');print('Passed',len(cases),'orb-hint input/clock cases')
 finally:
  if api:api.close()
  if proc.poll() is None:proc.terminate()
  proc.wait();log.close()
if __name__=='__main__':main()
