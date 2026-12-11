#!/usr/bin/env python3
"""Exercise the real spectrum renderer: 32 equal columns, full width, 3 rows."""
from pathlib import Path
import subprocess,tempfile
r=Path(__file__).resolve().parents[1];s=(r/'UzenetRadio.c').read_text()
a=s.index('static void spectrum_render(uint8_t force)\n{');b=s.index('\n#include "../../uzenet-common/uzenet-radio-pcm.h"',a)
code='''#include <stdint.h>
#include <string.h>
#include <assert.h>
#include <stdio.h>
#define PROGMEM __attribute__((used))
#define RAM_TILES_COUNT 4u
#define pgm_read_byte(p) (*(const uint8_t *)(p))
#include "radio_layout.h"
#include "radio_jitter_layout.h"
#include "data/radio_mode3_tiles.h"
static uint16_t spectrum_head,spectrum_tail;
static uint32_t spectrum_played;
static uint8_t spectrum_dirty=1u,spectrum_active;
static uint8_t spectrum_levels[16],vram[512],diagnostics_visible,browser_visible,modal_visible,client_frame_clock,network_ui;
static uint8_t network_screen(void){return network_ui;}
static uint8_t playback_started=1,paused,spectrum_requested=30;
static uint32_t due[256];
static uint8_t bands[256][16];
static unsigned level_reads;
static unsigned slot(uint8_t b,uint16_t o){uint32_t a=((uint32_t)b<<16)|o;assert(a>=UR_RADIO_SPECTRUM_BASE);return (a-UR_RADIO_SPECTRUM_BASE)/20u;}
static uint32_t SpiRamReadU32(uint8_t b,uint16_t o){unsigned i=slot(b,o);assert(i<256);return due[i];}
static void SpiRamReadInto(uint8_t b,uint16_t o,uint8_t*p,uint8_t n){unsigned i=slot(b,o);assert(i<256 && n==16);++level_reads;memcpy(p,bands[i],16);}
'''+s[a:b]+'''
int main(void){
 for(unsigned q=0;q<16;++q){
  memset(vram,238,sizeof(vram));memset(spectrum_levels,q|(q<<4),16);spectrum_render(1);
  for(unsigned row=0;row<16;++row)for(unsigned col=0;col<32;++col){
   uint8_t value=vram[row*32+col];
   if(row>2)assert(value==238);
   else{
    unsigned found=0;
    for(unsigned height=0;height<9;++height){unsigned tile=row==2?radio_eq_border_tiles[col==0?1:col==31?2:0][height]:RADIO_TILE_BAR+height;found|=value==RAM_TILES_COUNT+tile;}
    assert(found);
    if(col>0 && col<31)assert(value==vram[row*32+1]);
   }
  }
  if(q==15)for(unsigned i=0;i<3*32;++i){unsigned col=i%32;unsigned tile=i>=64?radio_eq_border_tiles[col==0?1:col==31?2:0][8]:RADIO_TILE_BAR+8;assert(vram[i]==RAM_TILES_COUNT+tile);}
 }
 for(unsigned i=0;i<32;i+=2)spectrum_levels[i/2]=(i&15)|(((i+1)&15)<<4);
 spectrum_render(1);
 for(unsigned row=0;row<3;++row)for(unsigned col=1;col<15;++col)assert(vram[row*32+col]==vram[row*32+col+16]);
 paused=1;spectrum_render(1);
 for(unsigned i=0;i<3*32;++i){unsigned col=i%32;unsigned tile=i>=64?radio_eq_border_tiles[col==0?1:col==31?2:0][0]:RADIO_TILE_BAR;assert(vram[i]==RAM_TILES_COUNT+tile);}
 /* A delayed foreground discards obsolete levels without reading all of
  * their payloads. A future timestamp must remain queued. */
 paused=0;spectrum_head=4;spectrum_tail=0;spectrum_played=250;
 for(unsigned i=0;i<4;++i){due[i]=100*i;memset(bands[i],i*17,16);}
 level_reads=0;spectrum_render(1);
 assert(spectrum_tail==3 && level_reads==1 && spectrum_levels[0]==34);
 for(unsigned i=0;i<20;++i)spectrum_render(0);
 assert(spectrum_tail==3 && level_reads==1);
 spectrum_played=300;spectrum_render(1);
 assert(spectrum_tail==4 && level_reads==2 && spectrum_levels[0]==51);
 /* Queue wrap and frame throttling retain a dirty update. */
 spectrum_tail=255;spectrum_head=1;spectrum_played=600;
 due[255]=400;due[0]=500;memset(bands[255],0x55,16);memset(bands[0],0x66,16);
 client_frame_clock=1;spectrum_render(0);assert(spectrum_dirty && level_reads==3);
 client_frame_clock=2;spectrum_render(0);assert(!spectrum_dirty && spectrum_tail==1 && spectrum_levels[0]==0x66);
 puts("PASS: 32 equally wide EQ bands fill every column of all three rows, including fourth and rightmost bands");
}
'''
with tempfile.TemporaryDirectory(prefix='radio-spectrum-layout-') as d:
 p=Path(d);(p/'test.c').write_text(code)
 subprocess.run(['gcc','-std=c11','-Wall','-Wextra','-Werror','-I'+str(r),str(p/'test.c'),'-o',str(p/'test')],check=True)
 subprocess.run([str(p/'test')],check=True)
