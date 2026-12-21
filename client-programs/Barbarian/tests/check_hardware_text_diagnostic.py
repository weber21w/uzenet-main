"""Run the RAM-independent text probe with and without external RAM."""
from pathlib import Path
import json,shutil,socket,subprocess,sys,time
R=Path(__file__).resolve().parents[1];O=R/'build/hardware-white/text-diagnostic'
sys.path.insert(0,str(R.parent/'SFA2/tools'));from emulator_api import Api
sym={p[-1]:int(p[0],16)&65535 for line in (O/'Barbarian.sym').read_text().splitlines() if len(p:=line.split())==3}
reports=[]
for name,mode in [('128k',3),('no-ram',1)]:
 folder=O/name;folder.mkdir(exist_ok=True)
 for source in (O/'BARBDIAG.UZE',R/'default/BARBARIN.UZE'):shutil.copy2(source,folder/source.name)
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
  api.frames(360)
  assert api.memory('SRAM',sym['diagnosticReady'],1)==b'\1'
  records=api.memory('SRAM',sym['diagnosticResults'],80)
  actual=[records[i*8+4] for i in range(10)]
  assert actual==[int(mode==3)]*10,(name,actual)
  single=list(api.memory('SRAM',sym['diagnosticSingle'],2));assert single==[int(mode==3)]*2
  assert api.memory('SRAM',sym['diagnosticMount'],1)==b'\0'
  mode_bytes=list(api.memory('SRAM',sym['diagnosticMode'],2))
  # CUzeBox's disabled-capacity model can still answer mode-register reads;
  # actual absent hardware normally floats MISO high. Capacity checks above
  # must fail regardless of that peripheral-model detail.
  if mode==3:assert mode_bytes==[64,64],mode_bytes
  api.screenshot(folder/'screen.png')
  # Text video stores flash tile addresses in internal SRAM, so failures can
  # still be read with no SPI RAM present. Check an independently read label.
  tile=api.memory('SRAM',sym['vram']+(4*40+24)*2,2)
  expected=sym['diagnosticFont']+(ord('P' if mode==3 else 'F')-32)*48
  assert int.from_bytes(tile,'little')==expected,(name,tile,expected)
  reports.append(dict(case=name,passed=True,transfer_passes=actual,single=single,modes=mode_bytes))
 finally:
  if api:api.close()
  proc.terminate();proc.wait(timeout=10)
(O/'test-results.json').write_text(json.dumps(reports,indent=2)+'\n');print(json.dumps(reports))
