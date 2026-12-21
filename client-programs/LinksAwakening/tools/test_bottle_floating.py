"""Floating powder bob and original air pickup rectangle."""
import ctypes,random,subprocess,tempfile,unittest
from pathlib import Path
from export_bottle_stalfos import ROOT,source
class FloatingAI(unittest.TestCase):
    def test_source_bob_and_4096_air_contact_cases(self):
        with tempfile.TemporaryDirectory() as folder:
            c=Path(folder)/'floating.c';so=Path(folder)/'floating.so'
            c.write_text('#include <stdint.h>\ntypedef uint8_t u8;typedef int8_t s8;typedef int16_t s16;\n#include "bottle_floating_ai.h"\nu8 shadow(u8 f,u8 i){return BottleFloatingShadow(f,i);}\nu8 bob(u8 f){return BottleFloatingBob(f);}\nu8 near(u8 a,u8 b,u8 c,u8 d,u8 e,u8 f){return BottleFloatingNear(a,b,c,d,e,f);}\n')
            subprocess.run(['gcc','-shared','-fPIC','-O2','-I',str(ROOT),str(c),'-o',str(so)],check=True);lib=ctypes.CDLL(str(so));lib.near.restype=ctypes.c_uint8;lib.bob.argtypes=[ctypes.c_uint8];lib.bob.restype=ctypes.c_uint8;lib.near.argtypes=[ctypes.c_uint8]*6
            g=source(0x39,bytes([144,145,156,147]))[0]['g'];lib.shadow.argtypes=[ctypes.c_uint8,ctypes.c_uint8];lib.shadow.restype=ctypes.c_uint8
            for index in (0,3,7,15):
                for frame in range(256):
                    for at,v in {0xffe7:frame,0xffea:5,0xfff9:0,0xc3c0:0,0xc3c1:0,0xc310+index:16,0xc340+index:209,0xc470+index:0,0xffee:80,0xffef:80}.items():g.write(at,v)
                    g.setpair(0,index);g.call(0x7995,0x15)
                    self.assertEqual(bool(lib.shadow(frame,index)),bool(g.read(0xc3c0)),(frame,index))
            data=list(g.rom[6*0x4000+0x3afb:6*0x4000+0x3b03])
            for f in range(256):self.assertEqual(lib.bob(f),data[(f>>3)&7])
            rng=random.Random(0x8639);hits=0
            for i in range(4096):
                ex,ey,px,py=(rng.randrange(145),rng.randrange(113),rng.randrange(145),rng.randrange(113));z=rng.randrange(15,18);jump=rng.randrange(17)
                for at,v in {0xffee:ex+8,0xffec:(ey+16-z)&255,0xff98:px+8,0xff99:py+16,0xffa2:jump,0xc11c:0,0xc340:209,0xd580:8,0xd581:7,0xd582:12,0xd583:8}.items():g.write(at,v)
                g.setpair(0,0);g.call(0x6c77,3);expected=bool(g.f&16) and jump>=12
                actual=bool(lib.near(ex,ey,z,px,py,jump));self.assertEqual(actual,expected,(i,ex,ey,z,px,py,jump));hits+=actual
            self.assertGreater(hits,5)
if __name__=='__main__':unittest.main(verbosity=2)
