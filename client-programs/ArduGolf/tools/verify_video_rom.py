#!/usr/bin/env python3
"""Compare native Mode 23 scanout to the stock kernel at CPU-cycle resolution.

The diagnostic's wrapper preserves r16 because stock Display clobbers this
callee-saved register; the native copy respects the normal AVR ABI directly.
"""
from pathlib import Path
import argparse, os, sys, subprocess, socket, time, json, hashlib, shlex
from PIL import Image
ROOT=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser(description=__doc__)
p.add_argument('--emulator-root',required=True,type=Path)
p.add_argument('--work',required=True,type=Path)
a=p.parse_args();root=ROOT;work=a.work.resolve();work.mkdir(parents=True,exist_ok=False)
sys.path.insert(0,str(a.emulator_root/'tools'))
from cuzebox_api import CUzeBoxApi
kernel=root/'kernel' if (root/'kernel').is_dir() else root.parent.parent/'kernel'
raw=subprocess.check_output(['make','-s','--no-print-directory','-C',str(root/'default'),'--eval=print-flags:;@echo $(CFLAGS)','print-flags'],text=True)
items=shlex.split(raw);flags=[];skip=False
for item in items:
 if skip:skip=False;continue
 if item in ['-MT','-MF']:skip=True;continue
 if item in ['-MD','-MP']:continue
 flags.append(item)
flags+=['-I'+str(kernel),'-I'+str(root/'data')]
source=r'''#include <uzebox.h>
extern unsigned char sBuffer[1024];
void safe_display(void);
asm(".global safe_display\n safe_display:\n push r16\n call ArduboyDisplay\n pop r16\n ret\n");
volatile unsigned char test_case,ready=255,uart_rx_pause_level;
int main(void) {
 for(;;) {
  unsigned char mode=test_case;
  SetPalette(mode&2?0xc7:0xff,mode&2?0x18:0);
  SetInvert(mode&1?(mode&4?255:1):0);
  for(unsigned char page=0;page<8;++page) for(unsigned char x=0;x<128;++x)
   sBuffer[(unsigned int)page*128+x]=(unsigned char)(x*37+page*83+(mode>>2)*51) ^ (0x80>>(x&7)) ^ ((x/7)<<page);
  safe_display();ready=mode;
  while(test_case==mode) asm volatile("nop");
 }
}'''
(work/'test.c').write_text(source)
subprocess.run(['avr-gcc',*flags,'-c',str(work/'test.c'),'-o',str(work/'test.o')],check=True)
subprocess.run(['avr-gcc',*flags,'-x','assembler-with-cpp','-c',str(kernel/'uzeboxVideoEngineCore.s'),'-o',str(work/'stock-core.o')],check=True)
objects=[str(root/'default'/name) for name in ['uzeboxCore.o','uzeboxSoundEngine.o','uzeboxSoundEngineCore.o','uzeboxVideoEngine.o']]
for name,core in [('stock',work/'stock-core.o'),('native',root/'default/uzeboxVideoEngineCore.o')]:
 elf=work/(name+'.elf')
 subprocess.run(['avr-gcc','-mmcu=atmega644','-Wl,--gc-sections','-T',str(kernel/'uzebox_linkscript.x'),str(core),*objects,str(work/'test.o'),'-o',str(elf)],check=True)
 subprocess.run(['avr-objcopy','-O','ihex',str(elf),str(work/(name+'.hex'))],check=True)
outputs=[]
for variant in ['stock','native']:
 symbols={row.split()[-1]:int(row.split()[0],16)-0x800000 for row in subprocess.check_output(['avr-nm',str(work/(variant+'.elf'))],text=True).splitlines() if len(row.split())==3 and row.split()[1].lower() in ['b','d']}
 cfg=work/(variant+'.cfg');cfg.write_text('ResidentBootloader=0\nSerialRoute=0\n')
 with socket.socket() as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
 log=(work/(variant+'.log')).open('w');process=subprocess.Popen([str(a.emulator_root/'cuzebox'),'--headless','--paused','--unthrottled','--config',str(cfg),'--api-port',str(port),str(work/(variant+'.hex'))],cwd=work,stdout=log,stderr=log,env={**os.environ,'SDL_AUDIODRIVER':'dummy','SDL_VIDEODRIVER':'dummy'})
 api=CUzeBoxApi(port=port);results=[]
 try:
  api.wait_ready(20)
  def cmd(s):
   r=api.command(s);assert r.get('ok'),(s,r);return r
  for case in range(16):
   if case:cmd(f'WRITE_MEM SRAM {symbols["test_case"]} {case}')
   cmd('RUN_FRAMES 8');api.wait_run_complete(30)
   ready=cmd(f'READ_MEM SRAM {symbols["ready"]} 1')['values'];assert ready==[case],ready
   path=work/f'{variant}-{case}.png';cmd('SCREENSHOT '+str(path))
   with Image.open(path) as pic:
    rgb=pic.convert('RGB');assert len(rgb.getcolors(1<<24))>=2,'blank diagnostic capture'
    results.append({'size':pic.size,'sha256':hashlib.sha256(rgb.tobytes()).hexdigest()})
  outputs.append(results)
 finally:api.close();process.terminate();process.wait(10);log.close()
for index,(old,new) in enumerate(zip(*outputs)):assert old==new,(index,old,new)
report={'passed':True,'patterns':16,'palette_and_invert':True,'cycle_capture_pixels_identical':True,'captures':outputs[1]}
(work/'results.json').write_text(json.dumps(report,indent=2)+'\n');print('PASS 16 full cycle-domain captures: native and stock Mode 23 match exactly')
