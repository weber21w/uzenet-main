"""Execute the production prefetch function against reference flash tile pixels."""
from pathlib import Path
import shutil, subprocess, tempfile
r=Path(__file__).resolve().parents[1];s=(r/'RcProAm.c').read_text()
a=s.index('__attribute__((optimize("O2"))) static void init_ram_tile_backgrounds(')
b=s.index('\nstatic void prepare_track_row_heads(',a)
body=s[a:b]
test=r'''
#include <stdint.h>
#include <assert.h>
#include <stdio.h>
#include <string.h>
#define RCPROAM_VM_VISIBLE_W_PX 224u
#define RCPROAM_VM_TILE_BYTES 64u
uint8_t rcproam_vm_edge_pixels[400],rcproam_vm_ram_tile_used;
uint16_t rcproam_vm_ram_tile_cell[32];
uint8_t rcproam_track_tiles[256*64],pixels[32*64+2];
unsigned copies,reads; uint32_t rng=195;
unsigned rnd(void){rng=rng*1664525u+1013904223u;return rng>>8;}
uint8_t *RcProAmVmBuildRamTilePtr(uint8_t i){return pixels+1+i*64;}
uint8_t map(uint8_t x,uint8_t y){return (uint8_t)(x*19u+y*37u);}
void read_map_id_run(uint8_t y,uint8_t x,uint8_t count,uint8_t *out){
 assert(!copies);reads++;
 if(y>=128)y=127;if(x>=128)x=127;
 for(unsigned i=0;i<count;i++)out[i]=map(x+i<128?x+i:127,y);
}
void RcpCopyTile64(uint8_t *dst,const uint8_t *src){copies++;memcpy(dst,src,64);}
/* The native test checks the production producer/call arguments; the AVR
 * builder probe separately executes the real assembly batch implementation. */
void RcpCopyTilesFromIds(uint8_t first,uint8_t count,const uint8_t *ids){
 for(unsigned i=0;i<count;i++)RcpCopyTile64(pixels+1+(first+i)*64,rcproam_track_tiles+ids[i]*64);
}
'''+body+r'''
int main(void){
 for(unsigned i=0;i<sizeof(rcproam_track_tiles);i++)rcproam_track_tiles[i]=(i*17u)^(i>>6);
 for(unsigned t=0;t<30000;t++){
  uint8_t first=t%14,n=t%33;if(first>n)first=n;
  uint8_t tx=rnd()%128,ty=rnd()%128;
  uint16_t cells[25*29];unsigned available=0;
  for(unsigned y=0;y<25;y++)for(unsigned x=0;x<29;x++)cells[available++]=(y<<8)|x;
  for(unsigned i=0;i<n;i++){unsigned k=i+rnd()%(available-i);uint16_t v=cells[k];cells[k]=cells[i];cells[i]=v;}
  for(unsigned i=0;i<n;i++)for(unsigned j=i+1;j<n;j++)if(cells[i]>cells[j]){uint16_t v=cells[i];cells[i]=cells[j];cells[j]=v;}
  memcpy(rcproam_vm_ram_tile_cell,cells,n*2);rcproam_vm_ram_tile_used=n;
  memset(pixels,0xa5,sizeof(pixels));memset(rcproam_vm_edge_pixels,0x5a,sizeof(rcproam_vm_edge_pixels));
  copies=reads=0;init_ram_tile_backgrounds(tx,ty,first);
  assert(copies==(unsigned)(n-first));assert(reads<=copies);
  assert(pixels[0]==0xa5 && pixels[sizeof(pixels)-1]==0xa5);
  for(unsigned i=0;i<first*64u;i++)assert(pixels[1+i]==0xa5);
  for(unsigned i=first;i<n;i++){
   unsigned x=tx+(uint8_t)cells[i],y=ty+(cells[i]>>8);if(x>=128)x=127;if(y>=128)y=127;
   assert(!memcmp(pixels+1+i*64,rcproam_track_tiles+map(x,y)*64,64));
  }
  for(unsigned i=n*64;i<32*64;i++)assert(pixels[1+i]==0xa5);
  for(unsigned i=0;i<400;i++)if(i<32||i>=64)assert(rcproam_vm_edge_pixels[i]==0x5a);
 }
 puts("PASS production background prefetch: 30000 layouts, pixel reference, GUI prefix, edge clamps, scratch and RAM canaries, reads before copies");
}
'''
with tempfile.TemporaryDirectory() as tmp:
 p=Path(tmp);(p/'test.c').write_text(test)
 for flags in [[],['-D__AVR__=1','-DRCP_VM_ASM_BUILDERS=1']]:
  subprocess.run([shutil.which('gcc'),'-std=c99','-O2','-Wall','-Wextra','-Werror','-Wno-misleading-indentation',*flags,str(p/'test.c'),'-o',str(p/'test')],check=True)
  subprocess.run([str(p/'test')],check=True)
