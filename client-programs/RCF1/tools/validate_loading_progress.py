"""Execute production progress writes and model the actual SRAM-only scanline."""
from pathlib import Path
import re,shutil,subprocess,tempfile
r=Path(__file__).resolve().parents[1]
s=(r/'audio/m18_audio_loader_simple.c').read_text()
a=s.index('    uint8_t pixels=');b=s.index('    if(load_sector>=load_sector_count)',a)
body=s[a:b]
test='''#include <stdint.h>
#include <string.h>
#include <assert.h>
#include <stdio.h>
uint8_t rcproam_vm_ram_tiles[2048],load_progress;
uint16_t load_sector,load_sector_count;
int main(void){
 for(unsigned count=1;count<=8192;count++){
  load_sector_count=count;load_progress=0;
  memset(rcproam_vm_ram_tiles,0xa5,2048);memset(rcproam_vm_ram_tiles+512,255,224);
  for(load_sector=0;;){
'''+body+'''
   for(unsigned i=0;i<2048;i++)assert(rcproam_vm_ram_tiles[i]==(i<512||i>=736?0xa5:i<512u+load_progress?7:255));
   if(load_sector==load_sector_count)break;
   load_sector=load_sector_count-load_sector>32?load_sector+32:load_sector_count;
  }
  assert(load_progress==224);
 }
 puts("PASS actual progress writes: 8192 payload sizes, red prefix, white suffix, full completion and scratch canaries");
}
'''
with tempfile.TemporaryDirectory() as tmp:
 p=Path(tmp);(p/'test.c').write_text(test)
 subprocess.run([shutil.which('gcc'),'-std=c99','-O2','-Wall','-Wextra','-Werror',str(p/'test.c'),'-o',str(p/'test')],check=True)
 subprocess.run([str(p/'test')],check=True)
asm=(r/'videoModeRcProAm/videoModeRcProAmSpiVramKernelGlue.s').read_text()
body=asm.split('.Lrcp_render_load_bar_224:',1)[1].split('#else',1)[0]
code=[];labels={};repeat=None
for line in body.splitlines():
 line=line.strip()
 if not line:continue
 if line.startswith('.rept'):repeat=int(line.split()[1]);continue
 if line=='.endr':repeat=None;continue
 if line.endswith(':'):labels[line[:-1]]=len(code)
 else:code.extend([line]*(repeat or 1))
for red in range(225):
 regs={};pc=cycles=0;source=0;writes=[];zero=False
 while pc<len(code):
  op,_,args=code[pc].partition(' ');args=[v.strip() for v in args.split(',')];pc+=1
  cost=1
  if op=='ldi':
   if args[0]=='r18':regs['r18']=int(args[1])
  elif op=='ld':assert args==['r16','X+'];regs['r16']=7 if source<red else 255;source+=1;cost=2
  elif op=='out':assert args[0]=='PIXOUT';writes.append((cycles,regs['r16']))
  elif op=='dec':regs[args[0]]-=1;zero=regs[args[0]]==0
  elif op=='brne':
   if not zero:pc=labels[args[0]];cost=2
  elif op=='clr':regs[args[0]]=0
  elif op=='ret':break
  else:assert op=='nop',op
  cycles+=cost
 assert [v for _,v in writes]==[7]*red+[255]*(224-red)+[0]
 assert all(b[0]-a[0]==6 for a,b in zip(writes,writes[1:]))
assert s.index('M18BootFsMount(&load_fs)')<s.index('SetRenderingParameters(120u,1u)')
print('PASS actual loading raster: all 225 fill widths, six clocks per pixel, final DAC black, no SPI operations, full-height SD mount')
