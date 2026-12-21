"""Source Feather's original fixed-point33-field flight, staged for integration."""
import ctypes,subprocess,tempfile,unittest
from pathlib import Path
from export_bottle_stalfos import ROOT,source
class FeatherAI(unittest.TestCase):
    def test_original_takeoff_and_all_33_gravity_samples(self):
        with tempfile.TemporaryDirectory() as folder:
            c=Path(folder)/'feather.c';so=Path(folder)/'feather.so'
            c.write_text('#include <stdint.h>\ntypedef uint8_t u8;typedef uint16_t u16;\n#include "bottle_feather_ai.h"\nu8 height(u8 t){return BottleFeatherHeight(t);}\n')
            subprocess.run(['gcc','-shared','-fPIC','-O2','-I',str(ROOT),str(c),'-o',str(so)],check=True);lib=ctypes.CDLL(str(so));lib.height.argtypes=[ctypes.c_uint8];lib.height.restype=ctypes.c_uint8
            g=source(0x39,bytes([144,145,156,147]))[0]['g']
            for at in (0xc130,0xc146,0xffa2,0xc149,0xfff9,0xc14a):g.write(at,0)
            g.call(0x14cb);self.assertEqual(g.read(0xffa3),32);self.assertEqual(g.read(0xc146),1)
            heights=[]
            for remaining in range(32,-1,-1):
                g.call(0x21e1);g.write(0xffa3,(g.read(0xffa3)-2)&255)
                actual=lib.height(remaining);self.assertEqual(actual,g.read(0xffa2),remaining);heights.append(actual)
            self.assertEqual(max(heights),17);self.assertEqual(heights[-1],0);self.assertEqual(len(heights),33)
            self.assertTrue(any(v>=12 for v in heights))
if __name__=='__main__':unittest.main(verbosity=2)
