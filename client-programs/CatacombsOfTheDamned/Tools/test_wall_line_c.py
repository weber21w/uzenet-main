"""Actual-C differential wall-line raster test (Linux gcc)."""
import ctypes as C, random, subprocess, tempfile
from pathlib import Path
root=Path(__file__).resolve().parents[1]
source=(root/'Draw.c').read_text().split('static void Renderer_DrawWallLine(',1)[1].split('#endif',1)[0]
prefix='''#include <stdint.h>
#define DISPLAY_HEIGHT 64
#define HORIZON 32
uint8_t *screen; int8_t *horizons;
#define RENDERER_HORIZON_AT(x) horizons[x]
void Screen_PutPixelYClipped(uint8_t x,int16_t y,uint8_t col){
 if((uint16_t)y>=64)return;
 uint8_t *p=screen+(y/8)*128+x, mask=1<<(y&7);
 if(col)*p|=mask;else *p&=~mask;
}
void Screen_DrawVLine(uint8_t x,int8_t a,int8_t b,uint8_t pattern){
 for(int y=a;y<=b;y++)Screen_PutPixelYClipped(x,y,pattern);
}
'''
suffix='''
void render(uint8_t *s,int8_t *h,int x1,int y1,int x2,int y2,int l,int r,int col){
 screen=s;horizons=h;Renderer_DrawWallLine(x1,y1,x2,y2,l,r,col);
}
'''
rng=random.Random(99221)
with tempfile.TemporaryDirectory() as tmp:
    funcs=[]
    for i,body in enumerate(((root/'Tools/reference/wall_line.c').read_text(),'static void Renderer_DrawWallLine('+source)):
        path=Path(tmp)/f'{i}.c';lib=path.with_suffix('.so')
        path.write_text(prefix+body+suffix)
        subprocess.run(['gcc','-O2','-shared','-fPIC',str(path),'-o',str(lib)],check=True)
        f=C.CDLL(str(lib)).render;f.argtypes=[C.c_void_p]*2+[C.c_int]*7;funcs.append(f)
    for n in range(50000 + 192*192):
        x1=rng.randrange(-32,128);x2=rng.randrange(max(x1,0),128)
        y1=rng.randrange(-64,128);y2=rng.randrange(-64,128)
        left=rng.randrange(x2+1);right=rng.randrange(left,128)
        if n>=50000:
            # Exhaust signed/clipped endpoint pairs for the vertical fast path.
            pair=n-50000
            x1=x2=64;y1=pair//192-64;y2=pair%192-64;left=0;right=127
        h=(C.c_int8*128)(*[rng.randrange(16,49) for _ in range(128)])
        initial=rng.randbytes(1056);bufs=[(C.c_uint8*1056).from_buffer_copy(initial) for _ in funcs]
        col=rng.randrange(2)
        for f,b in zip(funcs,bufs):f(C.byref(b,16),h,x1,y1,x2,y2,left,right,col)
        assert bytes(bufs[0])==bytes(bufs[1]),(n,x1,y1,x2,y2,left,right,col)
        assert bytes(bufs[1])[:16]==initial[:16] and bytes(bufs[1])[1040:]==initial[1040:]
    print('PASS: 50000 randomized and 36864 exhaustive vertical lines match, including clipping, tilt and buffer guards')
