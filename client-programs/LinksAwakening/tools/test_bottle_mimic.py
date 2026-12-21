"""Masked Mimic motion against original 19:47F0; no combat/room claim."""
import ctypes,random,subprocess,tempfile,unittest
from pathlib import Path
from export_bottle_stalfos import ROOT,source
FIELDS=('x','y','xf','yf','vx','vy','dir','inertia','variant')
ADDR=(0xc200,0xc210,0xc260,0xc270,0xc240,0xc250,0xc380,0xc3d0,0xc3b0)
class Mimic(ctypes.Structure):
    _fields_=[(n,ctypes.c_int8 if n in ('vx','vy') else ctypes.c_uint8) for n in FIELDS]
class MimicAI(unittest.TestCase):
    def test_original_controls_fraction_direction_and_all_eight_animation_poses(self):
        with tempfile.TemporaryDirectory() as folder:
            c=Path(folder)/'mimic.c';so=Path(folder)/'mimic.so'
            c.write_text('''#include <stdint.h>
typedef uint8_t u8;typedef int8_t s8;typedef uint16_t u16;typedef int16_t s16;
#include "stalfos_ai.h"
#define MIMIC_BACKGROUND(e) ((void)0)
#include "bottle_mimic_ai.h"
void step(BottleMimicMotion *e,u8 held,u8 dir){BottleMimicStep(e,held,dir);}
u8 vulnerable(BottleMimicMotion *e,u8 px,u8 py){return BottleMimicVulnerable(e,px,py);}
''')
            subprocess.run(['gcc','-shared','-fPIC','-O2','-I',str(ROOT),str(c),'-o',str(so)],check=True)
            lib=ctypes.CDLL(str(so));lib.step.argtypes=[ctypes.POINTER(Mimic),ctypes.c_uint8,ctypes.c_uint8]
            g=source(0x34)[0]['g'];original=g.step
            def step():
                if g.pc==0x3b23:g.pc=g.pop();g.steps+=1
                else:original()
            g.step=step
            seen=set()
            for index in (0,1,7,15):
                for at in range(0xc200,0xc490,16):g.write(at+index,0)
                e=Mimic(x=80,y=48);g.write(0xc200+index,88);g.write(0xc210+index,64)
                for frame in range(1024):
                    held=(0,1,2,4,8,5,6,9,10)[(frame//23)%9];direction=(frame//17)&3
                    g.write(0xffcb,held);g.write(0xff9e,direction);g.write(0xdbaf,25);g.write(0xffe8,25)
                    g.setpair(0,index);g.call(0x47f0,25);lib.step(ctypes.byref(e),held,direction)
                    expected=[g.read(at+index) for at in ADDR];expected[0]=(expected[0]-8)&255;expected[1]=(expected[1]-16)&255
                    self.assertEqual(tuple(getattr(e,n)&255 for n in FIELDS),tuple(expected),(index,frame,held));seen.add(e.variant)
            self.assertEqual(seen,set(range(8)))
            lib.vulnerable.argtypes=[ctypes.POINTER(Mimic),ctypes.c_uint8,ctypes.c_uint8]
            rng=random.Random(14334)
            cases=[(x,y,x+dx,y+dy,d) for x,y in ((16,16),(80,48),(128,96)) for dx,dy in ((0,0),(1,1),(-1,-1),(16,0),(-16,0),(0,16),(0,-16)) for d in range(4)]
            cases.extend((rng.randrange(256),rng.randrange(256),rng.randrange(256),rng.randrange(256),rng.randrange(4)) for _ in range(4096))
            for x,y,px,py,direction in cases:
                e=Mimic(x=x,y=y,dir=direction)
                for at,value in {0xc200:(x+8)&255,0xc210:(y+16)&255,0xff98:(px+8)&255,0xff99:(py+16)&255}.items():g.write(at,value)
                g.setpair(0,0);g.call(0x7e3a,25)
                self.assertEqual(bool(lib.vulnerable(ctypes.byref(e),px&255,py&255)),(direction^1)==g.r[3],(x,y,px,py,direction))

if __name__=='__main__':unittest.main(verbosity=2)
