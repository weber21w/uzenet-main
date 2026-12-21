"""Source Spiked Beetle movement and flipped landing/bounce phase."""
import ctypes,random,subprocess,tempfile,unittest
from pathlib import Path
from export_bottle_stalfos import ROOT,source
from test_bottle_spiked import Motion,FIELDS,ADDR
class SpikedBody(unittest.TestCase):
    def test_4096_original_motion_gravity_and_landing_bounces(self):
        with tempfile.TemporaryDirectory() as folder:
            c=Path(folder)/'body.c';so=Path(folder)/'body.so'
            c.write_text('''#include <stdint.h>
typedef uint8_t u8;typedef int8_t s8;typedef int16_t s16;typedef uint16_t u16;
#include "stalfos_ai.h"
u8 collision;
#define SPIKED_RANDOM() 0
#define SPIKED_BACKGROUND(e) collision
#include "bottle_spiked_ai.h"
void body(BottleSpikedMotion *e,u8 state){BottleSpikedBodyState(e,state);}
''')
            subprocess.run(['gcc','-shared','-fPIC','-O2','-I',str(ROOT),str(c),'-o',str(so)],check=True);lib=ctypes.CDLL(str(so));lib.body.argtypes=[ctypes.POINTER(Motion),ctypes.c_uint8];collision=ctypes.c_uint8.in_dll(lib,'collision')
            g=source(0x35)[0]['g'];original=g.step
            def step():
                if g.pc==0x3b23:g.write(0xc2a0+g.r[1],collision.value);g.pc=g.pop();g.steps+=1
                elif g.pc==0x7814:g.pc=g.pop();g.steps+=1
                else:original()
            g.step=step;rng=random.Random(0x77c7);bounces=0
            for case in range(4096):
                index=(0,1,7,15)[case&3];state=case%5
                e=Motion(x=rng.randrange(160),y=rng.randrange(128),vx=rng.randrange(-48,49),vy=rng.randrange(-48,49),vz=rng.randrange(-48,49),state=state,z=(0,1,2,8,16,24,255)[case%7],xf=rng.randrange(256),yf=rng.randrange(256),zf=rng.randrange(256),variant=1,hitbox=128,options=72)
                if not case&8:e.state=(case//32)%5
                collision.value=(0,1,2,4,8)[(case//5)%5]
                for at,n in zip(ADDR,FIELDS):g.write(at+index,(getattr(e,n)+(8 if n=='x' else 16 if n=='y' else 0))&255)
                for at,v in {0xfff0:state,0xffee:(e.x+8)&255,0xffef:(e.y+16)&255,0xffec:(e.y+16-e.z)&255}.items():g.write(at,v)
                g.setpair(0,index);g.call(0x77c7,7);lib.body(ctypes.byref(e),state)
                expected=[g.read(at+index) for at in ADDR];expected[0]=(expected[0]-8)&255;expected[1]=(expected[1]-16)&255
                self.assertEqual(tuple(getattr(e,n)&255 for n in FIELDS),tuple(expected),(case,state));bounces+=state==3 and e.z==0
            self.assertGreater(bounces,100)
if __name__=='__main__':unittest.main(verbosity=2)
