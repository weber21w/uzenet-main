"""Compare the actual sprite-index loop with individual row lookups."""
from pathlib import Path
import shutil,subprocess,tempfile
r=Path(__file__).resolve().parents[1];s=(r/'RcProAm.c').read_text()
start=s.index('static uint8_t find_ram_cell_in_row(');helper=s[start:s.index('\n}',start)+2]
helper=helper.replace('{','{calls++;',1)
a=s.index('            for(uint8_t tr=0;tr<rows;tr++){');b=a+s[a:].index('{');depth=1;b+=1
while depth:depth+=(s[b]=='{')-(s[b]=='}');b+=1
loop=s[a:b]
test='''#include <stdint.h>
#include <assert.h>
#include <stdio.h>
uint8_t rcproam_vm_row_start[25],rcproam_vm_ram_tile_used,spr_fr[1],spr_fc[1];
uint16_t rcproam_vm_ram_tile_cell[32];
unsigned calls;uint32_t rng=27;
unsigned rnd(void){rng=rng*1664525u+1013904223u;return rng>>8;}
'''+helper+'''
int main(void){for(unsigned test=0;test<20000;test++){
 uint8_t car=0,rows=1+rnd()%3,cols=1+rnd()%3,tile_index[9];
 spr_fc[0]=rnd()%27;spr_fr[0]=rnd()%23;
 uint32_t mask[25]={0};
 for(unsigned y=spr_fr[0];y<spr_fr[0]+rows;y++)for(unsigned x=spr_fc[0];x<spr_fc[0]+cols;x++)mask[y]|=1ul<<x;
 for(unsigned n=0;n<20;n++)mask[rnd()%25]|=1ul<<(rnd()%29);
 rcproam_vm_ram_tile_used=0;
 for(unsigned y=0;y<25;y++){
  rcproam_vm_row_start[y]=rcproam_vm_ram_tile_used;
  for(unsigned x=0;x<29;x++)if(mask[y]&(1ul<<x))rcproam_vm_ram_tile_cell[rcproam_vm_ram_tile_used++]=(y<<8)|x;
 }
 calls=0;
'''+loop+'''
 assert(calls==rows);
 for(unsigned y=0;y<rows;y++)for(unsigned x=0;x<cols;x++)assert(tile_index[y*cols+x]==find_ram_cell_in_row(spr_fr[0]+y,spr_fc[0]+x));
 }
 puts("PASS actual sprite-index loop: 20000 sparse/overlapping row layouts, all footprint sizes, identical indices with one search per row");
}
'''
with tempfile.TemporaryDirectory() as tmp:
 p=Path(tmp);(p/'test.c').write_text(test)
 subprocess.run([shutil.which('gcc'),'-std=c99','-O2','-Wall','-Wextra','-Werror',str(p/'test.c'),'-o',str(p/'test')],check=True)
 subprocess.run([str(p/'test')],check=True)
