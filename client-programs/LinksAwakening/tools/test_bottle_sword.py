"""Sword-start direction against the original UseSword helper, including diagonals."""
import ctypes,subprocess,tempfile,unittest
from pathlib import Path
from export_bottle_stalfos import ROOT,source
class SwordFacing(unittest.TestCase):
    def test_original_same_press_turn_and_diagonal_keep(self):
        with tempfile.TemporaryDirectory() as folder:
            c=Path(folder)/'sword.c';so=Path(folder)/'sword.so'
            c.write_text('''#include <stdint.h>
typedef uint8_t u8;typedef uint16_t u16;
#define BTN_RIGHT 128
#define BTN_LEFT 64
#define BTN_UP 16
#define BTN_DOWN 32
#include "bottle_sword_ai.h"
u8 facing(u16 keys,u8 old){return BottleSwordDirection(keys,old);}
''')
            subprocess.run(['gcc','-shared','-fPIC','-O2','-I',str(ROOT),str(c),'-o',str(so)],check=True)
            lib=ctypes.CDLL(str(so));lib.facing.argtypes=[ctypes.c_uint16,ctypes.c_uint8];lib.facing.restype=ctypes.c_uint8
            g=source(0x34)[0]['g']
            for old in range(4):
                for mask in (0,1,2,4,8,5,6,9,10):
                    for buttons in (0,256,512,768,257):
                        keys=(128 if mask&1 else 0)|(64 if mask&2 else 0)|(16 if mask&4 else 0)|(32 if mask&8 else 0)|buttons
                        g.write(0xffcb,mask);g.write(0xff9e,old^3);g.call(0x157c,2)
                        self.assertEqual(lib.facing(keys,old),g.read(0xff9e)^3,(old,mask,buttons))
if __name__=='__main__':unittest.main(verbosity=2)
