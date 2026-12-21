"""Native SD exit variant selection, snapshot CRC lookup and font placement."""
import json,socket,struct,subprocess,time,shutil,sys
import check_emulator
from check_emulator import Api,ROOT
OUT=ROOT/'default'
FIRMWARE=ROOT/sys.argv[1] if len(sys.argv)>1 else OUT
check_emulator.OUT=FIRMWARE

def main():
 d=ROOT/('build/move15873/loader-before' if FIRMWARE!=OUT else 'build/move15873/loader');d.mkdir(exist_ok=True)
 for pattern in ('GAUNT128.UZE','LVL*.DAT','MUS*.DAT','SPEECH.DAT','GUI.DAT','HEROES.DAT','PAUSE.DAT','ROUTES.DAT'):
  for p in OUT.glob(pattern):shutil.copy2(p,d/p.name)
 shutil.copy2(FIRMWARE/'GAUNT128.UZE',d/'GAUNT128.UZE')
 with socket.socket() as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
 (d/'config.cfg').write_text(f'ApiServer=1\nApiServerPort={port}\nSystemMessages=0\nDisplayGameOnly=1\nRenderPath=3\nFrameMerge=0\nFrameRateLimiter=0\nSpiRamPagesMode=3\nAudioMasterVolume=0\n')
 startup=subprocess.STARTUPINFO();startup.dwFlags|=subprocess.STARTF_USESHOWWINDOW;startup.wShowWindow=0
 log=(d/'emulator.log').open('w');proc=subprocess.Popen([str(ROOT/'default/cuzebox.exe'),str(d/'GAUNT128.UZE')],cwd=d,startupinfo=startup,stdout=log,stderr=log)
 api=None;report={'passed':False}
 try:
  end=time.monotonic()+20
  while api is None:
   try:api=Api(port)
   except OSError:
    if time.monotonic()>end:raise
    time.sleep(.1)
  sym={v[2]:int(v[0],16) for line in (FIRMWARE/'Gauntlet.sym').read_text().splitlines() if len(v:=line.split())==3}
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
  room=next(r for r in meta['levels'] if r['level']==48)
  requests=[(room,phase,None,seed) for phase in (1,215,255) for seed in (0,123,252)]
  requests += [(room,215,room['variants'][-1]['crc'],252)]
  for room,phase,crc,seed in requests:
   api.command('LOAD_ROM WAIT '+(d/'GAUNT128.UZE').as_posix());run('LoadWorld')
   write('gauntlet_level',room['level']);write('game_frame',phase)
   write('player_transition',1);put('SPIRAM',97088+8,bytes([seed]))
   requested=crc or 0;api.command(f'WRITE_REG R24 {requested&255}');api.command(f'WRITE_REG R25 {requested>>8}')
   run('gauntlet_level_loaded')
   assert not read('s240_error'),(room['level'],phase,crc,read('s240_error'))
   blob=(OUT/f'LVL{room["level"]:03d}.DAT').read_bytes()
   choice=next(v['variant'] for v in room['variants'] if v['crc']==crc) if crc else blob[(((phase-1)&255)^seed)+1 & 255]
   size=room['pack_bytes'];pack=blob[512+choice*size:512+(choice+1)*size]
   assert read('gauntlet_asset_crc',2)==room['variants'][choice]['crc'],(room['level'],phase,crc,choice,read('gauntlet_asset_crc',2),room['variants'][choice]['crc'],read('game_frame'),[v for v in room['variants'] if v['crc']==read('gauntlet_asset_crc',2)])
   expected=bytearray(pack[97088:99136]);expected[8]=seed
   assert api.memory('SPIRAM',97088,2048)==expected,(room['level'],choice,'NES state and retained seed')
   assert api.memory('SPIRAM',15808,128)==pack[15808:15936]
   assert api.memory('SPIRAM',107424,380)==pack[107424:107804], 'GUI font overlaps object art'
   assert api.memory('SPIRAM',130690,160)==(OUT/'GUI.DAT').read_bytes()[513:673]
   cases.append(dict(seed=seed,level=room['level'],phase=phase,requested_crc=crc,variant=choice,exit_slot=room['variants'][choice]['exit_slot']))
  report=dict(passed=True,binary_sha256=hashlib.sha256((d/'GAUNT128.UZE').read_bytes()).hexdigest(),cases=cases,
              scope='AVR loader: retained menu seed at three values and phases, CRC join override, complete loaded NES state, object art and font.')
  (ROOT/'build/move15873/loader.json').write_text(json.dumps(report,indent=2)+'\n')
  print('Passed',len(cases),'AVR variant loads')
 finally:
  if api:api.close()
  if proc.poll() is None:proc.terminate()
  proc.wait();log.close()
if __name__=='__main__':main()
