"""Staged trap decisions/arithmetic against original handlers.

Both sides receive the same collision callback results; room geometry and the
native four-trap room still need separate integration checks.
"""
import ctypes,subprocess,tempfile,unittest
from pathlib import Path
from export_bottle_stalfos import ROOT,source
FIELDS=('x','y','xf','yf','vx','vy','state','timer','dir','home_x','home_y')
ADDR=(0xc200,0xc210,0xc260,0xc270,0xc240,0xc250,0xc290,0xc2e0,0xc380,0xc2b0,0xc2c0)
class Trap(ctypes.Structure):
    _fields_=[(n,ctypes.c_int8 if n in ('vx','vy') else ctypes.c_uint8) for n in FIELDS]
class TrapStates(unittest.TestCase):
    def test_original_charge_pause_fractional_return_cooldown_and_blocked_start(self):
        with tempfile.TemporaryDirectory() as folder:
            c=Path(folder)/'trap.c';so=Path(folder)/'trap.so'
            c.write_text('''#include <stdint.h>
typedef uint8_t u8;typedef int8_t s8;typedef uint16_t u16;typedef int16_t s16;
#include "stalfos_ai.h"
u8 collision,collision_calls;
#define SPIKE_COLLISION(e) (++collision_calls,collision)
#include "bottle_trap_ai.h"
u8 step(BottleTrapMotion *e,u8 x,u8 y){if(e->timer)--e->timer;collision_calls=0;return BottleTrapStep(e,x,y);}
''')
            subprocess.run(['gcc','-shared','-fPIC','-O2','-I',str(ROOT),str(c),'-o',str(so)],check=True)
            lib=ctypes.CDLL(str(so));lib.step.argtypes=[ctypes.POINTER(Trap),ctypes.c_uint8,ctypes.c_uint8];lib.step.restype=ctypes.c_uint8
            collision=ctypes.c_uint8.in_dll(lib,'collision');calls=ctypes.c_uint8.in_dll(lib,'collision_calls');states=set();dirs=set()
            for target in ((120,64),(40,64),(80,24),(80,104),(120,46),(98,104),(120,47),(-48,64)):
                for contact in (False,True):
                    g=source(0x30)[0]['g']
                    for at in range(0xc200,0xc490,16):g.write(at,0)
                    g.write(0xc200,80);g.write(0xc210,64);g.write(0xc310,0);e=Trap(x=80,y=64)
                    original=g.step;source_calls=0
                    def step():
                        nonlocal source_calls
                        if g.pc==0x3b23:
                            g.write(0xc2a0,collision.value);g.pc=g.pop();g.steps+=1;source_calls+=1
                        else:original()
                    g.step=step
                    for frame in range(360):
                        collision.value=(1<<(frame%4)) if contact and (frame<4 or 20<=frame%100<24) else 0;source_calls=0
                        for at,v in {0xff98:target[0]&255,0xff99:target[1]&255,0xffee:g.read(0xc200),0xffef:g.read(0xc210),0xffec:g.read(0xc210),0xfff2:0,0xfff4:0}.items():g.write(at,v)
                        if g.read(0xc2e0):g.write(0xc2e0,g.read(0xc2e0)-1)
                        g.setpair(0,0);g.call((0x752e,0x753f,0x75a1,0x75c2)[g.read(0xc290)],6)
                        sound=lib.step(ctypes.byref(e),target[0]&255,target[1]&255)
                        self.assertEqual(tuple(getattr(e,n)&255 for n in FIELDS),tuple(g.read(at) for at in ADDR),(target,contact,frame))
                        self.assertEqual(calls.value,source_calls);self.assertEqual(sound,1 if g.read(0xfff4)==10 else 2 if g.read(0xfff2)==7 else 0)
                        states.add(e.state);dirs.add(e.dir)
            self.assertEqual(states,{1,2,3});self.assertEqual(dirs,{0,1,2,3})
if __name__=='__main__':unittest.main(verbosity=2)
