"""Execute production native Spark C against original ROM movement/corners."""
import ctypes,subprocess,tempfile,unittest
from pathlib import Path
from spark_oracle import trace,ROOT
class Actor(ctypes.Structure):_fields_=[(n,ctypes.c_uint8) for n in ('x','y','dir','hp','stun','frame')]
class SparkAI(unittest.TestCase):
    def test_source_positions_direction_and_corner_timer_2048_fields(self):
        with tempfile.TemporaryDirectory() as folder:
            src=Path(folder)/'spark.c';so=Path(folder)/'spark.so'
            src.write_text('''#include <stdint.h>
typedef uint8_t u8;typedef int8_t s8;typedef int16_t s16;typedef uint16_t u16;
#define PROGMEM
#define pgm_read_byte(p) (*(const u8*)(p))
typedef struct{u8 x,y,dir,hp,stun,frame;} Actor;
u8 physics[80];
#include "default/combat/dungeons.h"
#include "bottle_ai.h"
void step(Actor *e){BottleSparkMove(e);}
void light(u8 *v,u8 target){BottleLightStep(v,v+1,target);}
''')
            subprocess.run(['gcc','-shared','-fPIC','-O2','-I',str(ROOT),str(src),'-o',str(so)],check=True)
            lib=ctypes.CDLL(str(so));lib.step.argtypes=[ctypes.POINTER(Actor)];p=(ctypes.c_uint8*80).in_dll(lib,'physics')
            base=(ROOT/'default/bottle/11.bin').read_bytes()[11880:11960]
            for closed in (True,False):
                p[:]=base
                if closed:p[39]=p[49]=1
                e=Actor(32,13,128,1,22,0);states=set()
                for i,expected in enumerate(trace(1024,closed)):
                    lib.step(ctypes.byref(e));actual=(e.x,e.y,e.dir,e.frame)
                    self.assertEqual(actual,expected,(closed,i,actual,expected));states.add(e.dir)
                self.assertEqual(states,{0,1,2,3})
            from spark_oracle import source_room
            g=source_room()['g']
            lib.light.argtypes=[ctypes.POINTER(ctypes.c_uint8),ctypes.c_uint8]
            for start,target in ((8,4),(4,0),(0,4),(4,8)):
                native=(ctypes.c_uint8*2)(start,11)
                for at,value in {0xc3cc:start,0xc3cd:target,0xddd6:64 if start>target else 128,0xddd7:11,0xc17f:0,0xc19f:0,0xc11c:0,0xc125:0,0xdbaf:20,0xffe8:20}.items():g.write(at,value)
                levels=[]
                for frame in range(40):
                    g.write(0xffd7,target);g.call(0x4cb2,0x14);lib.light(native,target)
                    self.assertEqual(native[0],g.read(0xc3cc),(start,target,frame,native[0],g.read(0xc3cc)));levels.append(native[0])
                self.assertEqual(levels[-1],target)
                if {start,target}=={0,4}:self.assertIn(2,levels)
if __name__=='__main__':unittest.main(verbosity=2)
