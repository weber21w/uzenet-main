#!/usr/bin/env python3
"""Compare 8192 randomized AVR raster segments with the original C fallback."""
from pathlib import Path
import argparse, hashlib, json, os, socket, subprocess, sys, time
ROOT=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser(description=__doc__)
p.add_argument('--emulator-root',required=True,type=Path)
p.add_argument('--work',required=True,type=Path)
a=p.parse_args();a.work.mkdir(parents=True,exist_ok=False)
sys.path.insert(0,str(a.emulator_root/'tools'))
from cuzebox_api import CUzeBoxApi
PREFIX=r'''
#include <stdint.h>
#include <string.h>
#include <avr/pgmspace.h>
#include "data/ArduGolfRaster.h"
#define FORCEINLINE __attribute__((always_inline)) inline
#define tmax(a,b) ((a)>(b)?(a):(b))
#define tmin(a,b) ((a)<(b)?(a):(b))
#define tabs(a) ((a)<0?-(a):(a))
#define tswap(a,b) do { __typeof__(a) t=(a);(a)=(b);(b)=t; } while(0)
#define FBW 128
#define FBH 64
#define FB_FRAC_COEF 8
#define FB_FRAC_MASK 7
static int16_t div_frac_s(int16_t a) { return a>>3; }
static const uint8_t YMASK0[8] PROGMEM={255,254,252,248,240,224,192,128};
static const uint8_t YMASK1[8] PROGMEM={1,3,7,15,31,63,127,255};
uint8_t guard0[16],sBuffer[1024],guard1[16],reference[1024];
static uint8_t *buf=reference;
volatile uint16_t testcase,mismatch;
volatile uint8_t result;
static uint16_t seed=0x1234;
static uint16_t rnd(void) { seed^=seed<<7; seed^=seed>>9; seed^=seed<<8; return seed; }
__attribute__((noinline,used)) void test_done(void) { for(;;) asm volatile("nop"); }
'''
TESTS=r'''
int main(void) {
 memset(guard0,0xa5,16);memset(guard1,0xa5,16);
 for(testcase=0;testcase<8192;++testcase) {
  int16_t ax=rnd()&1023, bx=ax+1+rnd()%(1024-ax);
  int16_t ay0=(rnd()&2047)-1024, ay1=ay0+(rnd()&1023);
  int16_t by0=(rnd()&2047)-1024, by1=by0+(rnd()&1023);
  switch(testcase&3) {
   case 0: by0=ay0;by1=ay1;break;
   case 1: by0=ay0;if(by1<by0)by1=by0;break;
   case 2: by1=ay1;if(by0>by1)by0=by1;break;
  }
  if(rnd()&1) { tswap(ay0,ay1);tswap(by0,by1); }
  uint16_t pat=rnd();
  for(uint16_t i=0;i<1024;++i) sBuffer[i]=reference[i]=(uint8_t)(i+testcase*17);
  draw_tri_segment(ax,ay0,ay1,bx,by0,by1,pat);
  reference_segment(ax,ay0,ay1,bx,by0,by1,pat);
  for(mismatch=0;mismatch<1024;++mismatch) if(sBuffer[mismatch]!=reference[mismatch]) { result=1;test_done(); }
  for(uint8_t i=0;i<16;++i) if(guard0[i]!=0xa5 || guard1[i]!=0xa5) { result=2;test_done(); }
 }
 result=0xa5;test_done();
}
'''

source=(ROOT/'ArduGolf.c').read_text()
core=source[source.index('static FORCEINLINE void draw_masked_byte('):source.index('static FORCEINLINE void draw_vline(')]
segment=source[source.index('static void draw_tri_segment('):source.index('static void draw_circle_bresenham_segment_filled(')]
start=segment.index('#ifdef __AVR__');middle=segment.index('#else',start);end=segment.index('#endif',middle)
reference=(segment[:start]+segment[middle+5:end]+segment[end+6:]).replace('draw_tri_segment(', 'reference_segment(')
(a.work/'test.c').write_text(PREFIX+core+reference+segment+TESTS)
elf=a.work/'test.elf';rom=a.work/'test.hex'
subprocess.run(['avr-gcc','-mmcu=atmega644','-Os','-std=gnu11','-fsigned-char','-fno-toplevel-reorder','-fno-strict-aliasing','-I'+str(ROOT),str(a.work/'test.c'),str(ROOT/'data/ArduGolfRaster.S'),'-o',str(elf)],check=True)
subprocess.run(['avr-objcopy','-O','ihex',str(elf),str(rom)],check=True)
symbols={row.split()[-1]:int(row.split()[0],16) for row in subprocess.check_output(['avr-nm',str(elf)],text=True).splitlines() if len(row.split())==3}
cfg=a.work/'config.cfg';cfg.write_text('ResidentBootloader=0\nSerialRoute=0\n')
with socket.socket() as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
log=(a.work/'emulator.log').open('w')
process=subprocess.Popen([str(a.emulator_root/'cuzebox'),'--headless','--paused','--unthrottled','--config',str(cfg.resolve()),'--api-port',str(port),str(rom.resolve())],cwd=a.work,stdout=log,stderr=log,env={**os.environ,'SDL_AUDIODRIVER':'dummy','SDL_VIDEODRIVER':'dummy'})
api=CUzeBoxApi(port=port)
try:
    api.wait_ready(20)
    def cmd(s):
        r=api.command(s);assert r.get('ok'),(s,r);return r
    cmd('BREAK SET '+str(symbols['test_done']//2));cmd('RESUME')
    deadline=time.monotonic()+90
    while not cmd('GET_STATE')['paused']:
        assert time.monotonic()<deadline,'AVR raster test timeout'
        time.sleep(.02)
    values={name:cmd(f'READ_MEM SRAM {symbols[name]-0x800000} {n}')['values'] for name,n in [('testcase',2),('mismatch',2),('result',1)]}
    assert values['result']==[165],values
    result={'passed':True,'cases':8192,'random_flat_edges':True,'buffer_guards':True,'assembly_sha256':hashlib.sha256((ROOT/'data/ArduGolfRaster.S').read_bytes()).hexdigest()}
    (a.work/'results.json').write_text(json.dumps(result,indent=2)+'\n')
    print('PASS 8192 AVR raster cases, including flat edges and buffer guards')
finally:
    api.close();process.terminate();process.wait(10);log.close()
