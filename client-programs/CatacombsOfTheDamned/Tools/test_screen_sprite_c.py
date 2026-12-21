"""Differential test of clipped page sprites against the original byte renderer."""
import ctypes as C, random, subprocess, tempfile
from pathlib import Path
root=Path(__file__).resolve().parents[1]
prefix="""#include <stdint.h>
#define DISPLAY_WIDTH 128
#define DISPLAY_HEIGHT 64
#define pgm_read_byte(p) (*(const uint8_t *)(p))
uint8_t *sBuffer;
static void Screen_ApplyMaskedByte(uint8_t *p,uint8_t c,uint8_t m){*p=(*p&~m)|(c&m);}
"""
suffix="""
void draw(uint8_t *s,int16_t x,int16_t y,const uint8_t *b,uint8_t f){sBuffer=s;Screen_DrawSprite(x,y,b,f);}
"""
rng=random.Random(60601)
with tempfile.TemporaryDirectory() as tmp:
    funcs=[]
    for i,body in enumerate(((root/'Tools/reference/screen_sprite.c').read_text(), 'void Screen_DrawSprite('+(root/'Screen.c').read_text().split('void Screen_DrawSprite(',1)[1])):
        path=Path(tmp)/f'{i}.c';lib=path.with_suffix('.so')
        path.write_text(prefix+body+suffix)
        subprocess.run(['gcc','-O2','-shared','-fPIC',str(path),'-o',str(lib)],check=True)
        f=C.CDLL(str(lib)).draw;f.argtypes=[C.c_void_p,C.c_int16,C.c_int16,C.c_void_p,C.c_uint8];funcs.append(f)
    for n in range(50000):
        w=rng.randrange(256);h=rng.randrange(256);frame=rng.randrange(4)
        bitmap=bytes([w,h])+rng.randbytes(w*((h+7)//8)*2*(frame+1))
        bitmap=C.create_string_buffer(bitmap)
        x=rng.randrange(-300,300);y=rng.randrange(-300,300)
        if n<20000:
            x=rng.choice([-w,-w+1,-1,0,127,128,128-w]);y=rng.choice([-h,-8,-7,-1,0,1,7,8,63,64])
        initial=rng.randbytes(1056);bufs=[(C.c_uint8*1056).from_buffer_copy(initial) for _ in funcs]
        for f,b in zip(funcs,bufs):f(C.byref(b,16),x,y,bitmap,frame)
        assert bytes(bufs[0])==bytes(bufs[1]),(n,w,h,x,y,frame)
        assert bytes(bufs[1])[:16]==initial[:16] and bytes(bufs[1])[1040:]==initial[1040:]
    print('PASS: 50000 clipped sprite cases match, including frame selection and buffer guards')
