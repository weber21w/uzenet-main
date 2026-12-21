"""Compare the real bank3 shield branch, including repeated flip contacts."""
import ctypes,random,subprocess,tempfile,unittest
from pathlib import Path
from export_bottle_stalfos import ROOT,source
from test_bottle_spiked import Motion,FIELDS,ADDR
class SpikedFlip(unittest.TestCase):
    def test_2048_original_shield_flips_and_repeated_contacts(self):
        with tempfile.TemporaryDirectory() as folder:
            c=Path(folder)/'flip.c';so=Path(folder)/'flip.so'
            c.write_text('''#include <stdint.h>
typedef uint8_t u8;typedef int8_t s8;typedef int16_t s16;typedef uint16_t u16;
#include "stalfos_ai.h"
#define SPIKED_RANDOM() 0
#define SPIKED_BACKGROUND(e) 0
#include "bottle_spiked_ai.h"
void flip(BottleSpikedMotion *e,u8 d){BottleSpikedFlip(e,d);}
''')
            subprocess.run(['gcc','-shared','-fPIC','-O2','-I',str(ROOT),str(c),'-o',str(so)],check=True)
            lib=ctypes.CDLL(str(so));lib.flip.argtypes=[ctypes.POINTER(Motion),ctypes.c_uint8]
            g=source(0x35)[0]['g'];original=g.step
            def step():
                # Link recoil is a separate effect; the following source
                # instructions still clear the enemy's ignore-hits byte.
                if g.pc==0x6f93:g.pc=g.pop();g.steps+=1
                else:original()
            g.step=step;rng=random.Random(0x6f2a)
            for case in range(2048):
                e=Motion(**{n:rng.randrange(256) for n in FIELDS});e.state=case%4
                index=(0,1,7,15)[case&3];direction=(case//4)%4
                for at,n in zip(ADDR,FIELDS):g.write(at+index,getattr(e,n)&255)
                g.write(0xffeb,44);g.write(0xff9e,direction);g.setpair(0,index)
                g.r[7]=44;g.call(0x6f2a,3);lib.flip(ctypes.byref(e),direction)
                self.assertEqual(tuple(getattr(e,n)&255 for n in FIELDS),tuple(g.read(at+index) for at in ADDR),(case,direction))
if __name__=='__main__':unittest.main(verbosity=2)
