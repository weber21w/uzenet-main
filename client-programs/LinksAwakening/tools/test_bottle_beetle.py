"""Hardhat Beetle steering against its original bank-six movement handler.

This isolates movement from background geometry and damage/recoil. Both sides
receive the same explicit collision mask, so it does not certify room physics.
"""
import ctypes,subprocess,tempfile,unittest
from pathlib import Path
from export_bottle_stalfos import ROOT,source
FIELDS=('x','y','xf','yf','vx','vy','variant')
ADDR=(0xc200,0xc210,0xc260,0xc270,0xc240,0xc250,0xc3b0)
class Beetle(ctypes.Structure):
    _fields_=[(n,ctypes.c_int8 if n in ('vx','vy') else ctypes.c_uint8) for n in FIELDS]
class BeetleAI(unittest.TestCase):
    def test_original_steering_movement_animation_and_collision_masks(self):
        with tempfile.TemporaryDirectory() as folder:
            c=Path(folder)/'beetle.c';so=Path(folder)/'beetle.so'
            c.write_text('''#include <stdint.h>
typedef uint8_t u8;typedef int8_t s8;typedef uint16_t u16;typedef int16_t s16;
#include "stalfos_ai.h"
u8 collision,random_value,random_calls;
#define BEETLE_BACKGROUND(e) collision
#define BEETLE_RANDOM() (++random_calls,random_value)
#include "bottle_beetle_ai.h"
void step(BottleBeetleMotion *e,u8 x,u8 y,u8 frame,u8 index){random_calls=0;BottleBeetleStep(e,x,y,frame,index);}
s8 steer(s8 current,s8 target){return BottleBeetleSteer(current,target);}
''')
            subprocess.run(['gcc','-shared','-fPIC','-O2','-I',str(ROOT),str(c),'-o',str(so)],check=True)
            lib=ctypes.CDLL(str(so));lib.step.argtypes=[ctypes.POINTER(Beetle)]+[ctypes.c_uint8]*4
            lib.steer.argtypes=[ctypes.c_int8,ctypes.c_int8];lib.steer.restype=ctypes.c_int8
            collision=ctypes.c_uint8.in_dll(lib,'collision');random_value=ctypes.c_uint8.in_dll(lib,'random_value');calls=ctypes.c_uint8.in_dll(lib,'random_calls')
            g=source(0x2e)[0]['g'];original=g.step;randoms=[]
            def step():
                if g.pc==0x3b23:
                    g.write(0xc2a0+g.r[1],collision.value);g.pc=g.pop();g.steps+=1
                else:
                    original()
                    if g.pc==0x4f6e:randoms.append(g.r[7])
            g.step=step
            for index in (0,1,7,15):
                for at in range(0xc200,0xc490,16):g.write(at+index,0)
                e=Beetle(x=80,y=16)
                g.write(0xc200+index,e.x+8);g.write(0xc210+index,e.y+16)
                for frame in range(1024):
                    px,py=((80,80),(24,24),(128,96),(80,16))[frame//256]
                    collision.value=(0,1,2,4,8,3,12,15)[(frame//23)%8]
                    for at,v in {0xff98:px+8,0xff99:py+16,0xffee:g.read(0xc200+index),0xffef:g.read(0xc210+index),0xffec:g.read(0xc210+index),0xffe7:frame&255,0xdbaf:6,0xffe8:6}.items():g.write(at,v)
                    randoms.clear();g.setpair(0,index);g.call(0x4f54,6)
                    self.assertLessEqual(len(randoms),1);random_value.value=randoms[0] if randoms else 0
                    lib.step(ctypes.byref(e),px,py,frame&255,index)
                    expected=[g.read(at+index) for at in ADDR];expected[0]=(expected[0]-8)&255;expected[1]=(expected[1]-16)&255
                    self.assertEqual(tuple(getattr(e,n)&255 for n in FIELDS),tuple(expected),(index,frame))
                    self.assertEqual(calls.value,len(randoms))
            # The original uses the sign of an eight-bit subtraction even at
            # extreme recoil speeds. Verify every pair against that routine.
            for current in range(256):
                for target in range(256):
                    g.write(0xc240,current);g.r[7]=target;g.setpair(0,0);g.setpair(2,0xc240);g.call(0x4fa3,6)
                    self.assertEqual(lib.steer(current,target)&255,g.read(0xc240),(current,target))
if __name__=='__main__':unittest.main(verbosity=2)
