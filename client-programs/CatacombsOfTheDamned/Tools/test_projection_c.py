"""Compile the actual projection helper and exhaust every signed 16-bit depth."""
import ctypes, subprocess, tempfile
from pathlib import Path
root=Path(__file__).resolve().parents[1]
source=(root/'Draw.c').read_text()
body=source.split('static uint16_t Renderer_GetProjectionScale(',1)[1].split('static void Renderer_ProjectToScreen',1)[0]
prefix='''#include <stdint.h>
#define PROGMEM
#define CLIP_PLANE 32
#define NEAR_PLANE 65
#define pgm_read_byte(p) (*(const uint8_t *)(p))
#define pgm_read_word(p) (*(const uint16_t *)(p))
'''
with tempfile.TemporaryDirectory() as tmp:
    for mode in ('ProjectionScaleLUT.inc','ProjectionScaleLUTEx.inc',None):
        path=Path(tmp)/'test.c'; lib=Path(tmp)/(str(mode)+'.so')
        tables=(root/'Generated'/mode).read_text() if mode else ''
        path.write_text(prefix+f'#define WITH_FAST_PROJECTION_LUT {int(mode is not None)}\n'+tables+'\nuint16_t project('+body)
        subprocess.run(['gcc','-O2','-shared','-fPIC',str(path),'-o',str(lib)],check=True)
        f=ctypes.CDLL(str(lib)).project
        f.argtypes=[ctypes.c_int16]; f.restype=ctypes.c_uint16
        for depth in range(-32768,32768):
            z=max(32,depth)
            assert f(depth)==(65*256+z//2)//z,(mode,depth,f(depth))
        print(mode or 'No LUT',': all 65536 depths match original rounded division')
