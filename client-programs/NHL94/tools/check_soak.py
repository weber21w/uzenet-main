#!/usr/bin/env python3
"""Exercise extended AVR gameplay with changing controls and capture the first stop."""
import argparse,io,json,os,shutil,socket,subprocess,sys,time
from pathlib import Path
from PIL import Image
ROOT=Path(__file__).resolve().parents[1]
def main():
 p=argparse.ArgumentParser();p.add_argument('--build',type=Path,required=True);p.add_argument('--emulator',type=Path,required=True);p.add_argument('--out',type=Path,required=True);p.add_argument('--frames',type=int,default=36000);p.add_argument('--stack',action='store_true');a=p.parse_args();build=a.build.resolve();emu=a.emulator.resolve();out=a.out.resolve();out.mkdir(parents=True,exist_ok=True)
 shutil.copyfile(build/'NHL94.UZE',out/'NHL94.UZE');(out/'config.cfg').write_text('RenderPath=3\nInputKbUzEm=0\nResidentBootloader=0\nSpiRamPagesMode=0\nUartProfile="1"\n')
 cache=build/'emulator/config.cfg.esp-flash.bin'
 if cache.exists() and not (out/'config.cfg.esp-flash.bin').exists():shutil.copyfile(cache,out/'config.cfg.esp-flash.bin')
 syms={}
 for row in subprocess.check_output(['avr-nm','-S',str(build/'NHL94.elf')],text=True).splitlines():
  f=row.split()
  if len(f)==4 and f[2].lower() in ['b','d']:syms[f[3]]=(int(f[0],16)-0x800000,int(f[1],16))
  elif len(f)==3 and f[1].lower() in ['b','d']:syms[f[2]]=(int(f[0],16)-0x800000,1)
 sys.path.insert(0,str(emu/'tools'));from cuzebox_api import CUzeBoxApi
 with socket.socket() as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
 log=(out/'run.log').open('w');proc=subprocess.Popen([str(emu/'cuzebox'),'--headless','--paused','--unthrottled','--no-update-check','--api-port',str(port),'--config',str(out/'config.cfg'),'--data-dir',str(out/'user-data'),str(out/'NHL94.UZE')],cwd=out,env={**os.environ,'SDL_AUDIODRIVER':'dummy','SDL_VIDEODRIVER':'dummy'},stdout=log,stderr=subprocess.STDOUT);api=CUzeBoxApi(port=port)
 try:
  api.wait_ready(20)
  def cmd(text):
   r=api.command(text)
   if not r.get('ok'):raise RuntimeError((text,r))
   return r
  def value(name):
   at,n=syms[name];return int.from_bytes(bytes(cmd(f'READ_MEM SRAM {at} {n}')['values']),'little')
  def state():return {n:value(n) for n in ['nhl_fields','nhl_logic_ticks','nhl_presented','nhl_late_draws','nhl_error','nhl_rpc_op','nhl_uart_faults','video_misses','nhl_model_fault']}
  def frames(n):cmd(f'RUN_FRAMES {n}');api.wait_run_complete(60)
  frames(240);cmd('SET_INPUT 0 32 12');frames(18);cmd('CLEAR_INPUT 0');frames(8);cmd('SET_INPUT 0 8 12');frames(18);cmd('CLEAR_INPUT 0');frames(240)
  for _ in range(6):
   if value('nhl_ready') or value('nhl_error'):break
   frames(240)
  if not value('nhl_ready') or value('nhl_error'):raise AssertionError(state())
  floor=next(int(r.split()[0],16)-0x800000 for r in subprocess.check_output(['avr-nm',str(build/'NHL94.elf')],text=True).splitlines() if r.split()[-1]=='__bss_end')
  if a.stack:cmd('STACK_PROBE ON');cmd(f'STACK_PROBE FLOOR {floor} BREAK')
  before=state();history=[];directions=[128,128|16,16,16|64,64,64|32,32,32|128]
  for at in range(0,a.frames,120):
   action=[0,256,1,2,512,1,256,2][(at//120)%8]
   if (at//120)%3:action|=1024 # Exercise L + face-button passes as well as normal controls.
   cmd(f'SET_INPUT 0 {directions[(at//360)%8]|action} 90');frames(120)
   current=state()
   if at%2400==0:print(at,json.dumps(current),flush=True)
   history.append(dict(emulator_frames=at+120,**current))
   if current['nhl_error'] or current['nhl_uart_faults'] or current['video_misses']:break
  cmd('CLEAR_INPUT 0');after=state();stack=cmd('STACK_PROBE STATUS')
  result=dict(before=before,after=after,history=history,stack=stack,native_delay_us=int(os.environ.get('CU_NHL94_NATIVE_US','1000')))
  result['passed']=not any(after[k] for k in ['nhl_error','nhl_uart_faults','video_misses','nhl_model_fault']) and not stack.get('floor_hits',0)
  cmd(f'SCREENSHOT {out/"last.png"}');(out/'soak-check.json').write_text(json.dumps(result,indent=2)+'\n');print(json.dumps(dict(passed=result['passed'],after=after,stack=stack),indent=2));assert result['passed'],result
 finally:
  api.close();proc.terminate()
  try:proc.wait(timeout=5)
  except subprocess.TimeoutExpired:proc.kill();proc.wait()
  log.close()
if __name__=='__main__':main()
