"""Inject valid UART replies into the actual ROM's explicit END transaction."""
from pathlib import Path
import argparse,hashlib,json,os,socket,subprocess,time
from emulator_api import Api
from stack_probe import StackProbe
ROOT=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser();p.add_argument('emulator',type=Path);p.add_argument('--out',type=Path,required=True);p.add_argument('--stack-guard',type=int,required=True,choices=range(1,129));args=p.parse_args();out=args.out.resolve();out.mkdir(parents=True,exist_ok=True)
b=ROOT/'default';sym={v[2]:int(v[0],16) for line in subprocess.check_output(['avr-nm','-n',str(b/'JOUST78.elf')],text=True).splitlines() if len(v:=line.split())==3}
net=next(v for k,v in sym.items() if k=='net' or k.startswith('net.lto_priv.'))
def wire(body):
 crc=0
 for byte in body:
  crc^=byte
  for _ in range(8):crc=((crc<<1)^(7 if crc&128 else 0))&255
 encoded=[126]
 for byte in body+[crc]:encoded.extend([125,byte^32] if byte in (125,126) else [byte])
 return bytes(encoded+[126])
reports=[]
for name,phase,status,reason,stops in [('closed_end',10,16,3,True),('normal_end',10,128,None,True),('other_end_error',10,16,1,False),('gameplay_not_ready',5,16,3,False),('expired_end',10,16,9,True),('expired_finish',13,16,9,True)]:
 folder=out/name;folder.mkdir(exist_ok=True);cart=folder/'JOUST78.UZE';cart.write_bytes((b/'JOUST78.UZE').read_bytes());config=folder/'config.cfg';config.write_text('ResidentBootloader=0\nSpiRamPagesMode=1\nRenderPath=3\nAudioMasterVolume=0\n')
 with socket.socket() as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
 log=(folder/'emulator.log').open('w');proc=subprocess.Popen([str(args.emulator.resolve()),'--headless','--paused','--config',str(config),'--api-port',str(port),str(cart)],cwd=folder,stdout=log,stderr=log,env=dict(os.environ,SDL_VIDEODRIVER='dummy',SDL_AUDIODRIVER='dummy'));a=None
 try:
  for _ in range(150):
   try:a=Api(port,False);break
   except OSError:time.sleep(.1)
  assert a
  probe=StackProbe(a,sym,args.stack_guard)
  a.command(f'RUN_TO {sym["JoustNet_Pump"]//2}');a.wait()
  def write(address,data):a.command(f'WRITE_MEM SRAM {address&4095} '+' '.join(map(str,data)))
  now=(int.from_bytes(a.memory('SRAM',sym['vsync_counter'],2),'little')*17)&65535
  state=bytearray(57);state[28:30]=(net+42).to_bytes(4,'little')[:2];state[30:32]=state[32:34]=now.to_bytes(2,'little');state[34]=6;state[35]=1;state[36]=13;state[37]=15;state[38]=165;state[39]=1;state[42:45]=bytes([48,165,23]);state[52]=6
  write(net,state);write(sym['joust_network_phase'],[phase]);packet=wire([177,165,status]+([] if reason is None else [reason]));write(sym['uart_rx_buf'],packet);write(sym['uart_rx_tail'],[0]);write(sym['uart_rx_head'],[len(packet)])
  a.command(f'BREAK SET {sym["JoustNet_Stop"]//2}');a.frames(2);pc=a.command('READ_REGS')['pc']&32767
  if stops:
   assert pc==sym['JoustNet_Stop']//2,(name,pc,a.memory('SRAM',sym['joust_network_phase'],1))
   a.command(f'BREAK CLEAR {sym["JoustNet_Stop"]//2}');a.command('STEP_OUT');a.wait();assert a.memory('SRAM',sym['joust_network_phase'],1)==bytes([0]),name
  else:assert a.memory('SRAM',sym['joust_network_phase'],1)==bytes([11]),(name,pc)
  reports.append(dict(case=name,graceful_stop=stops,error_preserved=not stops,**probe.result()));print(reports[-1],flush=True)
 finally:
  if a:a.close()
  proc.terminate()
  try:proc.wait(timeout=3)
  except subprocess.TimeoutExpired:proc.kill()
  log.close()
r=dict(cases=reports,valid_crc_uart_frames=True,rom_sha256=hashlib.sha256((b/'JOUST78.UZE').read_bytes()).hexdigest());(out/'result.json').write_text(json.dumps(r,indent=2)+'\n')
