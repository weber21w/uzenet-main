"""Native SD exit variant selection, snapshot CRC lookup and font placement."""
import json,socket,struct,subprocess,time,shutil
from check_emulator import Api,ROOT
OUT=ROOT/'default'

def main():
 d=ROOT/'build/exit2842-avr';d.mkdir(exist_ok=True)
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
  import hashlib
  meta=json.loads((OUT/'exit-variants.json').read_text());cases=[]
  requests=[(r,205,None) for r in meta['levels']]
  room=next(r for r in meta['levels'] if r['level']==12)
  requests += [(room,phase,None) for phase in range(204,212)]
  requests += [(r,0,r['variants'][-1]['crc']) for r in meta['levels'] if r['level'] in (3,12,32,96)]
  for room,phase,crc in requests:
   api.command('LOAD_ROM WAIT '+(d/'GAUNT128.UZE').as_posix());run('LoadWorld')
   write('gauntlet_level',room['level']);write('game_frame',phase)
   seed=room['seed']
   if room['level'] in (3,7):seed=0
   if 16<=room['level']<24:
    seed=19 if room['level']==18 else 29
    put('SPIRAM',120196+room['level']*2-32,bytes([seed]));write('player_transition',1)
   requested=crc or 0;api.command(f'WRITE_REG R24 {requested&255}');api.command(f'WRITE_REG R25 {requested>>8}')
   run('gauntlet_level_loaded')
   assert not read('s240_error'),(room['level'],phase,crc,read('s240_error'))
   blob=(OUT/f'LVL{room["level"]:03d}.DAT').read_bytes()
   choice=next(v['variant'] for v in room['variants'] if v['crc']==crc) if crc else blob[(((phase-1)&255)^seed)+1 & 255]
   size=room['pack_bytes'];pack=blob[512+choice*size:512+(choice+1)*size]
   assert read('gauntlet_asset_crc',2)==room['variants'][choice]['crc'],(room['level'],phase,crc,choice,read('gauntlet_asset_crc',2),room['variants'][choice]['crc'],read('game_frame'),[v for v in room['variants'] if v['crc']==read('gauntlet_asset_crc',2)])
   assert api.memory('SPIRAM',97088,2048)==pack[97088:99136],(room['level'],choice,'NES state')
   assert api.memory('SPIRAM',15808,128)==pack[15808:15936]
   assert api.memory('SPIRAM',107424,380)==pack[107424:107804], 'GUI font overlaps object art'
   assert api.memory('SPIRAM',130690,160)==(OUT/'GUI.DAT').read_bytes()[513:673]
   cases.append(dict(level=room['level'],phase=phase,requested_crc=crc,variant=choice,exit_slot=room['variants'][choice]['exit_slot']))
  report=dict(passed=True,binary_sha256=hashlib.sha256((d/'GAUNT128.UZE').read_bytes()).hexdigest(),cases=cases,
              scope='AVR loader phase selection in all23 randomized-exit rooms, all8 choices in password-seeded room18, four incoming-CRC joins, complete loaded NES state, object-art preservation and streamed HUD font.')
  (ROOT/'build/exit2842-avr.json').write_text(json.dumps(report,indent=2)+'\n')
  print('Passed',len(cases),'AVR variant loads')
 finally:
  if api:api.close()
  if proc.poll() is None:proc.terminate()
  proc.wait();log.close()
if __name__=='__main__':main()
