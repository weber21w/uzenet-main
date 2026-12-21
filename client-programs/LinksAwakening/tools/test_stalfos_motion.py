"""Check staged motion primitives by executing the original GB arithmetic."""
import ctypes,random,subprocess,tempfile,unittest
from pathlib import Path
from export_bottle_stalfos import source,ROOT
class StalfosMotion(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.tmp=tempfile.TemporaryDirectory();p=Path(cls.tmp.name);c=p/'motion.c';so=p/'motion.so'
        c.write_text('''#include <stdint.h>
typedef uint8_t u8;typedef int8_t s8;typedef uint16_t u16;typedef int16_t s16;
#include "stalfos_ai.h"
void vector(s8 x,s8 y,u8 speed,s8 *vx,s8 *vy){StalfosVector(x,y,speed,vx,vy);}
void coordinate(u8 *position,u8 *fraction,s8 speed){StalfosCoordinate(position,fraction,speed);}
''')
        subprocess.run(['gcc','-shared','-fPIC','-O2','-I',str(ROOT),str(c),'-o',str(so)],check=True)
        cls.lib=ctypes.CDLL(str(so));cls.lib.vector.argtypes=[ctypes.c_int8,ctypes.c_int8,ctypes.c_uint8,ctypes.POINTER(ctypes.c_int8),ctypes.POINTER(ctypes.c_int8)];cls.lib.coordinate.argtypes=[ctypes.POINTER(ctypes.c_uint8),ctypes.POINTER(ctypes.c_uint8),ctypes.c_int8]
        cls.g=source(0x32)[0]['g']
    @classmethod
    def tearDownClass(cls):cls.tmp.cleanup()
    def test_original_target_vectors_boundaries_overlap_and_signed_wrap(self):
        values=(-128,-127,-96,-64,-36,-28,-1,0,1,28,36,64,96,127)
        cases=[(x,y,speed) for x in values for y in values for speed in (0,8,16,18)]
        rng=random.Random(320126);cases.extend((rng.randrange(-128,128),rng.randrange(-128,128),rng.choice((8,16,18))) for _ in range(512))
        for x,y,speed in cases:
            g=self.g;g.write(0xc200,100);g.write(0xc210,100);g.write(0xc310,0);g.write(0xff98,(100+x)&255);g.write(0xff99,(100+y)&255);g.setpair(0,0);g.r[7]=speed;g.call(0x7e45,3)
            vx=ctypes.c_int8();vy=ctypes.c_int8();self.lib.vector(x,y,speed,ctypes.byref(vx),ctypes.byref(vy))
            self.assertEqual((vx.value&255,vy.value&255),(g.read(0xffd8),g.read(0xffd7)),(x,y,speed))
    def test_original_xy_and_z_fractional_steps_for_all_signed_speeds(self):
        for function,pos_at,frac_at,speed_at in ((0x654e,0xc200,0xc260,0xc240),(0x657a,0xc310,0xc330,0xc320)):
            for speed in range(-128,128):
                for frac in range(0,256,16):
                    g=self.g;g.write(pos_at,100);g.write(frac_at,frac);g.write(speed_at,speed&255);g.setpair(0,0);g.call(function,6)
                    p=ctypes.c_uint8(100);f=ctypes.c_uint8(frac);self.lib.coordinate(ctypes.byref(p),ctypes.byref(f),speed)
                    self.assertEqual((p.value,f.value),(g.read(pos_at),g.read(frac_at)),(function,speed,frac))
if __name__=='__main__':unittest.main(verbosity=2)
