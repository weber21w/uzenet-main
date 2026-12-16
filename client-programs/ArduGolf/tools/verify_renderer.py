#!/usr/bin/env python3
"""Differential checks for the actual renderer sort/culling and box rejection."""
from pathlib import Path
import os
import subprocess
import tempfile
import sys

ROOT = Path(__file__).resolve().parents[1]
source = (ROOT / 'ArduGolf.c').read_text()
subprocess.run([sys.executable, str(ROOT / 'tools/build_inv_sqrt.py'), '--check'], check=True)
baseline = r'''
#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#define NOINLINE __attribute__((noinline))
#define FORCEINLINE __attribute__((always_inline)) inline
#define FBW 128
#define FBH 64
#define FB_FRAC_COEF 8
#define BALL_RADIUS 128
#define PROGMEM
#define myassert assert
#define pgm_read_byte(p) (*(const uint8_t *)(p))
#define pgm_read_word(p) (*(const uint16_t *)(p))
#define tmin(a,b) ((a)<(b)?(a):(b))
#define FDIST_CAMY_MOD 1
#define tmin3(a,b,c) ((a)<(b)?((a)<(c)?(a):(c)):((b)<(c)?(b):(c)))
typedef struct { int16_t x,y; } dvec2;
typedef struct { int16_t x,y,z; } dvec3;
typedef struct { uint8_t i0,i1,i2,pt; } face;
typedef uint8_t u8;
typedef uint16_t u16;
static uint8_t buf[1024],forder[100];
static const uint8_t SET_MASK[8]={1,2,4,8,16,32,64,128};
static dvec2 vs[100];
#define buf_fdist ((uint16_t *)(buf+316))
#define buf_vdist ((uint16_t *)(buf+100))
#define buf_tvz ((int16_t *)(buf+624))
#define buf_vy2 ((uint16_t *)(buf+824))
#define buf_clip (buf+524)
static const uint8_t FACE_SKIP_PT=254,FACE_BALL_PT=255;
static void reset_forder(uint8_t n) { for(uint8_t i=0;i<n;++i) forder[i]=i; }
static uint32_t seed=0x2b137acd;
static uint32_t rnd(void) { seed^=seed<<13;seed^=seed>>17;seed^=seed<<5;return seed; }
static uint16_t mul_f8_u16_u16(uint16_t a,uint16_t b) { return (uint16_t)(((uint32_t)a*b)>>8); }
static bool original_transformed(face f) {
 if(f.pt==FACE_SKIP_PT)return false;
 if(f.pt==FACE_BALL_PT)return true;
 int16_t x0=vs[f.i0].x,y0=vs[f.i0].y,z0=buf_tvz[f.i0];
 int16_t x1=vs[f.i1].x,y1=vs[f.i1].y,z1=buf_tvz[f.i1];
 int16_t x2=vs[f.i2].x,y2=vs[f.i2].y,z2=buf_tvz[f.i2];
 if(x0 < -z0 && x1 < -z1 && x2 < -z2)return false;
 if(x0 > z0 && x1 > z1 && x2 > z2)return false;
 if(y0 > (z0>>1) && y1 > (z1>>1) && y2 > (z2>>1))return false;
 if(y0 < -(z0>>1) && y1 < -(z1>>1) && y2 < -(z2>>1))return false;
 return true;
}
static bool original_projected(face f) {
 if(f.pt==FACE_SKIP_PT)return false;
 if(f.pt==FACE_BALL_PT)return true;
 int16_t minx=vs[f.i0].x,maxx=minx,miny=vs[f.i0].y,maxy=miny;
 uint8_t indices[]={f.i1,f.i2};
 for(uint8_t i=0;i<2;++i) {
  dvec2 v=vs[indices[i]];
  if(v.x<minx)minx=v.x;if(v.x>maxx)maxx=v.x;
  if(v.y<miny)miny=v.y;if(v.y>maxy)maxy=v.y;
 }
 return maxx>=0 && minx<1024 && minx!=maxx && maxy>=0 && miny<512 && miny!=maxy;
}
'''
functions = source[source.index('static bool projected_face_visible('):
                   source.index('static void cull_transformed_faces(')]
functions += source[source.index('static uint8_t ag_sorted_count;'):
                    source.index('\n#ifndef ARDUINO\nstatic int ortho_zoom;')]
functions += source[source.index('static FORCEINLINE uint16_t calc_geometry_fdist('):
                    source.index('static bool projected_face_visible(')]
functions += (ROOT / 'data/ArduGolfInvSqrt.inc').read_text()
functions += source[source.index('static uint16_t inv_sqrt('):source.index('dvec3 normalized(')]
assets = (ROOT / 'ArduGolf.inc').read_text()
font_end = assets.index('};', assets.index('static const uint16_t FONT_DATA')) + 2
functions += assets[assets.index('#define FD3('):font_end] + '\n'
functions += source[source.index('static u16 font_columns('):source.index('void draw_text(')]
reject = source[source.index('    if(pt.x < -bsize.x - BALL_RADIUS'):
                source.index('    // early exit if no collision')]
