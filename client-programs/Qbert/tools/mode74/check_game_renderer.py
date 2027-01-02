#!/usr/bin/env python3
"""Sanitize real game/renderer across NES gameplay and worst-case native object pools."""
from pathlib import Path
import json,os,subprocess
ROOT=Path(__file__).resolve().parents[2];WORK=ROOT/'build/mode74/stock-host';WORK.mkdir(parents=True,exist_ok=True)
(WORK/'avr').mkdir(exist_ok=True)
(WORK/'spiram.h').write_text('#include <uzebox.h>\nvoid SpiRamReadInto(u8,u16,void*,u16);void SpiRamWriteFrom(u8,u16,void*,u16);\n')
(WORK/'avr/pgmspace.h').write_text('/* Host virtual flash helpers are declared by the harness. */\n')
code=r'''
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "@HOST@"
#include "@ASSETS@"
static u8 rom[65536],vram[288],cache[131072];
u8 stock_test_rows[160],stock_test_work[256],stock_test_ram[35][32],stock_row_types[32],stock_test_padded[48];
static unsigned frames,overlay_frames,pixel_cases;static u8 first_line,physical_lines;
static u8 ReadByte(const void *p){uintptr_t a=(uintptr_t)p;assert(a);return a<65536?rom[a]:*(const u8 *)p;}
static u16 ReadWord(const void *p){uintptr_t a=(uintptr_t)p;return a<65536?rom[a]|((u16)rom[a+1]<<8):*(const u16 *)p;}
static void *CopyRom(void *d,const void *s,size_t n){for(size_t i=0;i<n;i++)((u8 *)d)[i]=ReadByte((const u8 *)s+i);return d;}
static int CompareRom(const void *d,const void *s,size_t n){for(size_t i=0;i<n;i++)if(((const u8 *)d)[i]!=ReadByte((const u8 *)s+i))return 1;return 0;}
void SpiRamReadInto(u8 bank,u16 at,void *dst,u16 n){assert((u32)bank*65536+at+n<=sizeof(cache));memcpy(dst,cache+(u32)bank*65536+at,n);}
void SpiRamWriteFrom(u8 bank,u16 at,void *src,u16 n){assert((u32)bank*65536+at+n<=sizeof(cache));memcpy(cache+(u32)bank*65536+at,src,n);}
#define PROGMEM
#define PSTR(s) (s)
#define pgm_read_byte(p) ReadByte(p)
#define pgm_read_word(p) ReadWord(p)
#define memcpy_P(d,s,n) CopyRom(d,s,n)
#define memcmp_P(d,s,n) CompareRom(d,s,n)
#define M74_VRAM_OFF ((uintptr_t)vram)
#define QBERT_STOCK_HOST 1
#define M74_CFG_RAM_TDESC 2
#define M74_CFG_RAM_PALETTE 8
#define M74_CFG_ENABLE 128
static u8 m74_config;static u16 m74_rows,m74_tdesc,m74_tidx,m74_pal;
static void SetRenderingParameters(u8 first,u8 count){first_line=first;physical_lines=count;}
#include "@GAME@"
#include "@CPU@"
#include "@MERGE@"
#include "@RENDERER@"
u16 ReadJoypad(u8 player){(void)player;return 0;}
static void Draw(void){
 QbertGame original=qbert;u32 before=QbertStateHash();StockDraw();
 if(stock_render_error){fprintf(stderr,"Render error %u mode %u view %u tick %lu camera %d,%d used %u\n",stock_render_error,qbert.mode,stock_view,(unsigned long)qbert.frame,stock_camera_x,stock_camera_y,used[0]+used[1]);abort();}
 assert(used[0]<=35&&used[1]<=32);
 for(unsigned i=0;i<288;i++)assert(vram[i]<STOCK_TILES||(vram[i]>=192&&vram[i]<232));
 assert(first_line==20+(224-physical_lines)/2);
 unsigned at=2;u8 row=stock_test_rows[0];
 for(u8 line=0;line<physical_lines;line++){
  if(line==stock_test_rows[at]){row=stock_test_rows[at+1];at+=3;assert(at<160);}
  assert(row==(unsigned)line*stock_view_height/physical_lines);row++;
 }
 assert(stock_test_rows[at]==255&&at<=158);
 assert(stock_camera_x>=0&&stock_camera_x<=256-STOCK_VIEW_WIDTH&&stock_camera_y>=0&&stock_camera_y<=224-stock_view_height);
 overlay_frames+=!!stock_game_saved;StockRestoreGame();assert(!memcmp(&original,&qbert,sizeof(qbert)));assert(before==QbertStateHash());assert(!qbert.fault);frames++;
}

static u8 Pixel(const u8 *data,u8 x,u8 y){u8 b=data[y*4+x/2];return(x&1)?b&15:b>>4;}
static void ComparePixels(const ActorImage *actors,u8 count,const u8 *background){
 for(u8 y=8;y<stock_view_height;y++)for(u8 x=0;x<STOCK_VIEW_WIDTH;x++){
  u16 at=(u16)(y/8)*STOCK_VIEW_TILES+x/8;u8 bg=background[at],expected=Pixel(rom+STOCK_TILE_BASE+(u16)bg*32,x&7,y&7);
  if(bg<STOCK_BOARD_TILES)for(u8 i=0;i<count;i++){
   const ActorImage *a=actors+i;s16 sx=x-AX(a),sy=y-AY(a);
   if(sx<0||sx>=a->width||sy<0||sy>=a->height)continue;
   u16 entry=ReadWord((const void *)(uintptr_t)(a->grid+((sy/8)*((a->width+7)/8)+sx/8)*2));if(entry==65535)continue;
   u8 cx=sx&7;if(entry&32768)cx=7-cx;
   u8 color=Pixel(cache+65536+(entry&32767)*32,cx,sy&7);
   if(color&&(!BEHIND(a)||!Pixel(rom+STOCK_TILE_BASE+(u16)bg*32,x&7,y&7)))expected=color;
  }
  u8 tile=vram[at],actual;
  if(tile<192)actual=Pixel(rom+STOCK_TILE_BASE+(u16)tile*32,x&7,y&7);
  else{u8 bank=stock_row_types[y/8]==5,slot=tile-192-(bank?8:5);assert(slot<used[bank]);actual=Pixel(RAMTILE(bank,slot),x&7,y&7);}
  if(actual!=expected){fprintf(stderr,"Pixel mismatch case %u at %u,%u expected %u actual %u\n",pixel_cases,x,y,expected,actual);abort();}
 }
 pixel_cases++;
}
static void PixelChecks(void){
 StockSetView(0);StockSetFocus(0);QbertStartNetworkGame(0,1);stock_camera_x=stock_camera_y=0;
 for(u8 pose=1;pose<70;pose++)for(u8 alignment=0;alignment<8;alignment++)for(u8 behind=0;behind<2;behind++)for(u8 ay=0;ay<2;ay++){
  memset(vram,0,sizeof(vram));Board();u8 bg[288];memcpy(bg,vram,sizeof(bg));
  ActorImage a;u8 count=Image(&a,pose,48+alignment,40+ay*16+((alignment*3)&7),behind);Compose(&a,count);assert(!stock_render_error);ComparePixels(&a,count,bg);StockRestoreGame();

 }
 ActorImage a;assert(Image(&a,1,48,48,0)&&a.width==16&&a.height==16);
 assert(Image(&a,59,48,48,0)&&a.width==16&&a.height==40);
 assert(Image(&a,42,48,48,0)&&a.width==24&&a.height==16);
 assert(Image(&a,41,48,48,0)&&a.width==17&&a.height==24);
}
int main(void){
 FILE *f=fopen("mode74/game/tiles.bin","rb");assert(f);size_t n=fread(rom+STOCK_ASSET_BASE,1,sizeof rom-STOCK_ASSET_BASE,f);assert(n>0&&!ferror(f));fclose(f);
 f=fopen("mode74/game/assets.dat","rb");assert(f);assert(fread(cache,1,sizeof(cache),f)>65536);fclose(f);StockVideoInit();assert(stock_view==0);PixelChecks();
 for(u8 view=0;view<1;view++){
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
 Draw();assert(stock_view_height==64&&physical_lines==64);
 qbert.objects[0x61]=248;Draw();assert(stock_view_height==64&&physical_lines==64);
 StockSetView(0);QbertStartNetworkGame(0,1);
 for(u8 i=0;i<2;i++){qbert.zp[0x53+i]=0;qbert.invulnerable[i]=0;qbert.objects[0x80+i]=48+i*176;qbert.objects[0x70+i]=56+i*144;qbert.objects[0x60+i]=qbert.objects[0x70+i];}
 StockSetFocus(1);Draw();assert(vram[7*STOCK_VIEW_TILES+22]==Glyph('2')&&vram[7*STOCK_VIEW_TILES+23]==Glyph('>'));s16 x1=stock_camera_x,y1=stock_camera_y;
 StockSetFocus(2);Draw();assert(vram[24]==Glyph('<')&&vram[25]==Glyph('1'));assert(stock_camera_x>x1&&stock_camera_y>y1);
 StockSetFocus(0);Draw();assert(stock_camera_x>=x1&&stock_camera_x<=256-STOCK_VIEW_WIDTH);
 assert(stock_snapped==0&&overlay_frames>0);

 f=fopen("verification/mode74-stock-renderer.json","w");assert(f);
 fprintf(f,"{\n  \"result\": \"PASS\",\n  \"game_ticks\": 27000,\n  \"rendered_frames\": %u,\n  \"nes_rounds\": 36,\n  \"viewports\": 1,\n  \"busy_camera_alignments_per_layout_per_viewport\": 64,\n  \"maximum_ram_tiles\": %u,\n  \"alignment_adjustments\": %u,\n  \"row_selectors_valid\": true,\n  \"camera_modes_and_edge_indicators_checked\": true,\n  \"complete_game_state_roundtrip_checked\": true,\n  \"pixel_reference_cases\": %u,\n  \"frames_using_game_tile_bank\": %u,\n  \"simulation_unmodified_by_rendering\": true,\n  \"address_and_undefined_sanitizers\": true\n}\n",frames,stock_peak_tiles,0,pixel_cases,overlay_frames);fclose(f);return 0;
}
'''.replace('@HOST@',str(ROOT/'tests/host/uzebox.h')).replace('@ASSETS@',str(ROOT/'mode74/game/assets.h')).replace('@GAME@',str(ROOT/'mode74/nes/Game.c')).replace('@CPU@',str(ROOT/'mode74/nes/Cpu.c')).replace('@RENDERER@',str(ROOT/'mode74/nes/Renderer.c')).replace('@MERGE@',str(ROOT/'mode74/game/merge.c'))
(WORK/'check.c').write_text(code)
subprocess.run(['gcc','-std=gnu99','-O1','-g','-fsanitize=address,undefined','-fno-omit-frame-pointer','-Wno-unused-label','-Wno-unused-function','-I'+str(WORK),'-I'+str(ROOT/'tests/host'),str(WORK/'check.c'),'-o',str(WORK/'check')],check=True)
subprocess.run([str(WORK/'check')],cwd=ROOT,check=True,env=dict(os.environ,ASAN_OPTIONS='detect_leaks=0:halt_on_error=1',UBSAN_OPTIONS='halt_on_error=1'))
print((ROOT/'verification/mode74-stock-renderer.json').read_text())
