"""Replay build-144 and build-145 compact RAM AVR Frame code on identical live state."""
from pathlib import Path
import argparse,hashlib,json,os,socket,subprocess,time
from emulator_api import Api
from joust_ram_layout import RamLayout
from stack_probe import StackProbe
ROOT=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser();p.add_argument('emulator',type=Path);p.add_argument('--out',type=Path,required=True);p.add_argument('--stack-guard',type=int,required=True);args=p.parse_args();out=args.out.resolve();out.mkdir(parents=True,exist_ok=True)
baseline=ROOT/'default/native/iteration274-build144';build=ROOT/'default';native=ROOT/'default/native'
# Build both portable profiles, then export 96 live states in one deterministic run.
subprocess.run(['python3',str(ROOT/'tools/check_packed_state_parity.py')],check=True)
states=out/'states.bin';subprocess.run([str(native/'packed_state0_check'),'--states',str(states)],stdout=subprocess.DEVNULL,check=True)
fixtures=states.read_bytes();assert len(fixtures)==96*1215
original_addresses=[b+k for b,n,_ in RamLayout(False).regions for k in range(n)]
def retained(addr):
 return not (0x2200<=addr<0x220e or (0x190<=addr<0x1a8 and addr not in (0x1a0,0x1a3)) or 0x2104<=addr<0x2108)
current_layout=RamLayout(True);old_layout=RamLayout(True,revision=144)
canonical_addresses=[addr for addr in original_addresses if retained(addr) and current_layout.supports(addr)]
instances=[];updates=0
try:
 for folder,packed in ((baseline,False),(build,True)):
  case=out/('packed' if packed else 'baseline');case.mkdir(exist_ok=True)
  sym={v[2]:int(v[0],16) for l in subprocess.check_output(['avr-nm','-n',str(folder/'JOUST78.elf')],text=True).splitlines() if len(v:=l.split())==3}
  layout=RamLayout(True,revision=None if packed else 144);assert layout.size==(998 if packed else 1005);cart=case/'JOUST78.UZE';cart.write_bytes((folder/'JOUST78.UZE').read_bytes())
  config=case/'config.cfg';config.write_text('ResidentBootloader=0\nSpiRamPagesMode=1\nRenderPath=3\nAudioMasterVolume=0\n')
  with socket.socket() as sock:sock.bind(('127.0.0.1',0));port=sock.getsockname()[1]
  log=(case/'emulator.log').open('w');proc=subprocess.Popen([str(args.emulator.resolve()),'--headless','--paused','--config',str(config),'--api-port',str(port),str(cart)],cwd=case,stdout=log,stderr=log,env=dict(os.environ,SDL_VIDEODRIVER='dummy',SDL_AUDIODRIVER='dummy'))
  a=None
  for _ in range(150):
   try:a=Api(port,False);break
   except OSError:time.sleep(.1)
  assert a
  probe=StackProbe(a,sym,args.stack_guard)
  instances.append((a,proc,log,sym,layout,probe))
  a.command(f'RUN_TO {sym["Frame"]//2}');a.wait()
 for f in range(96):
  record=fixtures[f*1215:(f+1)*1215];scenario,carry=record[:2];original=record[2:]
  for a,proc,log,sym,layout,probe in instances:
   data=bytearray(layout.size)
   for addr,value in zip(original_addresses,original):
    if not retained(addr) or not layout.supports(addr):continue
    layout.write(data,addr,value)
   for at in range(0,len(data),128):a.command(f'WRITE_MEM SRAM {(sym["ram"]+at)&4095} '+' '.join(map(str,data[at:at+128])))
   for name,value in [('CpuCarryFlag',[carry]),('joust_frontend_mode',[2]),('joust_network_phase',[0]),('joust_pressed',[0,0]),('joust_buttons',[0,0]),('joust_native_input',[255,128,128,255])]:
    a.command(f'WRITE_MEM SRAM {sym[name]&4095} '+' '.join(map(str,value)))
  for step in range(4):
   actual=[]
   for a,proc,log,sym,layout,probe in instances:
    a.command('STEP_OUT');a.wait()
    data=a.memory('SRAM',sym['ram'],layout.size)
    projected=bytes(data[layout.offset(b)+i] for b,n,_ in current_layout.regions if b!=0x27f6 for i in range(n))+bytes(layout.read(data,addr) for addr in [0x98,0x99,0x9a,0x9b,0x9c,0x26c1,0x26c2,0x26c3])
    actual.append(projected+a.memory('SRAM',sym['CpuCarryFlag'],1))
    a.command(f'RUN_TO {sym["Frame"]//2}');a.wait()
   if actual[0]!=actual[1]:
    for i,data in enumerate(actual):(out/f'mismatch-{i}.bin').write_bytes(data)
    diff=[(hex(k) if k<1005 else 'carry',x,y) for k,(x,y) in enumerate(zip(*actual)) if x!=y]
    raise AssertionError(dict(fixture=f,scenario=scenario,step=step,differences=diff[:32]))
   updates+=1
  if f%16==15:print('Matching AVR updates:',updates,flush=True)
 report=dict(fixtures=96,updates=updates,canonical_bytes=len(canonical_addresses),removed_dead_bytes=[addr for addr in original_addresses if not retained(addr) or not current_layout.supports(addr)],reconstructed_hud_and_messages=True,baseline_ram_bytes=1005,current_ram_bytes=998,full_surviving_physical_game_ram_compared=True,stack_probes=[probe.result() for *_,probe in instances],emulated_carry_compared=True,mismatches=0,rom_sha256=hashlib.sha256((out/'packed/JOUST78.UZE').read_bytes()).hexdigest())
 (out/'result.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report),flush=True)
finally:
 for a,proc,log,sym,layout,probe in instances:
  try:a.close()
  except OSError:pass
  proc.terminate();proc.wait(timeout=5);log.close()
