"""Verify every resident pose/runtime byte in the actual 128 KiB AVR boot."""
from pathlib import Path
import hashlib,json,os,socket,subprocess,sys,time
R=Path(__file__).resolve().parents[1];O=R/'build/render50-resident-assets';O.mkdir(parents=True,exist_ok=True)
sys.path.insert(0,str(R.parent/'SFA2/tools'));from emulator_api import Api
layout=json.loads((R/'data/platform-layout.json').read_text());regions={v['name']:v for v in layout['regions']}
source=(R/'data/BARB-SPC.DAT').read_bytes();poses=json.loads((R/'data/pose-resident.json').read_text())['pose_bytes']
with socket.socket() as probe:probe.bind(('127.0.0.1',0));port=probe.getsockname()[1]
(O/'config.cfg').write_text('SpiRamPagesMode=3\nResidentBootloader=0\nFrameRateLimiter=0\n')
rom=(R/'default/BARBARIN.UZE').read_bytes();(O/'BARBARIN.UZE').write_bytes(rom)
startup=None
if sys.platform=='win32':
 startup=subprocess.STARTUPINFO();startup.dwFlags|=subprocess.STARTF_USESHOWWINDOW;startup.wShowWindow=0
proc=subprocess.Popen([str(R.parent/'SFA2/default/cuzebox.exe') if sys.platform=='win32' else '/home/datastream/dev/cuzebox-ex/cuzebox','--headless','--paused','--config',str(O/'config.cfg'),'--api-port',str(port),str(O/'BARBARIN.UZE')],cwd=O,env=dict(os.environ,SDL_VIDEODRIVER="dummy",SDL_AUDIODRIVER="dummy"),startupinfo=startup,stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
api=None;report=dict(passed=False,rom_sha256=hashlib.sha256(rom).hexdigest(),regions=[])
try:
 for _ in range(100):
  try:api=Api(port);break
  except OSError:time.sleep(.1)
 assert api
 api.frames(600)
 runtime_end=poses+regions['runtime']['bytes']
 for name,expected in [('sprites0',source[:regions['sprites0']['bytes']]),('sprites1',source[regions['sprites0']['bytes']:poses]),
                       ('runtime',source[poses:runtime_end]),('frontend',source[runtime_end:]),
                       ('effects',(R/'data/BARB-SFX.DAT').read_bytes()),('music',(R/'data/BARB-SCORE.DAT').read_bytes())]:
  region=regions[name];assert len(expected)==region['bytes']
  texts=[f"READ_MEM SPIRAM {region['address']+at} {min(256,len(expected)-at)}" for at in range(0,len(expected),256)]
  actual=bytearray()
  for at in range(0,len(texts),8):
   for response in api.commands(texts[at:at+8]):actual.extend(response['values'])
  assert actual==expected,(name,next((i for i,(a,b) in enumerate(zip(actual,expected)) if a!=b),None))
  report['regions'].append(dict(name=name,bytes=len(actual),sha256=hashlib.sha256(actual).hexdigest()))
 report.update(passed=True,pose_bytes=poses,runtime_bytes=regions['runtime']['bytes'],spi_bytes=131072)
 print(report)
finally:
 (O/'results.json').write_text(json.dumps(report,indent=2)+'\n')
 if api:api.close()
 proc.terminate();proc.wait(timeout=10)
