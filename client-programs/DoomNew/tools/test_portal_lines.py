#!/usr/bin/env python3
"""Compare portal-clipped lines with a slow reference over random apertures."""
from pathlib import Path
import re
import subprocess

ROOT = Path(__file__).resolve().parents[1]
source = (ROOT / 'DoomWireframe.c').read_text()
step = re.search(r'typedef struct \{\n    int16_t y;.*?(?=static void doom_clip_reset)', source, re.S).group()
clipper = source[source.index('static void doom_draw_visible_line('):source.index('static void doom_mark_solid(')]
lerp = source[source.index('static int16_t doom_lerp_y('):source.index('typedef struct {\n    int16_t y;')]
out = ROOT / 'flash_test/portal_lines'
out.mkdir(parents=True, exist_ok=True)
probe = out / 'check.c'
probe.write_text(r'''
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#define DOOM_SCREEN_W 128
#define DOOM_SCREEN_H 64
#define DOOM_RENDER_PROFILE 0
static uint8_t clip_top[128],clip_bottom[128],actual[1024],expected[1024];
static uint8_t *sBuffer=actual;
static void DoomDrawClippedWhiteLine(int16_t x,int16_t y,int16_t x1,int16_t y1){
 int dx=x1-x,dy=y1-y,sx=dx<0?-1:1,sy=dy<0?-1:1;
 if(dx<0)dx=-dx;if(dy>0)dy=-dy;int err=dx+dy;
 for(;;){sBuffer[(y>>3)*128+x]|=1u<<(y&7);if(x==x1 && y==y1)return;
  int e=2*err;if(e>=dy){err+=dy;x+=sx;}if(e<=dx){err+=dx;y+=sy;}}
}
''' + lerp + step + clipper + r'''
static void reference(int x0,int y0,int x1,int y1){
 if(x0==x1){
  if(x0<0 || x0>127)return;int a=y0<y1?y0:y1,b=y0<y1?y1:y0;
  if(a<clip_top[x0])a=clip_top[x0];if(b>clip_bottom[x0])b=clip_bottom[x0];
  if(a<=b)DoomDrawClippedWhiteLine(x0,a,x0,b);return;
 }
 if(x0>x1){int t=x0;x0=x1;x1=t;t=y0;y0=y1;y1=t;}
 int lo=x0<0?0:x0,hi=x1>127?127:x1;if(lo>hi)return;
 int a=y0+(y1-y0)*(lo-x0)/(x1-x0),b=y0+(y1-y0)*(hi-x0)/(x1-x0);
 int dx=hi-lo,dy=b-a,sign=dy<0?-1:1,run=-1,last_y=0,start_y=0;
 if(dy<0)dy=-dy;
 for(int x=lo;x<=hi;x++){
  int y=a+(dx?sign*((dy*(x-lo)+dx/2)/dx):0);
  int visible=clip_top[x]<=clip_bottom[x] && y>=clip_top[x] && y<=clip_bottom[x];
  if(visible){if(run<0){run=x;start_y=y;}last_y=y;}
  else if(run>=0){DoomDrawClippedWhiteLine(run,start_y,x-1,last_y);run=-1;}
 }
 if(run>=0)DoomDrawClippedWhiteLine(run,start_y,hi,last_y);
}
static uint32_t seed=13;
static unsigned rnd(void){seed=seed*1664525u+1013904223u;return seed>>8;}
int main(void){
 for(unsigned i=0;i<100000;i++){
  for(unsigned x=0;x<128;x++){clip_top[x]=rnd()%65;clip_bottom[x]=rnd()%64;}
  int x0=(int)(rnd()%640)-256,x1=(int)(rnd()%640)-256;
  int y0=(int)(rnd()%2048)-1024,y1=(int)(rnd()%2048)-1024;
  if(i%3==0)y0=y1=(int)(rnd()%128)-32;if(i%7==0)x0=x1;
  memset(actual,0xa5,sizeof(actual));memset(expected,0xa5,sizeof(expected));
  sBuffer=expected;reference(x0,y0,x1,y1);sBuffer=actual;doom_draw_visible_line(x0,y0,x1,y1);
  if(memcmp(actual,expected,1024)){fprintf(stderr,"FAIL %u: %d,%d -> %d,%d\n",i,x0,y0,x1,y1);return 1;}
 }
 puts("PASS: 100000 portal lines match reference pixels, including reversed/clipped endpoints and closed columns");
}
''')
for horizontal in (0, 1):
    binary = out / f'check_{horizontal}'
    subprocess.run(['gcc', '-std=gnu17', '-O2', f'-DDOOM_HORIZONTAL_CLIP={horizontal}',
                    str(probe), '-o', str(binary)], check=True)
    print(f'DOOM_HORIZONTAL_CLIP={horizontal}', flush=True)
    subprocess.run([str(binary)], check=True)
