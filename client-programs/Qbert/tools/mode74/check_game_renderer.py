#!/usr/bin/env python3
"""Sanitize real game/renderer across NES gameplay and worst-case native object pools."""
from pathlib import Path
import json,os,subprocess
ROOT=Path(__file__).resolve().parents[2];WORK=ROOT/'build/mode74/stock-host';WORK.mkdir(parents=True,exist_ok=True)
(WORK/'avr').mkdir(exist_ok=True)
(WORK/'avr/pgmspace.h').write_text('/* Host virtual flash helpers are declared by the harness. */\n')
code=r'''
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "@HOST@"
#include "@ASSETS@"
static u8 rom[65536],vram[288],ram[32][32],restore[96];
u8 stock_test_rows[160],stock_test_scratch[32];
static u8 allocated;static unsigned frames,snaps;
static u8 first_line,physical_lines;
static u8 ReadByte(const void *p){uintptr_t a=(uintptr_t)p;assert(a);return a<65536?rom[a]:*(const u8 *)p;}
static u16 ReadWord(const void *p){uintptr_t a=(uintptr_t)p;return a<65536?rom[a]|((u16)rom[a+1]<<8):*(const u16 *)p;}
static void *CopyRom(void *d,const void *s,size_t n){for(size_t i=0;i<n;i++)((u8 *)d)[i]=ReadByte((const u8 *)s+i);return d;}
#define PROGMEM
#define PSTR(s) (s)
#define pgm_read_byte(p) ReadByte(p)
#define pgm_read_word(p) ReadWord(p)
#define memcpy_P(d,s,n) CopyRom(d,s,n)
#define M74_VRAM_OFF ((uintptr_t)vram)
#define M74_RTLIST_OFF ((uintptr_t)restore)
#define QBERT_STOCK_HOST 1
#define M74_CFG_RAM_PALETTE 8
#define M74_CFG_ENABLE 128
#define M74_SPR_FLIPX 1
#define M74_SPR_RAM 2
static u8 m74_config,m74_rtmax;static u16 m74_rows,m74_tdesc,m74_tidx,m74_pal;
static void SetRenderingParameters(u8 first,u8 count){first_line=first;physical_lines=count;}
static void M74_ResReset(void){allocated=0;}
static void M74_PutPixel(u8 c,u8 x,u8 y,u8 flags){
 (void)flags;s16 xx=(s16)x-8,yy=(s16)y-8;if(xx<0||xx>=144||yy<0||yy>=128)return;
 unsigned cell=(yy/8)*18+xx/8;u8 tile=vram[cell];
 if(tile<192){
  assert(allocated<m74_rtmax);restore[allocated*3+2]=tile;
  CopyRom(ram[allocated],(const void *)(uintptr_t)(STOCK_TILE_BASE+tile*32),32);
  tile=192+allocated++;vram[cell]=tile;
 }
 assert(tile-192<32);u8 *b=&ram[tile-192][(yy&7)*4+(xx&7)/2];
 *b=(xx&1)?(*b&240)|(c&15):(*b&15)|(c<<4);
}
static void M74_BlitSprite(u16 source,u8 x,u8 y,u8 flags){
 /* The stock blitter allocates all covered cells before testing alpha. */
 for(s16 yy=((s16)y-8)&~7;yy<(s16)y;yy+=8)for(s16 xx=((s16)x-8)&~7;xx<(s16)x;xx+=8){
  if(xx<0||xx>=144||yy<0||yy>=128)continue;
  unsigned cell=(yy/8)*18+xx/8;u8 tile=vram[cell];
  if(tile<192){
   assert(allocated<m74_rtmax);restore[allocated*3+2]=tile;
   CopyRom(ram[allocated],(const void *)(uintptr_t)(STOCK_TILE_BASE+tile*32),32);
   vram[cell]=192+allocated++;
  }
 }
 for(u8 yy=0;yy<8;yy++)for(u8 xx=0;xx<8;xx++){
  u8 sx=(flags&1)?7-xx:xx;
  u8 b=(flags&2)?stock_test_scratch[yy*4+sx/2]:rom[source+yy*4+sx/2];
  u8 c=(sx&1)?b&15:b>>4;if(c)M74_PutPixel(c,x+xx,y+yy,0);
 }
}
#include "@GAME@"
#include "@CPU@"
#include "@RENDERER@"
u16 ReadJoypad(u8 player){(void)player;return 0;}
static void Draw(void){
 u32 before=QbertStateHash();u8 old=stock_snapped;StockDraw();
 assert(before==QbertStateHash());assert(!stock_render_error);assert(allocated<=32);
 for(unsigned i=0;i<288;i++)assert(vram[i]<STOCK_TILES||(vram[i]>=192&&vram[i]<224));
 assert(first_line==20+(224-physical_lines)/2);
 unsigned at=2;u8 row=stock_test_rows[0];
 for(u8 line=0;line<physical_lines;line++){
  if(line==stock_test_rows[at]){row=stock_test_rows[at+1];at+=3;assert(at<160);}
  assert(row==(unsigned)line*stock_view_height/physical_lines);row++;
 }
 assert(stock_test_rows[at]==255&&at<=158);
 s16 top=32767,bottom=-32767;u8 players=0;
 for(u8 i=0;i<2;i++){
  u8 phase=qbert.zp[0x53+i];if(phase>=5&&phase<12)continue;
  s16 y=ActorY(i),base=y+Height(qbert.objects[0x10+i])-8;if(y<top)top=y;if(base>bottom)bottom=base;players++;
 }
 if(players&&((bottom+16-stock_view_height+7)&~7)<=((top-8)&~7)){
  assert(top-camera_y>=8);assert(bottom+8-camera_y<=stock_view_height-8);
 }
 assert(!qbert.fault);
 frames++;snaps+=(u8)(stock_snapped-old);
}
int main(void){
 FILE *f=fopen("mode74/game/tiles.bin","rb");assert(f);size_t n=fread(rom+STOCK_ASSET_BASE,1,sizeof rom-STOCK_ASSET_BASE,f);assert(n>0&&!ferror(f));fclose(f);
 StockVideoInit();
 for(u8 view=0;view<3;view++){
 StockSetView(view);StockMenu(0,0);StockMenu(1,1);StockLobby(0);StockLobby(0xe4);
 for(u8 mode=0;mode<9;mode++){
  QbertStartNetworkGame(mode,mode+1);
  for(unsigned t=0;t<3000;t++){
   u8 a=(t/19)%4,b=(t/31)%4;QbertSetPlayerInput(0,a==0,a==1,a==2,a==3,0,0);QbertSetPlayerInput(1,b==3,b==2,b==1,b==0,0,0);QbertTick();
   if(!(t&1))Draw();
  }
 }
 for(u8 stage=0;stage<36;stage++)for(u8 alignment=0;alignment<64;alignment++){
  QbertStartNetworkGame(stage/4,stage+1);qbert.zp[0x49]=stage;NesBuildBoard();
  for(u8 i=0;i<16;i++){
   qbert.objects[0x10+i]=i<2?(i?13:5):i>=9?63+(alignment&3):1+(alignment+i*7)%66;qbert.objects[0x60+i]=30+(alignment>>3)+(i/6)*48;
   qbert.objects[0x70+i]=56;qbert.objects[0x80+i]=6+(alignment&7)+(i%6)*48;
   qbert.objects[0x40+i]=(i&3)==2?32:0;
   if(i<2){qbert.invulnerable[i]=0;qbert.zp[0x53+i]=0;}
   else if(i<9)qbert.aux[0x11+i]=i-2;
  }
  Draw();
 }
 }
 /* Maximal valid NES pools: two jumping players, seven long Coilys,
  * seven flat discs. The minimum reservations consume all 32 RAM tiles. */
 for(u8 alignment=0;alignment<64;alignment++){
  QbertStartNetworkGame(8,1);
  for(u8 i=0;i<16;i++){
   qbert.objects[0x10+i]=i==0?5:i==1?13:i<9?59:63;
   qbert.objects[0x60+i]=75+(i/6)*48+(alignment>>3);qbert.objects[0x70+i]=56;
   qbert.objects[0x80+i]=6+(i%6)*48+(alignment&7);
   if(i<2)qbert.invulnerable[i]=0;
  }
  Draw();
 }
 /* Every source animation, including tall poses, is safe at the top edge. */
 for(u8 pose=1;pose<70;pose++)for(s16 yy=-16;yy<=8;yy++){
  QbertStartNetworkGame(0,1);qbert.invulnerable[0]=0;
  qbert.objects[0x10]=pose;qbert.objects[0x60]=yy+56;qbert.zp[0x53]=6;
  Draw();
 }
 /* A short view expands for separated walking teammates. */
 StockSetView(2);QbertStartNetworkGame(0,1);
 for(u8 i=0;i<2;i++){qbert.objects[0x10+i]=i?9:1;qbert.objects[0x70+i]=56;qbert.objects[0x60+i]=56+i*160;qbert.zp[0x53+i]=0;}
 Draw();assert(stock_view_height==112&&physical_lines==144);
 qbert.objects[0x61]=248;Draw();assert(stock_view_height==128&&physical_lines==144);
 assert(snaps>0);
 f=fopen("verification/mode74-stock-renderer.json","w");assert(f);
 fprintf(f,"{\n  \"result\": \"PASS\",\n  \"game_ticks\": 81000,\n  \"rendered_frames\": %u,\n  \"nes_rounds\": 36,\n  \"viewports\": 3,\n  \"busy_camera_alignments_per_layout_per_viewport\": 64,\n  \"maximum_ram_tiles\": %u,\n  \"alignment_adjustments\": %u,\n  \"row_selectors_valid\": true,\n  \"shared_camera_and_expansion_checked\": true,\n  \"simulation_unmodified_by_rendering\": true,\n  \"address_and_undefined_sanitizers\": true\n}\n",frames,stock_peak_tiles,snaps);fclose(f);return 0;
}
'''.replace('@HOST@',str(ROOT/'tests/host/uzebox.h')).replace('@ASSETS@',str(ROOT/'mode74/game/assets.h')).replace('@GAME@',str(ROOT/'mode74/nes/Game.c')).replace('@CPU@',str(ROOT/'mode74/nes/Cpu.c')).replace('@RENDERER@',str(ROOT/'mode74/nes/Renderer.c'))
(WORK/'check.c').write_text(code)
subprocess.run(['gcc','-std=gnu99','-O1','-g','-fsanitize=address,undefined','-fno-omit-frame-pointer','-Wno-unused-label','-Wno-unused-function','-I'+str(WORK),'-I'+str(ROOT/'tests/host'),str(WORK/'check.c'),'-o',str(WORK/'check')],check=True)
subprocess.run([str(WORK/'check')],cwd=ROOT,check=True,env=dict(os.environ,ASAN_OPTIONS='detect_leaks=0:halt_on_error=1',UBSAN_OPTIONS='halt_on_error=1'))
print((ROOT/'verification/mode74-stock-renderer.json').read_text())
