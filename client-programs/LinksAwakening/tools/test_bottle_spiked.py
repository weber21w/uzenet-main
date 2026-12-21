"""Original four Spiked Beetle states, including byte-wrapped dash alignment."""
import ctypes,random,subprocess,tempfile,unittest
from pathlib import Path
from export_bottle_stalfos import ROOT,source
FIELDS=('x','y','vx','vy','vz','state','timer','dir','variant','collision','hitbox','options','ignore','xf','yf','z','zf')
ADDR=(0xc200,0xc210,0xc240,0xc250,0xc320,0xc290,0xc2e0,0xc380,0xc3b0,0xc2a0,0xc350,0xc430,0xc410,0xc260,0xc270,0xc310,0xc330)
class Motion(ctypes.Structure):_fields_=[(n,ctypes.c_int8 if n in ('vx','vy','vz') else ctypes.c_uint8) for n in FIELDS]
class SpikedAI(unittest.TestCase):
    def test_4096_source_dispatches_all_states_countdowns_and_dash_directions(self):
        with tempfile.TemporaryDirectory() as folder:
            c=Path(folder)/'spiked.c';so=Path(folder)/'spiked.so'
            c.write_text('''#include <stdint.h>
typedef uint8_t u8;typedef int8_t s8;typedef int16_t s16;typedef uint16_t u16;
u8 noise[4],pos,collision;
#include "stalfos_ai.h"
#define SPIKED_RANDOM() noise[pos++]
#define SPIKED_BACKGROUND(e) collision
#include "bottle_spiked_ai.h"
void step(BottleSpikedMotion *e,u8 state,u8 px,u8 py,u8 f){BottleSpikedDispatch(e,state,px,py,f);}
''')
            subprocess.run(['gcc','-shared','-fPIC','-O2','-I',str(ROOT),str(c),'-o',str(so)],check=True);lib=ctypes.CDLL(str(so));lib.step.argtypes=[ctypes.POINTER(Motion)]+[ctypes.c_uint8]*4
            noise=(ctypes.c_uint8*4).in_dll(lib,'noise');pos=ctypes.c_uint8.in_dll(lib,'pos');collision=ctypes.c_uint8.in_dll(lib,'collision')
            g=source(0x35)[0]['g'];original=g.step;gp=[0]
            def step():
                if g.pc==0x280d:g.r[7]=noise[gp[0]];gp[0]+=1;g.pc=g.pop();g.steps+=1
                elif g.pc==0x3b23:g.write(0xc2a0+g.r[1],collision.value);g.pc=g.pop();g.steps+=1
                else:original()
            g.step=step;rng=random.Random(0x7735);states=set();variants=set()
            for case in range(4096):
                index=(0,1,7,15)[case&3];x,y,px,py=[rng.randrange(160) for _ in range(4)];state=case%4;timer=(0,1,23,24,95,96,192,255)[(case//4)%8]
                e=Motion(x=x,y=y,vx=rng.randrange(-30,31),vy=rng.randrange(-30,31),vz=rng.randrange(-30,31),state=(state if case&4 else (case//32)%4),timer=timer,dir=rng.randrange(4),variant=rng.randrange(4),collision=(0,1,2,4,8)[case%5],hitbox=128,options=72,ignore=case&15)
                noise[:]=[rng.randrange(256) for _ in range(4)];pos.value=gp[0]=0;collision.value=(0,1,2,4,8)[(case//7)%5];frame=case&255
                for at,n in zip(ADDR,FIELDS):g.write(at+index,(getattr(e,n)+(8 if n=='x' else 16 if n=='y' else 0))&255)
                for at,v in {0xff98:(px+8)&255,0xff99:(py+16)&255,0xffe7:frame,0xfff0:state}.items():g.write(at,v)
                g.setpair(0,index);g.call((0x7825,0x7860,0x78a5,0x78ec)[state],7);lib.step(ctypes.byref(e),state,px,py,frame)
                expected=[g.read(at+index) for at in ADDR];expected[0]=(expected[0]-8)&255;expected[1]=(expected[1]-16)&255
                self.assertEqual(tuple(getattr(e,n)&255 for n in FIELDS),tuple(expected),(case,state,timer,px,py));self.assertEqual(pos.value,gp[0]);states.add(e.state);variants.add(e.variant)
            self.assertTrue({0,1,2,3}<=states);self.assertEqual(variants,set(range(4)))
if __name__=='__main__':unittest.main(verbosity=2)
