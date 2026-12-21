"""Compare staged aggressive AI with original state handlers on open floor.

This checks decisions, scheduler countdowns, fractional movement and animation.
Room collision, damage, rendering and native integration are separate work.
"""
import ctypes,subprocess,tempfile,unittest
from pathlib import Path
from export_bottle_stalfos import source,ROOT

FIELDS=('x','y','xf','yf','vx','vy','z','zf','vz','state','timer','variant','private_timer','wander','ledge')
ADDRESSES=(0xc200,0xc210,0xc260,0xc270,0xc240,0xc250,0xc310,0xc330,0xc320,0xc290,0xc2e0,0xc3b0,0xc2f0,0xc2b0,0xc4f0)
class Motion(ctypes.Structure):
    _fields_=[(n,ctypes.c_int8 if n in ('vx','vy','vz') else ctypes.c_uint8) for n in FIELDS]

class AggressiveStates(unittest.TestCase):
    def test_chase_takeoff_apex_hang_landing_and_wait(self):
        with tempfile.TemporaryDirectory() as folder:
            src=Path(folder)/'state.c';so=Path(folder)/'state.so'
            src.write_text('''#include <stdint.h>
typedef uint8_t u8;typedef int8_t s8;typedef uint16_t u16;typedef int16_t s16;
#define STALFOS_BACKGROUND(e) ((void)(e))
#include "stalfos_ai.h"
void step(StalfosMotion *e,u8 x,u8 y,u8 frame,u8 index){
    if(e->timer)--e->timer;
    StalfosAggressiveStep(e,x,y,frame,index);
}
''')
            subprocess.run(['gcc','-shared','-fPIC','-O2','-I',str(ROOT),str(src),'-o',str(so)],check=True)
            lib=ctypes.CDLL(str(so));lib.step.argtypes=[ctypes.POINTER(Motion),*[ctypes.c_uint8]*4]
            count=0;states=set();heights=set()
            for target in ((80,64),(96,80),(64,48),(108,64),(80,92)):
                g=source(0x32)[0]['g'];g.call(0x6cce,1)
                for at in range(0xc200,0xc490,16):g.write(at,0)
                for at,v in {0xc200:80,0xc210:64,0xc280:5,0xc3a0:26,0xc340:18,
                    0xc350:0,0xc430:8,0xfff7:1,0xdb95:11,0xc16b:4,0xc19f:0,
                    0xc1a8:0,0xc14f:0,0xc124:0,0xffea:5,0xffeb:26,0xc123:0,
                    0xffed:0,0xfff5:0,0xc155:0,0xc125:0,0xdbaf:6,0xffe8:6}.items():g.write(at,v)
                e=Motion(x=80,y=64)
                for frame in range(256):
                    px,py=target
                    for at,v in {0xff98:px,0xff99:py,0xffe7:frame&255,0xffee:g.read(0xc200),
                        0xffef:g.read(0xc210),0xffec:(g.read(0xc210)-g.read(0xc310))&255,
                        0xfff0:g.read(0xc290)}.items():g.write(at,v)
                    if g.read(0xc2e0):g.write(0xc2e0,g.read(0xc2e0)-1)
                    g.setpair(0,0)
                    try:g.call((0x4ad9,0x4ae0,0x4b1b,0x4b41)[g.read(0xc290)],6)
                    except Exception as exc:raise AssertionError((target,frame,g.bank,hex(g.pc))) from exc
                    lib.step(ctypes.byref(e),px,py,frame&255,0)
                    expected=tuple(g.read(at) for at in ADDRESSES)
                    actual=tuple(getattr(e,n)&255 for n in FIELDS)
                    self.assertEqual(actual,expected,(target,frame,dict(zip(FIELDS,actual)),dict(zip(FIELDS,expected))))
                    self.assertEqual(g.read(0xc2a0),0,('fixture reached a wall',target,frame))
                    states.add(e.state);heights.add(e.z);count+=1
            self.assertEqual(states,{0,1,2,3});self.assertGreater(max(heights),20)
            self.assertEqual(count,1280)
if __name__=='__main__':unittest.main(verbosity=2)
