"""Measure real SD guards at controlled blanking positions; validate file bytes."""
from pathlib import Path
import argparse,hashlib,json,shutil,socket,subprocess,sys,time
R=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser();p.add_argument('--rom-dir',type=Path,default=R/'default');p.add_argument('--output',type=Path,required=True)
p.add_argument('--guard',type=int,required=True);a=p.parse_args();out=a.output.resolve();out.mkdir(parents=True,exist_ok=True)
for n in ('BARBARIA.uze','Barbarian.sym'):shutil.copyfile(a.rom_dir/n,out/n)
sys.path.insert(0,str(R.parent/'SFA2/tools'));from emulator_api import Api
sym={v[-1]:int(v[0],16)&65535 for l in (out/'Barbarian.sym').read_text().splitlines() if len(v:=l.split())==3}
rom=(out/'BARBARIA.uze').read_bytes();(out/'config.cfg').write_text('SpiRamPagesMode=8\nResidentBootloader=0\nFrameRateLimiter=0\n')
with socket.socket() as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
startup=subprocess.STARTUPINFO();startup.dwFlags|=subprocess.STARTF_USESHOWWINDOW;startup.wShowWindow=0
proc=subprocess.Popen([str(R.parent/'SFA2/default/cuzebox.exe'),'--headless','--paused','--config',str(out/'config.cfg'),'--api-port',str(port),str(out/'BARBARIA.uze')],cwd=out,startupinfo=startup,stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
api=None
try:
 for _ in range(100):
  try:api=Api(port);break
  except OSError:time.sleep(.1)
 assert api
 def run_word(pc):
  api.command('STEP_INTO');api.command(f'RUN_TO {pc}');api.wait()
 def run(name):run_word(sym[name]//2)
 def value(n):return api.memory('SRAM',sym[n],1)[0]
 def return_pc(regs):return int.from_bytes(api.memory('SRAM',regs['sp']+1,2),'big')
 api.frames(600);cases=[]
 for pulse in (208,219,199,198,55,252):
  run('SidDiskRead');entry=api.command('READ_REGS');regs=entry['regs'];upper_return=return_pc(entry)
  pos=int.from_bytes(bytes(regs[22:26]),'little');dest=regs[20]|regs[21]<<8;n=regs[18]
  assert 0<n<=96 and pos+n<=len(rom)
  run('AudioBusWait');guard_entry=api.command('READ_REGS');guard_return=return_pc(guard_entry)
  actual=guard_entry['regs'][24]|guard_entry['regs'][25]<<8;assert actual==a.guard
  assert value('walk_busy')==0 and value('walk_ready')==1
  api.command(f'WRITE_MEM SRAM {sym["sync_phase"]} 1');api.command(f'WRITE_MEM SRAM {sym["sync_pulse"]} {pulse}')
  missed=value('walk_missed');start=api.command('READ_REGS')['cycle']
  run_word(guard_return);guard_end=api.command('READ_REGS')['cycle']
  run_word(upper_return);end=api.command('READ_REGS')
  assert end['regs'][24]==1,('SD read failed',pulse)
  assert api.memory('SRAM',dest,n)==rom[pos:pos+n],('File bytes',pulse,pos,n)
  assert value('walk_missed')==missed and value('audio_music_underruns')==0
  cases.append(dict(pulse=pulse,guard_bytes=actual,guard_wait_ms=(guard_end-start)/28636.36,
      read_after_guard_ms=(end['cycle']-guard_end)/28636.36,bytes=n,file_offset=pos,exact_file_bytes=True,raster_misses=0))
  print(cases[-1],flush=True)
 report=dict(passed=True,rom_sha256=hashlib.sha256(rom).hexdigest(),cases=cases,
     controlled_snapshot=True,source_note='Only sync phase/pulse are normalized at a real SD guard; this is a transaction probe, not an FPS measurement.')
 (out/'results.json').write_text(json.dumps(report,indent=2)+'\n')
finally:
 if api:api.close()
 proc.terminate()
 try:proc.wait(timeout=3)
 except subprocess.TimeoutExpired:proc.kill();proc.wait(timeout=3)
