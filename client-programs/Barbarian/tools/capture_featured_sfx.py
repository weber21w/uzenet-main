"""Capture the combined menu and controlled ending portrait in the real AVR."""
from pathlib import Path
import hashlib,json,re,shutil,socket,subprocess,sys,time
R=Path(__file__).resolve().parents[1];out=R/'build/featured-sfx-cleanup/gameplay';out.mkdir(exist_ok=True)
sys.path.insert(0,str(R.parent/'SFA2/tools'));from emulator_api import Api
for name in ('BARBARIN.UZE','Barbarian.sym'):shutil.copyfile(R/'default'/name,out/name)
sym={p[-1]:int(p[0],16)&65535 for line in (out/'Barbarian.sym').read_text().splitlines() if len(p:=line.split())==3}
with socket.socket() as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
(out/'config.cfg').write_text('SpiRamPagesMode=8\nResidentBootloader=0\nFrameRateLimiter=0\n')
startup=subprocess.STARTUPINFO();startup.dwFlags|=subprocess.STARTF_USESHOWWINDOW;startup.wShowWindow=0
proc=subprocess.Popen([str(R.parent/'SFA2/default/cuzebox.exe'),'--headless','--paused','--config',str(out/'config.cfg'),
 '--api-port',str(port),str(out/'BARBARIN.UZE')],cwd=out,startupinfo=startup,stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
api=None
try:
 for _ in range(100):
  try:api=Api(port);break
  except OSError:time.sleep(.1)
 assert api
 def value(n):return api.memory('SRAM',sym[n],1)[0]
 def run(n):api.command('STEP_INTO');api.command(f'RUN_TO {sym[n]//2}');api.wait()
 def tap(button):api.command(f'SET_INPUT 0 {button} 3');api.frames(20);api.command('SET_INPUT 0 0 1');api.frames(3)
 import math,wave
 sys.path.insert(0,str(R/'tools'));from adpcm_codec import decode_precedent
 api.frames(600);tap(1);api.frames(90)
 state=re.search(r'typedef struct\{\s*/\* Keep hot fields.*?\} BarbarianState;',(R/'Barbarian.h').read_text(),re.S)[0]
 fields={};size=0
 for kind,name in re.findall(r'\b(s8|s16|u16|s32)\s+(\w+)\s*;',state):
  count={'s8':1,'s16':2,'u16':2,'s32':4}[kind];fields[name]=(size,count);size+=count
 directory=[int(v) for pair in re.findall(r'(?m)^\s*(\d+),(\d+),',(R/'data/sfx-dir.inc').read_text()) for v in pair]
 bank=(R/'data/BARB-SND.DAT').read_bytes();played=[];gain=88
 def put(name,v,index=0):api.command(f'WRITE_MEM SRAM {(sym[name]+index)&4095} {v}')
 for sample,name,slot in ((0,'bell',0),(21,'prepare',1)):
  put('barbFrontend',0);put('menuDirty',0);run('BarbarianTick')
  fixture=bytearray(api.memory('SRAM',sym['barb'],size))
  for field,v in dict(GOTOU=16,partie=2,demo=0,IA=0,randSeed=1234).items():
   at,n=fields[field];fixture[at:at+n]=v.to_bytes(n,'little')
  api.command(f'WRITE_MEM SRAM {sym["barb"]&4095} '+' '.join(map(str,fixture)))
  run('AudioPlay');assert api.command('READ_REGS')['regs'][22]==21
  for i in range(2):
   put('spiram_adpcm_sfx_active',2 if i!=slot else 0,i);put('spiram_adpcm_sfx_volume',0,i)
   put('channels',1 if i==slot else 2,i);put('audio_sfx_head',value('audio_sfx_tail') if i==0 else api.memory('SRAM',sym['audio_sfx_tail']+1,1)[0],i)
  put('barbSidEnabled',0);put('spiram_adpcm_music_volume',0)
  api.command('WRITE_REG R24 1');api.command(f'WRITE_REG R22 {sample}');api.command('WRITE_REG R20 0')
  api.command('AUDIO_DEBUG ENABLE');api.command('AUDIO_DEBUG CLEAR');api.command('STEP_OUT');api.wait()
  end,n=directory[sample*2:sample*2+2];start=end-n
  assert int.from_bytes(api.memory('SRAM',sym['barbAudioStarts']+slot*2,2),'little')==start
  assert int.from_bytes(api.memory('SRAM',sym['barbAudioLengths']+slot*2,2),'little')==n
  put('barbFrontend',2);put('menuDirty',0);put('spiram_adpcm_sfx_active',0,1-slot);put('spiram_adpcm_sfx_volume',0,1-slot)
  samples=bytearray();seq=0
  for _ in range(math.ceil(n*4/15180*60)+5):
   api.frames(1);status=api.command('AUDIO_DEBUG STATUS');assert seq>=status['first_seq']
   while True:
    packet=api.command(f'AUDIO_DEBUG READ {seq} 256')
    if not packet['count']:break
    samples.extend(e['value'] for e in packet['events']);seq=packet['next_seq']
  api.command('AUDIO_DEBUG DISABLE')
  expected=bytes(128+v*gain//256-gain//2 for v in decode_precedent(bank[start:end],2,n*4))
  with wave.open(str(out/f'{name}-gameplay.wav'),'wb') as f:
   f.setparams((1,1,15180,len(samples),'NONE','uncompressed'));f.writeframes(samples)
  at=bytes(samples).find(expected);assert at>=0,(name,'DAC mismatch',len(samples),len(expected))
  assert all(v==128 for v in samples[at+len(expected):]),(name,'Non-neutral tail')
  assert api.memory('SRAM',sym['audio_sfx_underruns']+slot,1)==b'\0'
  played.append(dict(name=name,slot=slot,exact_dac_match=True,neutral_tail=True,underruns=0,samples=len(expected)))
 report=dict(passed=True,rom_sha256=hashlib.sha256((out/'BARBARIN.UZE').read_bytes()).hexdigest(),effects=played)
 (out/'report.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report))
finally:
 if api:api.close()
 proc.terminate();proc.wait(timeout=10)
