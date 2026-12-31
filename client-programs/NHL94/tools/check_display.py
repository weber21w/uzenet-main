#!/usr/bin/env python3
"""Check complete presented fields and native pacing, beyond scanline timing."""
import argparse,io,json,os,shutil,socket,subprocess,sys,time
from pathlib import Path
from PIL import Image
ROOT=Path(__file__).resolve().parents[1]
def main():
 p=argparse.ArgumentParser();p.add_argument('--build',type=Path,required=True);p.add_argument('--emulator',type=Path,required=True);p.add_argument('--out',type=Path,required=True);p.add_argument('--samples',type=int,default=30);a=p.parse_args();build=a.build.resolve();emu=a.emulator.resolve();out=a.out.resolve();out.mkdir(parents=True,exist_ok=True)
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
  def state():return {n:value(n) for n in ['nhl_fields','nhl_logic_ticks','nhl_presented','nhl_late_draws','nhl_error','nhl_rpc_op','nhl_uart_faults','video_misses']}
  def frames(n):cmd(f'RUN_FRAMES {n}');api.wait_run_complete(60)
  frames(240);cmd('SET_INPUT 0 32 12');frames(18);cmd('CLEAR_INPUT 0');frames(8);cmd('SET_INPUT 0 8 12');frames(18);cmd('CLEAR_INPUT 0');frames(240)
  for _ in range(6):
   if value('nhl_ready') or value('nhl_error'):break
   frames(240)
  if not value('nhl_ready') or value('nhl_error'):raise AssertionError(state())
  frames(240);before=state();before_view=cmd(f'READ_MEM SRAM {syms["copy"][0]} 96')['values'];cycle0=cmd('READ_REGS')['cycle'];start=time.monotonic();frames(240);elapsed=time.monotonic()-start;after=state();after_view=cmd(f'READ_MEM SRAM {syms["copy"][0]} 96')['values'];cycle1=cmd('READ_REGS')['cycle'];samples=[]
  print('pacing',json.dumps(dict(before=before,after=after,host_seconds=elapsed)),flush=True)
  for i in range(a.samples):
   frames(1);meta=cmd('FRAMEBUFFER_CAPTURE')
   if i<2:
    blob=b''.join(bytes(cmd(f'FRAMEBUFFER_READ {at} {min(4096,meta["size"]-at)}')['values']) for at in range(0,meta['size'],4096));im=Image.open(io.BytesIO(blob)).convert('RGB');im.save(out/f'frame-{i}.png');pixels=list(im.getdata())
   else:
    pixels=[]
    for y in [48,112,176]:
     at=54+(224-y)*1872;row=bytes(cmd(f'FRAMEBUFFER_READ {at} 1872')['values']);pixels.extend(tuple(row[j:j+3]) for j in range(0,len(row),3))
   black=sum(c==(0,0,0) for c in pixels);bright=sum(max(c)>100 for c in pixels)
   samples.append(dict(frame=cmd('GET_STATE')['frame'],sampled_pixels=len(pixels),black_pixels=black,bright_pixels=bright,colors=len(set(pixels))))
  result=dict(before=before,after=after,before_view_flags=before_view[14],after_view_flags=after_view[14],emulator_frames=240,field_delta=(after['nhl_fields']-before['nhl_fields'])&65535,logic_delta=after['nhl_logic_ticks']-before['nhl_logic_ticks'],presented_delta=after['nhl_presented']-before['nhl_presented'],unthrottled_host_seconds=elapsed,avr_cycles=(cycle1-cycle0)&0xffffffff,samples=samples,native_delay_us=int(os.environ.get('CU_NHL94_NATIVE_US','1000')))
  result['black_frames']=sum(x['bright_pixels']==0 for x in samples)
  result['passed']=(result['field_delta']==240 and result['logic_delta']==120 and result['presented_delta']>=60 and result['black_frames']==0 and not any(after[k] for k in ['nhl_error','nhl_uart_faults','video_misses']))
  (out/'display-check.json').write_text(json.dumps(result,indent=2)+'\n');print(json.dumps(result,indent=2));assert result['passed'],result
 finally:
  api.close();proc.terminate()
  try:proc.wait(timeout=5)
  except subprocess.TimeoutExpired:proc.kill();proc.wait()
  log.close()
if __name__=='__main__':main()
