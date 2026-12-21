import sys,json,socket,subprocess,shutil,time
sys.path.insert(0,str(__import__('pathlib').Path(__file__).resolve().parent))
from check_emulator import Api,ROOT,OUT
d=ROOT/'build/scanline-investigation';d.mkdir(exist_ok=True)
for pattern in ('*.exe','*.dll','GAUNT128.UZE','LVL000.DAT','MUS*.DAT','SPEECH.DAT','GUI.DAT','HEROES.DAT'):
 for p in OUT.glob(pattern):shutil.copy2(p,d/p.name)
with socket.socket() as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
(d/'config.cfg').write_text(f'ApiServer=1\nApiServerPort={port}\nSystemMessages=0\nRenderPath=3\nFrameRateLimiter=0\nSpiRamPagesMode=3\nAudioMasterVolume=0\n')
startup=subprocess.STARTUPINFO();startup.dwFlags|=subprocess.STARTF_USESHOWWINDOW;startup.wShowWindow=0
log=(d/'emulator.log').open('w');proc=subprocess.Popen([str(d/'cuzebox.exe'),str(d/'GAUNT128.UZE')],cwd=d,startupinfo=startup,stdout=log,stderr=log);api=None
try:
 for _ in range(100):
  try:api=Api(port);break
  except OSError:time.sleep(.1)
 assert api
 sym={v[2]:int(v[0],16) for line in (OUT/'Gauntlet.sym').read_text().splitlines() if len(v:=line.split())==3}
 def run(n):api.command(f'RUN_TO {sym[n]//2}');api.wait();return api.command('READ_REGS')['cycle']
 def write(n,v,z=1):api.command(f'WRITE_MEM SRAM {sym[n]&4095} '+' '.join(map(str,v.to_bytes(z,'little'))))
 run('s240_prefetch_probe_begin')
 initial=api.command('READ_REGS');registers=initial['regs'];stack=initial['sp']
 state=api.memory('SRAM',256,4096)
 names=[n for n in sym if n.startswith('Apu') or n.startswith('Speech') or n in ('link_rx_head','link_tx_left','sync_pulse')]
 addresses=sorted({sym[n]&65535 for n in names if 0x800100<=sym[n]<0x801100})
 alo,ahi=min(addresses),max(addresses)+1
 def put(a,data):
  for i in range(0,len(data),128):api.command(f'WRITE_MEM SRAM {(a+i)&4095} '+' '.join(map(str,data[i:i+128])))
 def invoke(label,fixture,address):
  put(256,state)
  for name,val in fixture.items():write(name,val)
  rr=registers.copy();rr[6]=address&255;rr[7]=(address>>8)&255;rr[12]=address>>16
  rr[16]=int(label=='s240_hsync_prefetch')
  for i,v in enumerate(rr):api.command(f'WRITE_REG R{i} {v}')
  start=api.command('READ_REGS')['cycle'];run('s240_prefetch_ready');end=api.command('READ_REGS')
  api.command('STEP_INTO');run('s240_prefetch_probe_begin')
  return api.memory('SRAM',alo,ahi-alo),end['cycle']-start,end['regs']
 fixtures=[]
 for mode in (0,1):
  for divider in (1,2):
   for triangle in (0,127,128,255):fixtures.append(dict(SpeechEnabled=0,ApuNoiseMode=mode,ApuNoiseDivider8=divider,ApuTriPhaseHi=triangle))
 for packed in (0,1,2,128,255):
  for read in (0,35,36,37):
   for sample in (0,1,128,255):fixtures.append(dict(SpeechEnabled=1,SpeechPacked=packed,SpeechRead=read,SpeechBuffer=sample))
 fixtures.append(dict(SpeechEnabled=2))
 spans=[]
 for i,fixture in enumerate(fixtures):
  address=(16384+i*517) if i%2 else (65532+i%5)
  old,old_cycles,_=invoke('s240_hsync_spi',fixture,address)
  new,new_cycles,rr=invoke('s240_hsync_prefetch',fixture,address)
  assert new==old,(i,fixture,[(alo+j,a,b) for j,(a,b) in enumerate(zip(old,new)) if a!=b])
  actual=bytes(rr[r] for r in (1,15,10,21,22,23));expected=api.memory('SPIRAM',address,6)
  assert actual==expected,(i,address,actual,expected)
  assert new_cycles-old_cycles==13,(old_cycles,new_cycles)
  spans.append([old_cycles,new_cycles])
 report=dict(passed=True,fixtures=len(fixtures),prefetch_bytes_verified=len(fixtures)*6,old_wrapper_cycles=sorted({r[0] for r in spans}),new_wrapper_cycles=sorted({r[1] for r in spans}),all_audio_and_speech_state_identical=True)
 (d/'prefetch-emulator.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))

finally:
 if api:api.close()
 proc.terminate();proc.wait();log.close()
