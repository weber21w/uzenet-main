"""Source comparison for the first Small Key's drop and vertical bounces."""
import ctypes,subprocess,tempfile,unittest
from pathlib import Path
from export_bottle_stalfos import source,ROOT
class KeyDrop(unittest.TestCase):
    def test_event_drop_matches_original_bouncing_physics_256_fields(self):
        with tempfile.TemporaryDirectory() as folder:
            c=Path(folder)/'drop.c';so=Path(folder)/'drop.so'
            c.write_text('''#include <stdint.h>
typedef uint8_t u8;typedef int8_t s8;typedef uint16_t u16;typedef int16_t s16;
#include "stalfos_ai.h"
#include "bottle_key_ai.h"
u8 step(u8 *z,u8 *f,s8 *v){return BottleKeyFall(z,f,v);}
''')
            subprocess.run(['gcc','-shared','-fPIC','-O2','-I',str(ROOT),str(c),'-o',str(so)],check=True)
            lib=ctypes.CDLL(str(so));lib.step.argtypes=[ctypes.POINTER(ctypes.c_uint8),ctypes.POINTER(ctypes.c_uint8),ctypes.POINTER(ctypes.c_int8)]
            g=source(0x32)[0]['g'];g.call(0x6cce,1)
            for at in range(0xc200,0xc490,16):g.write(at,0)
            for at,v in {0xc200:40,0xc210:60,0xc310:112,0xc280:5,0xc3a0:48,0xc340:18,0xc350:0,0xc430:16,
                0xffea:5,0xffeb:48,0xfff9:0,0xffbe:0,0xdbaf:3,0xffe8:3}.items():g.write(at,v)
            z=ctypes.c_uint8(112);f=ctypes.c_uint8();v=ctypes.c_int8();bounces=[];settled=[]
            for frame in range(256):
                for at,value in {0xffee:g.read(0xc200),0xffef:g.read(0xc210),0xffec:(g.read(0xc210)-g.read(0xc310))&255,0xfff4:0}.items():g.write(at,value)
                g.setpair(0,0);g.call(0x60b3,3);bounce=lib.step(ctypes.byref(z),ctypes.byref(f),ctypes.byref(v))
                self.assertEqual((z.value,f.value,v.value&255),(g.read(0xc310),g.read(0xc330),g.read(0xc320)),frame)
                self.assertEqual(bool(bounce),g.read(0xfff4)==0x17,frame)
                if bounce:bounces.append(frame)
                if z.value==0 and v.value==0:settled.append(frame)
            self.assertGreaterEqual(len(bounces),2);self.assertTrue(settled);self.assertGreater(settled[-1],240);self.assertEqual(z.value,0)
if __name__=='__main__':unittest.main(verbosity=2)
