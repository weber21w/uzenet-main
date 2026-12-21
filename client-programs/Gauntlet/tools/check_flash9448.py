"""Check compact pair encoding and fixed-bank wrapped world rows on AVR."""
import json,socket,subprocess,time,shutil
from check_emulator import Api,ROOT
OUT=ROOT/'default'

def main():
 d=ROOT/'build/flash9448-native';d.mkdir(exist_ok=True)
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
  def put(region,a,data):
   for i in range(0,len(data),128):api.command(f'WRITE_MEM {region} {(a+i)&4095 if region=="SRAM" else a+i} '+' '.join(map(str,data[i:i+128])))
  def run(n):api.command(f'RUN_TO {sym[n]//2}');api.wait()
  api.command('LOAD_ROM WAIT '+(d/'GAUNT128.UZE').as_posix());run('FireballsTick')
  sp=api.command('READ_REGS')['sp'];cache=sym['s240_cache']&4095
  def redirect(name,args=()):
   put('SRAM',sp+1,(sym[name]//2).to_bytes(2,'big'))
   for reg,value in args:api.command(f'WRITE_REG R{reg} {value}')
   api.command('STEP_INTO');run(name)
   api.command('WRITE_MEM IO 93 '+str(sp&255)+' '+str(sp>>8))
  redirect('PlayerOtherClass',((24,1),))
  def call(name,args=()):
   redirect(name);redirect('PlayerOtherClass',args)
  import re,hashlib
  oracle=bytes(map(int,re.search(r'pair_encode\[256\] PROGMEM=\{([^}]+)',(ROOT/'player_codec.h').read_text()).group(1).split(',')))
  for pair in range(256):
   call('PairEncode',((24,pair),))
   regs=api.command('READ_REGS')
   assert regs['regs'][24]==oracle[pair],(pair,regs['regs'][24],oracle[pair])
   assert regs['regs'][1]==0
  rows=0;dst=cache
  for base in (80704,84544,88384):
   data=bytes((i*37+i//64*13)&255 for i in range(3840))
   put('SPIRAM',base,data)
   for row in (0,59):
    for col in range(64):
     for count in (1,2,3):
      cell=row*64+col;low=base&65535
      put('SRAM',dst-1,bytes([165]*5))
      call('ReadWorldRow',((24,low&255),(25,low>>8),(22,cell&255),(23,cell>>8),(20,dst&255),(21,dst>>8),(18,count)))
      expected=bytes(data[row*64+(col+i)%64] for i in range(count))
      assert api.memory('SRAM',dst-1,count+2)==bytes([165])+expected+bytes([165]),(base,row,col,count)
      assert api.command('READ_REGS')['regs'][1]==0
      rows+=1
  report=dict(passed=True,encode_pairs=256,world_rows=rows,binary_sha256=hashlib.sha256((d/'GAUNT128.UZE').read_bytes()).hexdigest())
  (ROOT/'build/flash9448-native.json').write_text(json.dumps(report,indent=2)+'\n')
  print(json.dumps(report))
 finally:
  if api:api.close()
  if proc.poll() is None:proc.terminate()
  proc.wait();log.close()
if __name__=='__main__':main()
