"""Compare old/new complete world loaders, retained NES state and join CRCs."""
import argparse,json,shutil,socket,subprocess,time
from pathlib import Path
import check_emulator as em
from check_emulator import Api,ROOT,OUT
from level_compression import crc16

CASES=[(0,0,0),(3,0,0),(3,1,0),(7,1,0),(48,1,0),(54,1,0),
       (96,1,0),(98,1,0),(99,1,0),(100,0,0),(48,1,-1),(54,1,1)]

def capture(firmware,label,report_dir=ROOT/'build/level-compression'):
 firmware=firmware.resolve();report_dir=report_dir.resolve()
 folder=report_dir/('world-'+label);folder.mkdir(parents=True,exist_ok=True)
 for name in ['GAUNT128.UZE','Gauntlet.sym']:shutil.copy2(firmware/name,folder/name)
 em.OUT=folder;sym={v[2]:int(v[0],16) for l in (folder/'Gauntlet.sym').read_text().splitlines() if len(v:=l.split())==3}
 with socket.socket() as sock:sock.bind(('127.0.0.1',0));port=sock.getsockname()[1]
 (folder/'config.cfg').write_text(f'ApiServer=1\nApiServerPort={port}\nResidentBootloader=1\nSystemMessages=0\nFrameRateLimiter=0\nSpiRamPagesMode=3\nAudioMasterVolume=0\n')
 startup=subprocess.STARTUPINFO();startup.dwFlags|=subprocess.STARTF_USESHOWWINDOW;startup.wShowWindow=0
 log=(folder/'emulator.log').open('w');proc=subprocess.Popen([str(OUT/'cuzebox.exe'),str(folder/'GAUNT128.UZE')],cwd=folder,startupinfo=startup,stdout=log,stderr=log);api=None
 try:
  for _ in range(200):
   try:api=Api(port);break
   except OSError:time.sleep(.1)
  assert api
  def write(region,a,b):
   commands=[f'WRITE_MEM {region} {(a+i)&4095 if region=="SRAM" else a+i} '+' '.join(map(str,b[i:i+128])) for i in range(0,len(b),128)]
   for i in range(0,len(commands),8):api.commands(commands[i:i+8])
  def put(n,v,z=1):write('SRAM',sym[n],v.to_bytes(z,'little'))
  def run(n):api.command(f'RUN_TO {sym[n]//2}');api.wait()
  run('LoadWorld');sp=api.command('READ_REGS')['sp'];guard=sym['__bss_end']&65535
  rows=[];images=[]
  initial=bytes((i*37^(i>>8))&255 for i in range(131072))
  for level,transition,requested in CASES:
   data=(OUT/f'LVL{level:03}.DAT').read_bytes()
   crc=0
   if requested:
    assert data[508:511]==b'GEX'
    choice=data[511]-1 if requested<0 else 0
    crc=int.from_bytes(data[256+choice*2:258+choice*2],'little')
   write('SPIRAM',0,initial);put('gauntlet_level',level);put('player_transition',transition);put('s240_enabled',0)
   put('game_frame',91,2);put('player_keys',7);put('player_treasure',0x3ab,2);put('game_music_track',4)
   api.command(f'WRITE_MEM IO 93 {sp&255} {sp>>8}')
   write('SRAM',guard,bytes([165])*(sp+1-guard));write('SRAM',sp+1,(sym['LoadWorld']//2).to_bytes(2,'big'))
   for r,v in [(24,crc&255),(25,crc>>8)]:api.command(f'WRITE_REG R{r} {v}')
   before=api.command('READ_REGS');api.command('STEP_INTO');run('LoadWorld');after=api.command('READ_REGS')
   assert after['regs'][24]==0,(label,level,transition,requested,'loader error',after['regs'][24])
   assert after['sp']==sp+2 and after['regs'][1]==0
   assert all(before['regs'][r]==after['regs'][r] for r in (*range(2,18),28,29))
   image=api.memory('SPIRAM',0,131072);images.append(image)
   state={n:api.memory('SRAM',sym[n],z).hex() for n,z in [('gauntlet_asset_crc',2),('game_music_track',1),('player_x',1),('player_y',1),('level_marker_tile',1)]}
   g=api.memory('SRAM',guard,sp+1-guard);untouched=next((i for i,v in enumerate(g) if v!=165),len(g));assert untouched>=24
   row=dict(level=level+1,transition=transition,requested=requested,cycles=(after['cycle']-before['cycle'])&0xffffffff,stack_guard=untouched,state=state)
   rows.append(row);print(label,len(rows),'/',len(CASES),flush=True)
  return rows,images
 finally:
  if api:api.close()
  if proc.poll() is None:proc.terminate()
  proc.wait();log.close()

if __name__=='__main__':
 parser=argparse.ArgumentParser();parser.add_argument('--before',type=Path,default=ROOT/'build/level-compression/before');parser.add_argument('--report',type=Path,default=ROOT/'build/level-compression/world.json');args=parser.parse_args()
 old,a=capture(args.before,'before',args.report.parent);new,b=capture(OUT,'after',args.report.parent)
 assert a==b,[(i,next((j for j,(x,y) in enumerate(zip(p,q)) if x!=y),None)) for i,(p,q) in enumerate(zip(a,b)) if p!=q]
 assert [r['state'] for r in old]==[r['state'] for r in new]
 report=dict(passed=True,cases=len(new),complete_spi_images_identical=True,retained_cooldowns_and_menu_clock=True,phase_and_requested_crc_selection=True,
             before=old,after=new,binary_sha256=__import__('hashlib').sha256((OUT/'GAUNT128.UZE').read_bytes()).hexdigest())
 args.report.write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items() if k not in ['before','after']},indent=2))
