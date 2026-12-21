"""Native loading checks for uncovered-object rooms."""
import json,socket,subprocess,time,shutil,sys
import check_emulator
from check_emulator import Api,ROOT
OUT=ROOT/'default'
FIRMWARE=ROOT/sys.argv[1] if len(sys.argv)>1 else OUT
check_emulator.OUT=FIRMWARE

def main():
 d=ROOT/'build/object-audit/loads';d.mkdir(parents=True,exist_ok=True)
 for pattern in ('GAUNT128.UZE','LVL000.DAT','LVL031.DAT','LVL046.DAT','LVL081.DAT','LVL099.DAT','MUS*.DAT','SPEECH.DAT','GUI.DAT','HEROES.DAT','PAUSE.DAT','ROUTES.DAT'):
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
  def put(region,a,data):
   for i in range(0,len(data),128):api.command(f'WRITE_MEM {region} {(a+i)&4095 if region=="SRAM" else a+i} '+' '.join(map(str,data[i:i+128])))
  def run(n):api.command(f'RUN_TO {sym[n]//2}');api.wait()
  from level_pack import read_level_pack
  def read(n,z=1):return int.from_bytes(api.memory('SRAM',sym[n]&4095,z),'little')
  def write(n,v,z=1):put('SRAM',sym[n]&4095,v.to_bytes(z,'little'))
  api.command('LOAD_ROM WAIT '+(d/'GAUNT128.UZE').as_posix());run('gauntlet_level_loaded')
  write('player_enabled',0);write('monster_paused',2);run('gauntlet_frame_ready')
  cases=[]
  for level in (31,46,81,99):
   write('gauntlet_level_request',level);run('gauntlet_level_loaded')
   assert read('gauntlet_level')==level and not read('s240_error'),('load',level)
   pack=read_level_pack(d/f'LVL{level:03d}.DAT',crc=read('gauntlet_asset_crc',2))
   for address,size in ((32,4096),(4128,7680),(11840,3840),(15808,128),(97408,40),(96064,1024)):
    assert api.memory('SPIRAM',address,size)==pack[address:address+size],(level,address)
   cases.append(dict(level=level+1,crc=read('gauntlet_asset_crc',2),actors=sum(bool(pack[96064+i*8+2]) for i in range(128))))
   write('player_enabled',0);write('monster_paused',2);run('gauntlet_frame_ready')
  report=dict(passed=True,cases=cases,scope='Native SD load of rooms with new generators/strong grunts and dragon-tail art. Debug/attract entry excluded.')
  (d/'report.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report))
 finally:
  if api:api.close()
  if proc.poll() is None:proc.terminate()
  proc.wait();log.close()
if __name__=='__main__':main()