functions += '\nstatic bool reject_box(dvec3 bsize,dvec3 pt) {\n' + reject.replace('return;', 'return true;') + 'return false; }\n'
tests = r'''
static uint8_t original_font(uint8_t x,uint8_t y,char c,uint8_t *reference) {
 uint8_t width=char_width(c);
 if(c==' ')return width;
 uint16_t columns=font_columns(c);
 for(uint8_t cx=0;cx<width;++cx,columns>>=5) {
  uint8_t bits=columns&31;
  if((uint16_t)x+cx>=128)continue;
  for(uint8_t cy=0;cy<5;++cy) if((bits&(1u<<cy)) && (uint16_t)y+cy<64)
   reference[((y+cy)/8)*128+x+cx]|=1u<<((y+cy)&7);
 }
 return width;
}
int main(void) {
 for(uint16_t a=0;a<763;++a) assert(inv_sqrt(a)==ag_inv_sqrt[a]);
 for(unsigned sample=0;sample<16384;++sample) {
  uint8_t reference[1024];
  for(unsigned i=0;i<1024;++i)buf[i]=(uint8_t)(sample+i*53);
  memcpy(reference,buf,1024);
  uint8_t choices[]={0,1,125,126,127,128,255,(uint8_t)rnd()};
  uint8_t x=choices[sample&7],y=sample>>6;char c=(char)rnd();
  assert(original_font(x,y,c,reference)==draw_char(x,y,c));
  assert(!memcmp(reference,buf,1024));
 }
 unsigned sorts=0;
 for(unsigned group=0;group<512;++group) for(unsigned variant=0;variant<16;++variant) {
  unsigned n=group<101?group:group<202?201-group:rnd()%101;
  uint8_t expected[100];uint16_t distances[100];
  for(unsigned i=0;i<n;++i) {
   distances[i]=variant==0?42:variant==1?i:variant==2?100-i:variant<8?rnd()%16:rnd();
   buf_fdist[i]=distances[i];expected[i]=i;
  }
  for(unsigned i=1;i<n;++i) {
   uint8_t index=expected[i];unsigned j=i;
   while(j && distances[expected[j-1]]<distances[index]) { expected[j]=expected[j-1];--j; }
   expected[j]=index;
  }
  sort_projected_faces(n);
  assert(!memcmp(expected,forder,n));assert(!memcmp(distances,buf_fdist,n*2));++sorts;
 }
 for(unsigned sample=0;sample<200000;++sample) {
  if(!(sample%100)) for(unsigned i=0;i<100;++i) {
   vs[i]=(dvec2){(int16_t)(rnd()%32768)-16384,(int16_t)(rnd()%32768)-16384};
   buf_tvz[i]=(int16_t)(rnd()%32768)-16384;buf_clip[i]=transformed_vertex_clipcode(i);
  }
  face f={rnd()%100,rnd()%100,rnd()%100,(uint8_t)rnd()};
  assert(original_transformed(f)==transformed_face_maybe_visible(f));
  assert(original_projected(f)==projected_face_visible(f));
 }
 for(unsigned sample=0;sample<200000;++sample) {
  int16_t nearest=32767;
  for(unsigned i=0;i<3;++i) {
   int16_t y=sample<4?(int16_t)(32765+sample):(int16_t)rnd();
   int16_t absolute=y<0?(int16_t)-y:y;
   if(absolute<nearest)nearest=absolute;
   buf_vy2[i]=(uint32_t)((int32_t)y*y)>>16;
   buf_vdist[i]=(uint16_t)rnd();
  }
  uint16_t magnitude=(uint16_t)nearest;
  uint16_t expected=buf_vdist[0]+buf_vdist[1]+buf_vdist[2]+(((uint32_t)magnitude*magnitude)>>16)*16u;
  assert(calc_geometry_fdist((face){0,1,2,0})==expected);
 }
 for(unsigned sample=0;sample<200000;++sample) {
  dvec3 size={(rnd()&255)*16,(rnd()&255)*16,(rnd()&255)*16};
  dvec3 point={(int16_t)rnd(),(int16_t)rnd(),(int16_t)rnd()};
  int16_t p[]={point.x,point.y,point.z},b[]={size.x,size.y,size.z};uint32_t distance=0;
  for(unsigned axis=0;axis<3;++axis) {
   int32_t delta=p[axis]<-b[axis]?p[axis]+b[axis]:p[axis]>b[axis]?p[axis]-b[axis]:0;
   distance+=(uint32_t)(delta*delta);
  }
  assert(!reject_box(size,point) || distance>128u*128u);
 }
 printf("PASS renderer: %u stable sorts, 16384 clipped glyphs, 200000 culling pairs, 200000 distance-cache checks, 200000 exact box rejections\n",sorts);
}
'''
with tempfile.TemporaryDirectory(prefix='ardugolf-renderer-') as tmp:
    work = Path(tmp)
    (work / 'test.c').write_text(baseline + functions + tests)
    subprocess.run(['cc', '-std=gnu11', '-O1', '-g', '-fsanitize=address,undefined',
                    '-fno-strict-aliasing', '-fno-omit-frame-pointer',
                    str(work / 'test.c'), '-o', str(work / 'test')], check=True)
    subprocess.run([str(work / 'test')], check=True,
                   env={**os.environ, 'ASAN_OPTIONS': 'detect_leaks=0'})
