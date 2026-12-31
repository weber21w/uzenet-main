#!/usr/bin/env python3
"""Check that actual AVR Local starts transmit a seed derived from Start timing."""
import argparse,json,os,shutil,socket,subprocess,sys
from pathlib import Path

def main():
 p=argparse.ArgumentParser(description=__doc__);p.add_argument('--build',type=Path,required=True);p.add_argument('--emulator',type=Path,required=True);a=p.parse_args();build=a.build.resolve();emu=a.emulator.resolve();out=build/'local-seed';out.mkdir(exist_ok=True)
 symbols={}
 for row in subprocess.check_output(['avr-nm','-S',str(build/'NHL94.elf')],text=True).splitlines():
  f=row.split()
  if len(f)==4 and f[2].lower() in ['b','d']:symbols[f[3]]=(int(f[0],16)-0x800000,int(f[1],16))
  elif len(f)==3 and f[1].lower() in ['b','d']:symbols[f[2]]=(int(f[0],16)-0x800000,1)
 sys.path.insert(0,str(emu/'tools'));from cuzebox_api import CUzeBoxApi
 rows=[]
 for case,delay in enumerate([0,40,0]):
  folder=out/str(case);folder.mkdir(exist_ok=True);shutil.copyfile(build/'NHL94.UZE',folder/'NHL94.UZE');config=folder/'config.cfg';config.write_text('RenderPath=3\nInputKbUzEm=0\nResidentBootloader=0\nSpiRamPagesMode=0\nUartProfile="1"\n')
  shutil.copyfile(build/'emulator/config.cfg.esp-flash.bin',folder/'config.cfg.esp-flash.bin')
  with socket.socket() as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
  log=(folder/'run.log').open('w');proc=subprocess.Popen([str(emu/'cuzebox'),'--headless','--paused','--unthrottled','--no-update-check','--api-port',str(port),'--config',str(config),'--data-dir',str(folder/'user-data'),str(folder/'NHL94.UZE')],cwd=folder,env={**os.environ,'SDL_AUDIODRIVER':'dummy','SDL_VIDEODRIVER':'dummy'},stdout=log,stderr=subprocess.STDOUT);api=CUzeBoxApi(port=port)
  try:
   api.wait_ready(20)
   def cmd(t):
    r=api.command(t)
    if not r.get('ok'):raise RuntimeError((t,r))
    return r
   def read(n):
    at,size=symbols[n];return bytes(cmd(f'READ_MEM SRAM {at} {size}')['values'])
   def value(n):return int.from_bytes(read(n),'little')
   def frames(n):
    for at in range(0,n,240):cmd(f'RUN_FRAMES {min(240,n-at)}');api.wait_run_complete(60)
   frames(240);assert value('nhl_presented')
   cmd('SET_INPUT 0 32 12');frames(18);cmd('CLEAR_INPUT 0');frames(8+delay);selected=value('nhl_fields');cmd('SET_INPUT 0 8 12');frames(18);cmd('CLEAR_INPUT 0')
   for _ in range(10):
    if value('nhl_ready') or value('nhl_error'):break
    frames(240)
   seed=int.from_bytes(read('input')[10:14],'little');r=dict(delay=delay,fields_before_start=selected,seed=seed,seed_field=seed>>16,ready=value('nhl_ready'),error=value('nhl_error'),uart_faults=value('nhl_uart_faults'))
   assert r['ready'] and not r['error'] and not r['uart_faults'] and seed!=1 and 0<=r['seed_field']-selected<=8,r
   rows.append(r)
  finally:
   api.close();proc.terminate()
   try:proc.wait(timeout=5)
   except subprocess.TimeoutExpired:proc.kill();proc.wait()
   log.close()
 result=dict(passed=rows[0]['seed']==rows[2]['seed'] and rows[0]['seed']!=rows[1]['seed'],runs=rows,scope='Three actual AVR Local starts from identical emulator cache. Equal input timing reproduces the seed; changed Start timing changes it. Omitted original menu timing is not reconstructed.')
 (build/'local-seed-check.json').write_text(json.dumps(result,indent=2)+'\n');print(json.dumps(result,indent=2));assert result['passed']
if __name__=='__main__':main()
