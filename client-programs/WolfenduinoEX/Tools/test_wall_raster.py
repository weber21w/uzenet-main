"""Exhaustive packed-wall pixel regression using the production C rasterizer.

Compare with a simple pixel-at-a-time error-accumulator reference, including
all textures, both orientations/parities, every runtime height and clipping.
"""
from pathlib import Path
import os, subprocess

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / 'build/adpcm'
source = (ROOT / 'Game/Renderer.c').read_text()

def function(name, start=0):
    a = source.index(name+'(', start)
    a = source.rfind('\n', 0, a)+1
    b = source.index('{', a)
    depth = 1
    end = b+1
    while depth:
        depth += (source[end]=='{') - (source[end]=='}')
        end += 1
    return source[a:end]+'\n'

start = source.index('static uint8_t Renderer_wallPattern(')
lut_start = source.index('static const uint8_t Renderer_wallPhysicalColourLut')
lut_end = source.index('};', lut_start)+2
program = r'''
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#define PROGMEM
#define pgm_read_byte(p) (*(const uint8_t *)(p))
#define WOLF3D_MODE23_INVERT_OUTPUT 1
#define WOLF3D_WALL_GRAY_STIPPLE 1
#define WOLF3D_FAST_WALL_COLOUR_LUT 1
#define WOLF3D_SBUFFER_X_OFFSET 0
#define WOLF3D_SBUFFER_Y_OFFSET 0
#define WOLF3D_SBUFFER_WIDTH 128
#define WOLF3D_WALL_VERTICAL_FLAG 128
#define WOLF3D_WALL_TEXTURE_MASK 127
#define DISPLAYWIDTH 128
#define DISPLAYHEIGHT 64
#define HALF_DISPLAYHEIGHT 32
#define TEXTURE_STRIDE 4
#define TEXTURE_SIZE 16
#define FORCE_WALL_STRIP_EDGES 1
#include "Data_Walls.h"
typedef void Renderer;
static uint8_t sBuffer[1024], expected[1024];
static void Renderer_mergePageByte(uint8_t *p, uint8_t mask, uint8_t value) {
    *p = (*p & ~mask) | value;
}
static void put(uint8_t *dst, int x, int y, uint8_t physical) {
    uint8_t mask = 1u << (y&7);
    uint8_t *p = dst+x+(y>>3)*128;
    *p = (*p & ~mask) | (physical ? mask : 0);
}
static void Renderer_writePixelFast(uint8_t x, uint8_t y, uint8_t colour) {
    put(sBuffer,x,y,!colour);
}
'''
program += source[lut_start:lut_end]+'\n'
program += function('Renderer_wallTexPhysicalFast')
program += function('Renderer_wallPattern', start)
program += function('Renderer_drawStrip', start)
program += r'''
static void reference(int x, int w, int u, int texture) {
    if(w <= 0 || x < 0 || x >= 128) return;
    int half=w>>1, bottom=32+half, error=half, texelIndex=0;
    const uint8_t *column=Data_wallTextures+(texture&127)*64+u*4;
    for(int y=32-half; y<bottom; ++y) {
        if(y>=0 && y<64) {
            uint8_t texel=(column[texelIndex/4]>>((texelIndex%4)*2))&3;
            put(expected,x,y,Renderer_wallTexPhysicalFast(x&1,y&1,texel,texture>>7));
        }
        error-=15;
        while(error<0) { ++texelIndex; error+=w; }
    }
    if(bottom>=0 && bottom<64) put(expected,x,bottom,0);
}
int main(void) {
    unsigned cases=0;
    const int xs[]={-1,0,1,126,127,128};
    for(int t=0;t<(int)sizeof(Data_wallTextures)/64;++t)
    for(int side=0;side<2;++side)
    for(int u=0;u<16;++u)
    for(int w=0;w<256;++w)
    for(unsigned xp=0;xp<sizeof(xs)/sizeof(*xs);++xp) {
        for(unsigned i=0;i<1024;++i) sBuffer[i]=expected[i]=(uint8_t)(i*37+cases);
        reference(xs[xp],w,u,t|(side<<7));
        Renderer_drawStrip(NULL,xs[xp],w,u,t|(side<<7));
        if(memcmp(sBuffer,expected,1024)) {
            fprintf(stderr,"Mismatch texture=%d side=%d u=%d w=%d x=%d\n",t,side,u,w,xs[xp]);
            return 1;
        }
        ++cases;
    }
    printf("PASS: %u wall columns, all texture columns/heights/sides, screen edges, untouched pixels\n",cases);
}
'''
c = OUT/'test_wall_raster.c'
c.write_text(program)
cc = os.environ.get('HOST_CC', 'C:/MinGW/bin/gcc.exe' if os.name=='nt' else 'cc')
os.environ['PATH'] = str(Path(cc).parent)+os.pathsep+os.environ['PATH']
exe = OUT / ('test_wall_raster.exe' if os.name=='nt' else 'test_wall_raster')
subprocess.run([cc, '-std=c99', '-O2', '-Wall', '-Wextra', '-I'+str(ROOT/'DataHeaders'), str(c), '-o', str(exe)], check=True)
subprocess.run([str(exe)], check=True)
