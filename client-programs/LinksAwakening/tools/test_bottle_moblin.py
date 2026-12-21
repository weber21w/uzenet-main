"""Dungeon sword Moblin states against original bank7; contact is separate."""
import ctypes,subprocess,tempfile,unittest
from pathlib import Path
from export_bottle_stalfos import ROOT,source
FIELDS=('x','y','xf','yf','vx','vy','state','timer','private_timer','dir','inertia','variant','collision')
ADDR=(0xc200,0xc210,0xc260,0xc270,0xc240,0xc250,0xc290,0xc2e0,0xc2f0,0xc380,0xc3d0,0xc3b0,0xc2a0)
class Motion(ctypes.Structure):_fields_=[(n,ctypes.c_int8 if n in ('vx','vy') else ctypes.c_uint8) for n in FIELDS]
class MoblinAI(unittest.TestCase):
    def test_all_three_source_states_directions_timers_4096_updates(self):
        with tempfile.TemporaryDirectory() as folder:
            c=Path(folder)/'moblin.c';so=Path(folder)/'moblin.so'
            c.write_text('''#include <stdint.h>
typedef uint8_t u8;typedef int8_t s8;typedef uint16_t u16;typedef int16_t s16;
u8 collision;
#define MOBLIN_BACKGROUND(e) collision
#include "stalfos_ai.h"
#include "bottle_moblin_ai.h"
void step(BottleMoblinMotion *e,u8 px,u8 py,u8 frame,u8 index,u8 alarm){BottleMoblinStep(e,px,py,frame,index,alarm);}
''')
            subprocess.run(['gcc','-shared','-fPIC','-O2','-I',str(ROOT),str(c),'-o',str(so)],check=True)
            lib=ctypes.CDLL(str(so));lib.step.argtypes=[ctypes.POINTER(Motion)]+[ctypes.c_uint8]*5
            collision=ctypes.c_uint8.in_dll(lib,'collision');g=source(0x38)[0]['g'];original=g.step
            def step():
                if g.pc==0x3b23:g.write(0xc2a0+g.r[1],collision.value);g.pc=g.pop();g.steps+=1
                else:original()
            g.step=step;states=set();variants=set()
            for index in (0,1,7,15):
                for at in range(0xc200,0xc490,16):g.write(at+index,0)
                e=Motion(x=32,y=96);g.write(0xc200+index,40);g.write(0xc210+index,112)
                for frame in range(1024):
                    px,py=((150,0),(16,16),(80,64),(32,96))[frame//256]
                    alarm=int(640<=frame<648);collision.value=(0,0,1,2,4,8)[(frame//31)%6]
                    for at,value in {0xff98:(px+8)&255,0xff99:(py+16)&255,0xffe7:frame&255,0xc502:alarm,0xfff7:1,0xc16b:4,0xdbaf:7,0xffe8:7}.items():g.write(at,value)
                    if e.timer:e.timer-=1
                    if e.private_timer:e.private_timer-=1
                    g.write(0xc2e0+index,e.timer);g.write(0xc2f0+index,e.private_timer)
                    g.setpair(0,index);g.call((0x7980,0x79b4,0x79d7)[g.read(0xc290+index)],7)
                    lib.step(ctypes.byref(e),px,py,frame&255,index,alarm)
                    expected=[g.read(at+index) for at in ADDR];expected[0]=(expected[0]-8)&255;expected[1]=(expected[1]-16)&255
                    self.assertEqual(tuple(getattr(e,n)&255 for n in FIELDS),tuple(expected),(index,frame));states.add(e.state);variants.add(e.variant)
            self.assertEqual(states,{0,1,2});self.assertEqual(variants,set(range(8)))
if __name__=='__main__':unittest.main(verbosity=2)
