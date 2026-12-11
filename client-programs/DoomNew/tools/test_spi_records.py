#!/usr/bin/env python3
"""Execute the real collision/nav readers with bounded SPI mocks on the host."""
import subprocess
from avr_test_support import ROOT


def function(source, name):
    start = source.index('static ', source.index(name) - 32)
    brace = source.index('{', start)
    depth = 1
    end = brace + 1
    while depth:
        depth += (source[end] == '{') - (source[end] == '}')
        end += 1
    return source[start:end]


PREFIX = r'''
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#define DOOM_EXTERNAL_SUPPORT 1
#define DOOM_SUPPORT_BLOCK_WIDTH 1
#define DOOM_SUPPORT_BLOCK_INDEX_OFS 0
#define DOOM_SUPPORT_BLOCK_DATA_OFS 16
#define DOOM_SUPPORT_NAV_EDGE_OFS 1024
#define DOOM_SUPPORT_NAV_EXCEPTION_OFS 2048
#define DOOM_SUPPORT_FLAG_NATIVE_NAV 1
#define DOOM_MAP_CENTER_X 100
#define DOOM_MAP_CENTER_Y -200
#define DOOM_RUNTIME_PRESCALE 8
static uint8_t ram[4096],doom_support_flags;
static unsigned limit,reads,bursts,geometry_calls;
static int blocker,open_door;
static uint8_t SpiRamReadU8(uint8_t bank,uint16_t a){assert(!bank && a<limit);reads++;return ram[a];}
static uint16_t doom_support_read16(uint16_t a){assert(a+2u<=limit);reads++;return ram[a]|ram[a+1]<<8;}
static void SpiRamReadInto(uint8_t bank,uint16_t a,void*d,uint16_t n){
 assert(!bank && n && n<=8 && a+n<=limit);reads++;bursts++;memcpy(d,ram+a,n);
}
static int doom_door_passable(uint8_t d){assert(d==0);return open_door;}
static void doom_load_seg_vertices(uint16_t s,uint16_t*a,uint16_t*b){*a=s*2;*b=s*2+1;geometry_calls++;}
static void doom_load_vertex_full(uint16_t v,int16_t*x,int16_t*y){*x=(int)(v/2)==blocker?5:100;*y=v&1?20:-20;}
static void doom_bot_line_midpoint(uint16_t a,uint16_t b,int16_t*x,int16_t*y){*x=a;*y=b;}
static int16_t doom_sign10(uint16_t n){n&=1023;return n&512?(int16_t)n-1024:(int16_t)n;}
static void put16(unsigned a,uint16_t v){ram[a]=v;ram[a+1]=v>>8;}
'''
TEST = r'''
int main(void){
 /* Every list length, tail size and possible first blocker. No burst may
  * cross the list boundary, including zero-length lists and early returns. */
 for(unsigned n=0;n<=255;n++)for(int stop=-1;stop<(int)n;stop++){
  memset(ram,0,sizeof(ram));ram[16]=n;limit=17+2*n;
  for(unsigned i=0;i<n;i++)put16(17+2*i,i);
  blocker=stop;open_door=0;reads=bursts=geometry_calls=0;
  int hit=doom_support_trace_cell(0,0,0,0,10,0,0,10,-1,1);
  assert(hit==(stop>=0));unsigned tested=stop<0?n:(unsigned)stop+1;
  assert(geometry_calls==tested && bursts==(tested+3)/4 && reads==2+bursts);
 }
 /* A passable door must skip its edge while preserving the next record. */
 ram[16]=5;limit=27;for(unsigned i=0;i<5;i++)put16(17+2*i,i|0x0800);
 blocker=4;open_door=1;assert(!doom_support_trace_cell(0,0,0,0,10,0,0,10,-1,1));
 open_door=0;assert(doom_support_trace_cell(0,0,0,0,10,0,0,10,-1,1));
 uint8_t nb;int16_t x,y;
 /* Native records preserve signed 16-bit coordinates with one transaction. */
 doom_support_flags=1;limit=1034;ram[1029]=23;put16(1030,0x8000);put16(1032,0x7fff);reads=0;
 doom_nav_load_edge(1,&nb,&x,&y);assert(nb==23 && x==-32768 && y==32767 && reads==1);
 /* Packed segment reference and packed signed-coordinate exception. */
 doom_support_flags=0;limit=1030;ram[1027]=7;put16(1028,12);reads=0;
 doom_nav_load_edge(1,&nb,&x,&y);assert(nb==7 && x==24 && y==25 && reads==1);
 put16(1028,0x0801);limit=2054;
 uint32_t q=1023u|(512UL<<10);ram[2051]=q;ram[2052]=q>>8;ram[2053]=q>>16;reads=0;
 doom_nav_load_edge(1,&nb,&x,&y);assert(nb==7 && x==92 && y==-4296 && reads==2);
 puts("PASS: all 256 collision-list lengths and early exits, doors, native/packed navigation, bounded bursts");
}
'''


def main():
    out = ROOT / 'flash_test/spi/records'
    out.mkdir(parents=True, exist_ok=True)
    source = (ROOT / 'DoomWireframe.c').read_text()
    test = out / 'test.c'
    test.write_text(PREFIX + function(source, 'doom_support_trace_cell') + '\n' +
                    function(source, 'doom_nav_load_edge') + TEST)
    binary = out / 'test'
    subprocess.run(['gcc', '-std=c99', '-O2', '-Wall', '-Wextra', '-Werror',
                    str(test), '-o', str(binary)], check=True)
    subprocess.run([str(binary)], check=True)


if __name__ == '__main__':
    main()
