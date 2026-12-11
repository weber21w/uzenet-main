#!/usr/bin/env python3
"""Compare the actual AVR white-line routine with reference Bresenham pixels."""
import argparse
import subprocess
from avr_test_support import ROOT, build_host, symbols

AVR = r'''
#include <stdint.h>
#include <string.h>
static struct { uint8_t before[16], pixels[1024], after[16]; } actual;
static uint8_t expected[1024];
uint8_t *sBuffer=actual.pixels;
volatile uint8_t result;
volatile uint16_t checked;
volatile uint8_t failed[4];
extern void DoomDrawClippedWhiteLine(int16_t,int16_t,int16_t,int16_t);
static uint16_t seed=177;
static uint8_t random8(void){seed=(uint16_t)(seed*25173u+13849u);return seed>>8;}
static void line(int16_t x,int16_t y,int16_t x1,int16_t y1){
 int16_t dx=x1-x,dy=y1-y,sx=dx<0?-1:1,sy=dy<0?-1:1;
 if(dx<0)dx=-dx;if(dy>0)dy=-dy;int16_t err=dx+dy;
 for(;;){expected[(y>>3)*128+x]|=(uint8_t)(1u<<(y&7));
  if(x==x1 && y==y1)break;
  int16_t e=2*err;if(e>=dy){err+=dy;x+=sx;}if(e<=dx){err+=dx;y+=sy;}
 }
}
static uint8_t check(uint8_t x,uint8_t y,uint8_t x1,uint8_t y1){
 if(x>x1){uint8_t t=x;x=x1;x1=t;t=y;y=y1;y1=t;}
 memset(&actual,0xa5,sizeof(actual));memset(expected,0xa5,sizeof(expected));
 line(x,y,x1,y1);DoomDrawClippedWhiteLine(x,y,x1,y1);
 uint8_t zero;asm volatile("mov %0,r1":"=r"(zero));
 if(zero || memcmp(actual.pixels,expected,1024))goto bad;
 for(uint8_t i=0;i<16;i++)if(actual.before[i]!=0xa5 || actual.after[i]!=0xa5)goto bad;
 checked++;return 1;
bad:failed[0]=x;failed[1]=y;failed[2]=x1;failed[3]=y1;result=2;return 0;
}
int main(void){
 for(uint8_t y=0;y<64;y++)for(uint8_t x=0;x<128;x++){
  if(!check(x,y,x,y) || !check(x,y,127-x,y) || !check(x,y,x,63-y))goto stop;
 }
 for(uint16_t i=0;i<12000;i++)if(!check(random8()&127,random8()&63,random8()&127,random8()&63))goto stop;
 result=1;
stop:for(;;)asm volatile("nop");
}
'''


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument('--emulator', required=True)
    args = ap.parse_args()
    out = ROOT / 'flash_test/white_line'
    out.mkdir(parents=True, exist_ok=True)
    (out / 'test.c').write_text(AVR)
    subprocess.run(['avr-gcc', '-mmcu=atmega644', '-Os', str(out / 'test.c'), '-x', 'assembler-with-cpp',
                    str(ROOT / 'kernel_overrides/videoMode23/doom_white_line.inc'), '-o', str(out / 'test.elf')], check=True)
    subprocess.run(['avr-objcopy', '-O', 'binary', str(out / 'test.elf'), str(out / 'test.bin')], check=True)
    s = symbols(out / 'test.elf')
    host = build_host(args.emulator, out, r'''
#include "filesys.h"
int main(int argc,char**argv){
 if(argc!=2)return 1;
 cu_state_cpu_t*c=cu_avr_get_state();memset(c->crom,255,sizeof(c->crom));
 FILE*f=fopen(argv[1],"rb");if(!f)return 1;
 size_t used=fread(c->crom,1,sizeof(c->crom),f);fclose(f);if(!used)return 1;
 filesys_setpath(argv[1],NULL,0);cu_avr_autofuse(FALSE);cu_avr_reset();
 for(unsigned i=0;i<10000000;i++){
  cu_avr_run();if(c->sram[RESULT]){
   if(c->sram[RESULT]!=1){fprintf(stderr,"FAIL line %u,%u -> %u,%u\n",c->sram[FAILED],c->sram[FAILED+1],c->sram[FAILED+2],c->sram[FAILED+3]);return 1;}
   printf("PASS: %u actual AVR lines match reference pixels; framebuffer guards and zero register intact\n",c->sram[CHECKED]|c->sram[CHECKED+1]<<8);return 0;
  }
 }fprintf(stderr,"FAIL timeout\n");return 1;
}
'''.replace('RESULT', str(s['result'])).replace('FAILED', str(s['failed'])).replace('CHECKED', str(s['checked'])))
    subprocess.run([str(host), str(out / 'test.bin')], check=True)


if __name__ == '__main__':
    main()
