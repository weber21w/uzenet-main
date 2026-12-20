"""Run the actual camera-head cache over scroll steps, bands and map edges."""
from pathlib import Path
import subprocess,shutil,tempfile
R=Path(__file__).resolve().parents[1];s=(R/'RcProAm.c').read_text()
def function(name):
 a=s.index('static void '+name+'(');return s[a:s.index('\n}',a)+2]
prefix='''#include <stdint.h>
#include <string.h>
#include <assert.h>
#include <stdio.h>
#define RCPROAM_VM_SCAN_ROWS 25u
#define TRACK_MAP_H 128u
#define TRACK_MAP_W 128u
uint8_t camera_heads_valid,camera_tile_x_cache,camera_tile_y_cache,rcproam_vm_row_head[50];
uint8_t rcproam_vm_band_rows=1,rcproam_vm_band_stride=28;
uint16_t rcproam_vm_band_addr=0x1000;
unsigned calls,bytes;
uint8_t tile(unsigned x,unsigned y){return (x*13+y*31+(x^y))&255;}
void RcpMapRead(uint8_t x,uint8_t y,uint8_t n,uint8_t *p){calls++;bytes+=n;for(unsigned i=0;i<n;i++)p[i]=tile(x+i,y);}
void RcpSpiRead(uint32_t a,unsigned n,uint8_t *p){calls++;bytes+=n;for(unsigned i=0;i<n;i++)p[i]=(a+i)*19;}
void RcpMapReadHeads(uint8_t x,uint8_t y,uint8_t *p){
 assert(x<=124 && y<=124);calls++;bytes+=8;
 for(unsigned col=0;col<2;col++)for(unsigned row=0;row<4;row++)p[col*4+row]=tile(x+col,y+row);
}
'''
suffix='''
void check(unsigned x,unsigned y,unsigned band,unsigned valid){
 rcproam_vm_band_rows=band;camera_heads_valid=valid;calls=bytes=0;
 prepare_track_row_heads(x*8,y*8);
 for(unsigned r=0;r<25;r++)for(unsigned c=0;c<2;c++){
  unsigned my=y+r;if(my>127)my=127;
  uint8_t expected=r<band?(rcproam_vm_band_addr+r*rcproam_vm_band_stride+c)*19:tile(x+c,my);
  assert(rcproam_vm_row_head[r*2+c]==expected);
 }
 camera_tile_x_cache=x;camera_tile_y_cache=y;camera_heads_valid=1;
}
int main(void){
 for(unsigned band=0;band<=25;band++)for(unsigned x=0;x<=100;x+=5){
  check(x,0,band,0);
  for(unsigned y=1;y<=104;y++){check(x,y,band,1);if(band<25)assert(calls==1 && bytes==2);}
  for(unsigned y=104;y-->0;){check(x,y,band,1);if(band<25)assert(calls==1 && bytes==2);}
  check(x,40,band,0);check(x+1,41,band,1);check(x+1,47,band,1);
 }
 check(10,10,1,0);assert(calls==7 && bytes==50);
 check(10,11,1,1);assert(calls==1 && bytes==2);
 puts("PASS actual camera cache: both scroll directions, all band heights, diagonal/jump/invalid refreshes and clamped map edges; full refresh 50 bytes, vertical step 2 bytes");
}
'''
with tempfile.TemporaryDirectory() as tmp:
 p=Path(tmp);(p/'test.c').write_text(prefix+function('read_map_id_run')+'\n'+function('prepare_track_row_heads')+suffix)
 subprocess.run([shutil.which('gcc'),'-O2','-Wall','-Wextra','-Werror',str(p/'test.c'),'-o',str(p/'test')],check=True)
 subprocess.run([str(p/'test')],check=True)
