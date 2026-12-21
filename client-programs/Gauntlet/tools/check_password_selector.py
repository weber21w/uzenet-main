"""Native SD exit variant selection, snapshot CRC lookup and font placement."""
import json,socket,struct,subprocess,time,shutil
from check_emulator import Api,ROOT
import sys
OUT=ROOT/(sys.argv[1] if len(sys.argv)>1 else 'default')
import check_emulator
check_emulator.OUT=OUT

def main():
 d=ROOT/'build/password-option/selector-native';d.mkdir(exist_ok=True)
 for pattern in ('GAUNT128.UZE','LVL*.DAT','MUS*.DAT','SPEECH.DAT','GUI.DAT','HEROES.DAT','PAUSE.DAT','ROUTES.DAT'):
  for p in OUT.glob(pattern):
   target=d/p.name
   if target.exists():target.unlink()
   if p.suffix=='.DAT':target.hardlink_to(p.resolve())
   else:shutil.copy2(p,target)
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
  sym={v[2]:int(v[0],16) for line in (OUT/'Gauntlet.sym').read_text().splitlines() if len(v:=line.split())==3}
  def read(n,z=1):return int.from_bytes(api.memory('SRAM',sym[n]&4095,z),'little')
  def put(region,a,data):
   for i in range(0,len(data),128):api.command(f'WRITE_MEM {region} {(a+i)&4095 if region=="SRAM" else a+i} '+' '.join(map(str,data[i:i+128])))
  def write(n,v,z=1):put('SRAM',sym[n]&4095,v.to_bytes(z,'little'))
  def run(n):api.command(f'RUN_TO {sym[n]//2}');api.wait()
  def step(mask=0):
   api.command(f'SET_INPUT 0 {mask} 20');api.command('STEP_INTO');run('gauntlet_update_begin');run('gauntlet_frame_ready')
  import hashlib
  meta=json.loads((ROOT/'default/exit-variants.json').read_text());cases=[]
  sys.path.insert(0,str(ROOT/'build/python'))
  from py65.devices.mpu6502 import MPU
  original=list((ROOT/'build/move17547/selector/probe-83d1.cpu').read_bytes())
  rooms=[r for r in meta['levels'] if r['level'] in (18,23)]
  requests=[(r,phase,seed,None) for r in rooms for phase in (0,1,133,255) for seed in (0,31)]
  requests += [(r,133,78,r['variants'][-1]['crc']) for r in rooms]
  for room,phase,seed,crc in requests:
   api.command('LOAD_ROM WAIT '+(d/'GAUNT128.UZE').as_posix());run('LoadWorld')
   write('gauntlet_level',room['level']);write('game_frame',phase)
   address=(0xa8+room['level']*2)&255
   put('SPIRAM',120196+address-0xc8,bytes([seed]));write('player_transition',1)
   cpu=MPU(memory=original.copy(),pc=0x83bd);cpu.x=room['level']*2
   cpu.memory[address]=seed if sym['gauntlet_passwords'] else room['seed'];cpu.memory[5]=(phase-1)&255;cpu.memory[0x26]=room['salt'];cpu.memory[0x75]=room['count']
   while cpu.pc!=0x83d1:cpu.step()
   expected_choice=cpu.a-1
   requested=crc or 0;api.command(f'WRITE_REG R24 {requested&255}');api.command(f'WRITE_REG R25 {requested>>8}')
   run('gauntlet_level_loaded')
   assert not read('s240_error'),(room['level'],phase,crc,read('s240_error'))
   blob=(OUT/f'LVL{room["level"]:03d}.DAT').read_bytes()
   choice=next(v['variant'] for v in room['variants'] if v['crc']==crc) if crc else expected_choice
   size=room['pack_bytes'];pack=blob[512+choice*size:512+(choice+1)*size]
   assert read('gauntlet_asset_crc',2)==room['variants'][choice]['crc'],(room['level'],phase,crc,choice,read('gauntlet_asset_crc',2),room['variants'][choice]['crc'],read('game_frame'),[v for v in room['variants'] if v['crc']==read('gauntlet_asset_crc',2)])
   assert api.memory('SPIRAM',97088+0x400,128)==pack[97088+0x400:97088+0x480],(room['level'],choice,'NES kinds')
   assert api.memory('SPIRAM',15808,128)==pack[15808:15936]
   assert api.memory('SPIRAM',107424,380)==pack[107424:107804], 'GUI font overlaps object art'

   cases.append(dict(level=room['level'],phase=phase,seed=seed,requested_crc=crc,variant=choice,exit_slot=room['variants'][choice]['exit_slot']))
  report=dict(passed=True,binary_sha256=hashlib.sha256((d/'GAUNT128.UZE').read_bytes()).hexdigest(),cases=cases,
              scope='Password exit seeds: disabled uses exported seed even with stale SPI symbols; enabled reads symbols. Four phases, two symbol values, two rooms, CRC joins.')
  (ROOT/'build/password-option/selector-native.json').write_text(json.dumps(report,indent=2)+'\n')
  print('Passed',len(cases),'AVR variant loads')
 finally:
  if api:api.close()
  if proc.poll() is None:proc.terminate()
  proc.wait();log.close()
if __name__=='__main__':main()
