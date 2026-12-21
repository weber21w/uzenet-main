"""Verify the independent hardware probe succeeds and visibly reports failures."""
from pathlib import Path
import json,shutil,socket,subprocess,sys,time
R=Path(__file__).resolve().parents[1];O=R/'build/hardware-white/diagnostic'
sys.path.insert(0,str(R.parent/'SFA2/tools'));from emulator_api import Api
sym={p[-1]:int(p[0],16)&65535 for line in (O/'Barbarian.sym').read_text().splitlines() if len(p:=line.split())==3}
results=[]
for name,mode,game,stage,color in [('128k',3,True,9,None),('no-ram',1,True,3,7),('missing-game',3,False,5,31)]:
 folder=O/name;folder.mkdir(exist_ok=True)
 shutil.copy2(O/'BARBDIAG.UZE',folder/'BARBDIAG.UZE')
 if game:shutil.copy2(R/'default/BARBARIN.UZE',folder/'BARBARIN.UZE')
 elif (folder/'BARBARIN.UZE').exists():(folder/'BARBARIN.UZE').unlink()
 (folder/'config.cfg').write_text(f'SpiRamPagesMode={mode}\nResidentBootloader=0\nFrameRateLimiter=0\n')
 with socket.socket() as probe:probe.bind(('127.0.0.1',0));port=probe.getsockname()[1]
 startup=subprocess.STARTUPINFO();startup.dwFlags|=subprocess.STARTF_USESHOWWINDOW;startup.wShowWindow=0
 proc=subprocess.Popen([str(R.parent/'SFA2/default/cuzebox.exe'),'--headless','--paused','--config',str(folder/'config.cfg'),
 '--api-port',str(port),str(folder/'BARBDIAG.UZE')],cwd=folder,startupinfo=startup,stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
 api=None
 try:
  for _ in range(100):
   try:api=Api(port);break
   except OSError:time.sleep(.1)
  assert api
  api.frames(600)
  actual=api.memory('SRAM',sym['diagnosticStage'],1)[0]
  assert actual==stage,(name,actual,stage)
  if color is not None:assert api.memory('SRAM',sym['walk_palette'],16)==bytes([color])*16
  else:
   assert api.memory('SRAM',sym['diagnosticReady'],1)==b'\1'
   title=json.loads((O/'build.json').read_text())['title_slot']
   assert api.memory('SPIRAM',0,13696)==(R/'data/BARB-GFX.DAT').read_bytes()[title*13696:(title+1)*13696]
   api.command('SET_INPUT 0 8 10');api.frames(5)
   assert api.memory('SRAM',sym['walk_palette'],16)==bytes([0x38])*16
   api.command('SET_INPUT 0 0 1');api.frames(5)
  api.screenshot(folder/'screen.png')
  results.append(dict(case=name,stage=actual,passed=True))
 finally:
  if api:api.close()
  proc.terminate();proc.wait(timeout=10)
(O/'test-results.json').write_text(json.dumps(results,indent=2)+'\n');print(json.dumps(results))
