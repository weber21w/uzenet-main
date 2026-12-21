"""Differential test of the actual old/new C sprite routines; run with Linux gcc."""
import ctypes as C
import random, re, subprocess, tempfile
from pathlib import Path
root = Path(__file__).resolve().parents[1]
lut = re.search(r'scaleLUT\[\].*?\{(.*?)\};', (root/'LUT.h').read_text(), re.S)[1]
prefix = '''#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#define DISPLAY_WIDTH 128
#define DISPLAY_HEIGHT 64
#define pgm_read_byte(p) (*(const uint8_t *)(p))
#define pgm_read_word(p) (*(const uint16_t *)(p))
uint8_t *screen, Renderer_wBuffer[128];
uint8_t *Screen_GetBuffer(void){return screen;}
const uint8_t scaleDrawWriteMasks[]={1,2,4,8,16,32,64,128};
const uint16_t scaleDrawReadMasks[]={1,2,4,8,16,32,64,128,256,512,1024,2048,4096,8192,16384,32768};
const uint8_t scaleLUT[]={'''+lut+'};\n'
suffix = '''
void render(uint8_t *s, uint8_t *depth, uint16_t *data, int x,int y,int half,int dist,int invert){
screen=s; memcpy(Renderer_wBuffer,depth,128);
DrawScaledOutline(data,x,y,half,dist,half>32?2:half>16?1:0,invert);
}
'''
rng=random.Random(83453)
with tempfile.TemporaryDirectory() as tmp:
    funcs=[]
    for i,path in enumerate(('Tools/reference/sprite_outline.c','SpriteOutline.inc')):
        source=Path(tmp)/f'{i}.c'; lib=Path(tmp)/f'{i}.so'
        source.write_text(prefix+(root/path).read_text()+suffix)
        subprocess.run(['gcc','-O2','-shared','-fPIC',str(source),'-o',str(lib)],check=True)
        f=C.CDLL(str(lib)).render
        f.argtypes=[C.c_void_p]*3+[C.c_int]*5
        funcs.append(f)
    for n in range(30000):
        half=rng.randrange(3,65); size=2*half
        x=rng.randrange(max(-127,1-size),128); y=rng.randrange(max(-127,1-size),64)
        depths=[rng.choice((0,80,255)) for _ in range(128)] if n%3 else [0]*128
        depth=(C.c_uint8*128)(*depths)
        data=(C.c_uint16*32)(*[rng.randrange(65536) if n%4 else rng.choice((0,65535)) for _ in range(32)])
        if n%3==1:
            for col in range(16):
                if rng.randrange(2): data[col*2]=0
        initial=rng.randbytes(1056)
        buffers=[(C.c_uint8*1056).from_buffer_copy(initial) for _ in funcs]
        invert=rng.randrange(2)
        for f,buf in zip(funcs,buffers): f(C.byref(buf,16),depth,data,x,y,half,100,invert)
        assert bytes(buffers[0])==bytes(buffers[1]),(n,x,y,half,invert)
        for buf in buffers:
            assert bytes(buf)[:16]==initial[:16] and bytes(buf)[1040:]==initial[1040:]
    print('PASS: 30000 actual-C comparisons, including clipping, inversion, occlusion and buffer guards')

