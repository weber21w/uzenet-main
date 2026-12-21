"""Exercise every GLZ1 room/exit image in actual AVR code and 128K SPI RAM."""
import argparse,hashlib,json,shutil,socket,struct,subprocess,time
import check_emulator as em
from check_emulator import Api,ROOT,OUT
from level_compression import load

def main():
 parser=argparse.ArgumentParser();parser.add_argument('--limit',type=int);args=parser.parse_args()
 folder=ROOT/'build/level-compression/emulator';folder.mkdir(exist_ok=True)
 for n in ['GAUNT128.UZE','Gauntlet.sym']:shutil.copy2(OUT/n,folder/n)
 em.OUT=folder;sym={v[2]:int(v[0],16) for l in (folder/'Gauntlet.sym').read_text().splitlines() if len(v:=l.split())==3}
 packs,rooms=load(OUT)
 with socket.socket() as sock:sock.bind(('127.0.0.1',0));port=sock.getsockname()[1]
 (folder/'config.cfg').write_text(f'ApiServer=1\nApiServerPort={port}\nResidentBootloader=1\nSystemMessages=0\nFrameRateLimiter=0\nSpiRamPagesMode=3\nAudioMasterVolume=0\n')
 startup=subprocess.STARTUPINFO();startup.dwFlags|=subprocess.STARTF_USESHOWWINDOW;startup.wShowWindow=0
 log=(folder/'emulator.log').open('w');proc=subprocess.Popen([str(OUT/'cuzebox.exe'),str(folder/'GAUNT128.UZE')],cwd=folder,startupinfo=startup,stdout=log,stderr=log);api=None
 try:
  for _ in range(200):
   try:api=Api(port);break
   except OSError:time.sleep(.1)
  assert api
  def write(a,b):
   for i in range(0,len(b),128):api.command(f'WRITE_MEM SRAM {(a+i)&4095} '+' '.join(map(str,b[i:i+128])))
  def put(n,v,z=1):write(sym[n],v.to_bytes(z,'little'))
  def run(n):api.command(f'RUN_TO {sym[n]//2}');api.wait()
  run('PackedLoad');initial=api.command('READ_REGS');sp=initial['sp'];guard=sym['__bss_end']&65535
  rows=[];last_spi=None
  for level,(_,_,records) in enumerate(rooms):
   for variant,(node,crc) in enumerate(records):
    if args.limit and len(rows)>=args.limit:break
    put('gauntlet_level',level);put('player_transition',0);put('player_keys',0);put('player_treasure',0,2)
    api.command(f'WRITE_MEM IO 93 {sp&255} {sp>>8}')
    write(guard,bytes([165])*(sp+1-guard));write(sp+1,(sym['PackedLoad']//2).to_bytes(2,'big'))
    for r,v in [(24,crc&255),(25,crc>>8),(22,0)]:api.command(f'WRITE_REG R{r} {v}')
    before=api.command('READ_REGS');api.command('STEP_INTO');run('PackedLoad');after=api.command('READ_REGS')
    assert after['regs'][24]==0,(level,variant,'loader error',after['regs'][24])
    assert after['sp']==sp+2 and after['regs'][1]==0,(level,variant,'return ABI')
    assert all(before['regs'][r]==after['regs'][r] for r in (*range(2,18),28,29)),(level,variant,'saved registers')
    actual=api.memory('SPIRAM',0,108225);expected=packs[node][0]
    assert actual==expected,(level,variant,'image mismatch',next((i for i,(a,b) in enumerate(zip(actual,expected)) if a!=b),None))
    untouched=api.memory('SRAM',guard,sp+1-guard)
    untouched=next((i for i,b in enumerate(untouched) if b!=165),len(untouched))
    assert untouched>=24,(level,variant,'stack guard',untouched)
    rows.append(dict(level=level+1,variant=variant,node=node,asset_crc=crc,cycles=(after['cycle']-before['cycle'])&0xffffffff,stack_guard=untouched,sha256=hashlib.sha256(actual).hexdigest()))
    if len(rows)%25==0:print('Verified AVR images',len(rows),'/',len(packs),flush=True)
   if args.limit and len(rows)>=args.limit:break
  report=dict(passed=True,images=len(rows),all_images=len(rows)==len(packs),bytes_compared=108225*len(rows),
              min_cycles=min(r['cycles'] for r in rows),max_cycles=max(r['cycles'] for r in rows),
              average_cycles=sum(r['cycles'] for r in rows)/len(rows),minimum_stack_guard=min(r['stack_guard'] for r in rows),
              binary_sha256=hashlib.sha256((OUT/'GAUNT128.UZE').read_bytes()).hexdigest(),rows=rows)
  (ROOT/'build/level-compression/emulator.json').write_text(json.dumps(report,indent=2)+'\n')
  print(json.dumps({k:v for k,v in report.items() if k!='rows'},indent=2),flush=True)
 finally:
  if api:api.close()
  if proc.poll() is None:proc.terminate()
  proc.wait();log.close()

if __name__=='__main__':main()
