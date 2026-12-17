#!/usr/bin/env python3
"""Compare the production two-plane blitter with a per-pixel colour oracle."""
from pathlib import Path
import subprocess
root=Path(__file__).resolve().parents[1]
source=(root/'Uzebox/ColourGraphics.cpp').read_text()
source=source[source.index('void clearColour('):]
fixture='''#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <assert.h>
#include <stdio.h>
#define DISPLAYWIDTH 136
#define DISPLAYHEIGHT 80
#define COLOUR_PLANE_SIZE (DISPLAYWIDTH*DISPLAYHEIGHT/8)
#define BUFFER_SIZE (COLOUR_PLANE_SIZE*2)
#define PROGMEM
#define pgm_read_byte(p) (*(p))
void drawBitmap(int16_t,int16_t,const uint8_t*,uint8_t,uint8_t);
static uint8_t guarded[BUFFER_SIZE+32],expected[BUFFER_SIZE],bitmap[72],sprite[360],colourGrass[80],hudTiles[29];
#define sBuffer (guarded+16)
'''+source+'''
static void expected_pixel(int x,int y,unsigned colour){
 uint8_t mask=128u>>(x%8);unsigned at=y*(DISPLAYWIDTH/8)+x/8;
 for(unsigned plane=0;plane<2;plane++){
  uint8_t& byte=expected[at+plane*COLOUR_PLANE_SIZE];
  if(colour&(1u<<plane))byte|=mask;else byte&=~mask;
 }
}
int main(){
 unsigned cases=0;
 for(unsigned i=0;i<sizeof bitmap;i++)bitmap[i]=(i*73)^0xa6;
 const uint8_t widths[]={1,5,8,16,24},heights[]={1,7,8,15,16,24};
 for(int x=-20;x<DISPLAYWIDTH+6;x+=7)for(int y=-20;y<DISPLAYHEIGHT+6;y+=5)
 for(uint8_t w:widths)for(uint8_t h:heights)for(uint8_t colour=0;colour<4;colour++){
  for(unsigned i=0;i<sizeof guarded;i++)guarded[i]=(i*17)^0x5a;
  memcpy(expected,sBuffer,BUFFER_SIZE);
  for(int sy=0;sy<h;sy++)for(int sx=0;sx<w;sx++){
   int dx=x+sx,dy=y+sy;
   if(dx<0||dx>=DISPLAYWIDTH||dy<0||dy>=DISPLAYHEIGHT||!(bitmap[sy*((w+7)/8)+sx/8]&(128u>>(sx%8))))continue;
   expected_pixel(dx,dy,colour);
  }
  if(colour==2)drawBitmap(x,y,bitmap,w,h);
  else drawColourMask(x,y,bitmap,w,h,colour);
  assert(!memcmp(expected,sBuffer,BUFFER_SIZE));
  for(unsigned i=0;i<16;i++){assert(guarded[i]==(uint8_t)((i*17)^0x5a));unsigned tail=i+16+BUFFER_SIZE;assert(guarded[tail]==(uint8_t)((tail*17)^0x5a));}
  memcpy(expected,sBuffer,BUFFER_SIZE);
  for(int sy=0;sy<h;sy++)for(int sx=0;sx<w;sx++){
   int dx=x+sx,dy=y+sy;if(dx>=0&&dx<DISPLAYWIDTH&&dy>=0&&dy<DISPLAYHEIGHT)expected_pixel(dx,dy,colour);
  }
  if(colour==0||colour==2)fillRect(x,y,w,h,colour/2);else fillColourRect(x,y,w,h,colour);
  assert(!memcmp(expected,sBuffer,BUFFER_SIZE));
  memcpy(expected,sBuffer,BUFFER_SIZE);
  for(unsigned i=0;i<72;i++){sprite[i*5]=bitmap[i];for(unsigned k=1;k<5;k++)sprite[i*5+k]=bitmap[i]&(i*(37+k*16));}
  for(unsigned kit=0;kit<3;kit++){
  memcpy(expected,sBuffer,BUFFER_SIZE);
  for(int sy=0;sy<h;sy++)for(int sx=0;sx<w;sx++){
   int dx=x+sx,dy=y+sy;unsigned at=(sy*((w+7)/8)+sx/8)*5,mask=128u>>(sx%8);
   if(dx<0||dx>=DISPLAYWIDTH||dy<0||dy>=DISPLAYHEIGHT||!(sprite[at]&mask))continue;
   expected_pixel(dx,dy,(kit==1?!!(sprite[at+1]&mask):0)+2*!!(sprite[at+2+kit]&mask));
  }
  drawColourSprite(x,y,sprite,w,h,kit);assert(!memcmp(expected,sBuffer,BUFFER_SIZE));cases++;
  }
 }
 // Figures: random runs, both directions, against the same per-pixel oracle.
 unsigned figures=0;
 for(unsigned n=0;n<20000;n++){
  uint8_t art[400],pixels[24][80]={};unsigned at=2,row=rand()%6,rows=1+rand()%16;art[0]=row;art[1]=rows;
  for(unsigned r=0;r<rows;r++){
   if(r&&rand()%4==0){art[at++]=0x40;memcpy(pixels[r],pixels[r-1],80);continue;}
   unsigned x=0;while(rand()%6&&x<60){unsigned len=1+rand()%12,colour=rand()%4;if(!colour&&!len)continue;art[at++]=colour<<6|len;memset(pixels[r]+x,colour,len);x+=len;}
   art[at++]=0;
  }
  int x=rand()%180-20,y=rand()%100-20;unsigned kit=rand()&1,cap=rand()%20;bool mirror=rand()&1;
  for(unsigned i=0;i<sizeof guarded;i++)guarded[i]=(i*17)^0x5a;
  memcpy(expected,sBuffer,BUFFER_SIZE);
  for(unsigned r=0;r<rows;r++)for(int c=0;c<80;c++)if(unsigned v=pixels[r][c]){
   int dx=mirror?x-1-c:x+c,dy=y+row+r;if(dx<0||dx>=DISPLAYWIDTH||dy<0||dy>=DISPLAYHEIGHT)continue;
   expected_pixel(dx,dy,v==1?0:v==2?2:kit?3:row+r<cap?0:((dx-x)&3)?2:0);
  }
  drawFigure(x,y,art,kit,cap,mirror);assert(!memcmp(expected,sBuffer,BUFFER_SIZE));figures++;
  for(unsigned i=0;i<16;i++){assert(guarded[i]==(uint8_t)((i*17)^0x5a));unsigned tail=i+16+BUFFER_SIZE;assert(guarded[tail]==(uint8_t)((tail*17)^0x5a));}
 }
 for(uint8_t colour=0;colour<4;colour++){
  clearColour(colour);
  for(unsigned i=0;i<COLOUR_PLANE_SIZE;i++){assert(sBuffer[i]==((colour&1)?255:0));assert(sBuffer[COLOUR_PLANE_SIZE+i]==((colour&2)?255:0));}
 }
 printf("PASS colour blitter: %u clipped bitmap/rectangle/colour-sprite cases, both planes and SRAM guards; %u run-coded figures\\n",cases,figures);
}
'''
path=root/'build/blitter_test.cpp';path.write_text(fixture)
binary=root/'build/blitter_test'
subprocess.run(['c++','-std=c++11','-O2',str(path),'-o',str(binary)],check=True)
subprocess.run([str(binary)],check=True)
