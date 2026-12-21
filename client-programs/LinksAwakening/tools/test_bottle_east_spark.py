"""Spark patrol in the crystal room, including both switch states and edges."""
import ctypes,subprocess,tempfile,unittest
from pathlib import Path
from export_bottle_stalfos import ROOT,source
from test_bottle_ai import Actor
class EastSpark(unittest.TestCase):
    def test_original_patrol_both_block_states_2048_updates(self):
        with tempfile.TemporaryDirectory() as folder:
            c=Path(folder)/'spark.c';so=Path(folder)/'spark.so'
            c.write_text('''#include <stdint.h>
typedef uint8_t u8;typedef int8_t s8;typedef int16_t s16;typedef uint16_t u16;
#define PROGMEM
#define pgm_read_byte(p) (*(const u8*)(p))
typedef struct{u8 x,y,dir,hp,stun,frame;} Actor;
u8 physics[80];
#include "default/combat/dungeons.h"
#include "bottle_ai.h"
void step(Actor *e){BottleSparkMove(e);}
''')
            subprocess.run(['gcc','-shared','-fPIC','-O2','-I',str(ROOT),str(c),'-o',str(so)],check=True)
            lib=ctypes.CDLL(str(so));lib.step.argtypes=[ctypes.POINTER(Actor)];p=(ctypes.c_uint8*80).in_dll(lib,'physics')
            for state in (0,2):
                a,_=source(0x33,bytes((144,145,156,147)));g=a['g'];g.call(0x6cce,1)
                for at in range(0xc200,0xc490,16):g.write(at,0)
                for at,value in {0xc200:40,0xc210:32,0xc280:5,0xc3a0:22,0xdb95:11,0xc16b:4,
                    0xc19f:0,0xc1a8:0,0xc14f:0,0xc124:0,0xffea:5,0xffeb:22,0xc123:0,0xff98:220,0xff99:220,
                    0xffed:0,0xfff5:0,0xc155:0,0xc125:0,0xd6fb:state}.items():g.write(at,value)
                g.setpair(0,0);g.setpair(1,22);g.call(0x4871,3);g.setpair(0,0);g.call(0x4ece,3)
                p[:]=(ROOT/'default/bottle/13.bin').read_bytes()[11880:11960]
                for cell in range(62,68):p[cell]=0 if state else 4
                e=Actor(32,13,128,1,22,0)
                for frame in range(1024):
                    for at,value in {0xffe7:frame&255,0xffec:g.read(0xc210),0xffee:g.read(0xc200),0xffef:g.read(0xc210),
                        0xfff0:g.read(0xc290),0xffea:5,0xc3c0:0,0xc3c1:0,0xdbaf:6,0xffe8:6}.items():g.write(at,value)
                    if g.read(0xc2e0):g.write(0xc2e0,g.read(0xc2e0)-1)
                    g.setpair(0,0);g.call(0x6635,6);lib.step(ctypes.byref(e))
                    self.assertEqual((e.x,e.y,e.dir,e.frame),((g.read(0xc200)-8)&255,(g.read(0xc210)-16)&255,g.read(0xc2b0),g.read(0xc2e0)),(state,frame))
if __name__=='__main__':unittest.main(verbosity=2)
