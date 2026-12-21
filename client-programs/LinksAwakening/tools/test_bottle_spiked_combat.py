"""Original shield rectangles and grounded body contact, including Z lift."""
import ctypes,random,subprocess,tempfile,unittest
from pathlib import Path
from export_bottle_stalfos import ROOT,source
from test_bottle_spiked import Motion
class SpikedContact(unittest.TestCase):
    def test_8192_original_shield_and_body_rectangles(self):
        with tempfile.TemporaryDirectory() as folder:
            c=Path(folder)/'contact.c';so=Path(folder)/'contact.so'
            c.write_text('''#include <stdint.h>
typedef uint8_t u8;typedef int8_t s8;typedef int16_t s16;typedef uint16_t u16;
#include "stalfos_ai.h"
#define SPIKED_RANDOM() 0
#define SPIKED_BACKGROUND(e) 0
#include "bottle_spiked_ai.h"
#define MOBLIN_BACKGROUND(e) 0
#include "bottle_moblin_ai.h"
#include "bottle_moblin_combat.h"
#include "bottle_spiked_combat.h"
u8 shield(BottleSpikedMotion *e,u8 px,u8 py,u8 d){return BottleSpikedShield(e,px,py,d);}
u8 touch(BottleSpikedMotion *e,u8 px,u8 py){return BottleSpikedTouch(e,px,py);}
''')
            subprocess.run(['gcc','-shared','-fPIC','-O2','-I',str(ROOT),str(c),'-o',str(so)],check=True)
            lib=ctypes.CDLL(str(so));lib.shield.argtypes=[ctypes.POINTER(Motion)]+[ctypes.c_uint8]*3;lib.touch.argtypes=[ctypes.POINTER(Motion)]+[ctypes.c_uint8]*2
            g=source(0x35)[0]['g'];original=g.step;event=[]
            def step():
                if g.pc in (0x6e9b,0x6cc0):event.append(g.pc);g.pc=g.pop();g.steps+=1
                elif g.pc==0x73e6:g.pc=g.pop();g.steps+=1
                else:original()
            g.step=step;rng=random.Random(0x4b4a);seen=[set(),set()]
            for case in range(8192):
                px,py=rng.randrange(256),rng.randrange(256);direction=case%4;index=(0,1,7,15)[case&3]
                e=Motion(x=(px+rng.randrange(-36,37))&255,y=(py+rng.randrange(-36,37))&255,z=rng.randrange(33))
                for at,v in {0xff98:(px+8)&255,0xff99:(py+16)&255,0xc145:(py+16)&255,0xff9e:direction,0xffee:(e.x+8)&255,0xffec:(e.y+16-e.z)&255,0xc13e:0,0xc1ac:0,0xffb6:0,0xc121:0,0xc410+index:0,0xc420+index:0,0xffa2:0,0xc11c:0}.items():g.write(at,v)
                for q,v in enumerate((8,5,8,5)):g.write(0xd580+index*4+q,v)
                g.call(0x4b4a,0x20);event.clear();g.setpair(0,index);g.call(0x6e2b,3)
                expected=int(bool(event));actual=lib.shield(ctypes.byref(e),px,py,direction);self.assertEqual(actual,expected,('shield',case,px,py,e.x,e.y,e.z,direction));seen[0].add(actual)
                event.clear();g.setpair(0,index);g.call(0x6c72,3);expected=int(bool(event));actual=lib.touch(ctypes.byref(e),px,py)
                self.assertEqual(actual,expected,('touch',case,px,py,e.x,e.y,e.z));seen[1].add(actual)
            self.assertEqual(seen,[{0,1},{0,1}])
if __name__=='__main__':unittest.main(verbosity=2)
