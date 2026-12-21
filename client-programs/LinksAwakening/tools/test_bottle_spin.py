"""Source charge/release and complete spin countdown; rendering is separate."""
import ctypes,subprocess,tempfile,unittest
from pathlib import Path
from export_bottle_stalfos import ROOT,source
class SpinClock(unittest.TestCase):
    def test_original_charge_release_cooldown_and_npc_cancel(self):
        with tempfile.TemporaryDirectory() as folder:
            c=Path(folder)/'spin.c';so=Path(folder)/'spin.so'
            c.write_text('''#include <stdint.h>
typedef uint8_t u8;
#include "bottle_spin_ai.h"
u8 charge(u8 *n,u8 holding,u8 npc,u8 cooldown){return BottleChargeStep(n,holding,npc,cooldown);}
u8 spin(u8 *n,u8 frame){return BottleSpinStep(n,frame);}
''')
            subprocess.run(['gcc','-shared','-fPIC','-O2','-I',str(ROOT),str(c),'-o',str(so)],check=True)
            lib=ctypes.CDLL(str(so));lib.charge.argtypes=[ctypes.POINTER(ctypes.c_uint8)]+[ctypes.c_uint8]*3;lib.spin.argtypes=[ctypes.POINTER(ctypes.c_uint8),ctypes.c_uint8]
            g=source(0x34)[0]['g']
            for start in range(41):
                for holding in (0,1):
                    for npc in (0,1):
                        for cooldown in (0,4):
                            n=ctypes.c_uint8(start)
                            for at,v in {0xc124:0,0xc137:5 if holding else 0,0xc14a:0,0xc122:start,0xc121:0,0xc16e:cooldown,0xc1ad:npc,0xfff2:0,0xfff4:0}.items():g.write(at,v)
                            g.call(0x42ee,2);event=lib.charge(ctypes.byref(n),holding,npc,cooldown)
                            self.assertEqual(n.value,g.read(0xc122),(start,holding,npc,cooldown));self.assertEqual(event,2 if g.read(0xc121) else 1 if g.read(0xfff2)==4 else 0)
            # Original spin has an extra decrement every fourth global field;
            # its initial32 is not a32-field duration.
            original=g.step;indices=[]
            def step():
                if g.pc==0x15af:g.pc=g.pop();g.steps+=1
                else:
                    original()
                    if g.pc==0x4723:indices.append(g.r[3])
            g.step=step
            for direction in range(4):
                for start_frame in range(4):
                    n=ctypes.c_uint8(32);g.write(0xc121,32);g.write(0xff9e,direction)
                    for frame in range(32):
                        if not n.value:break
                        clock=(start_frame+frame)&255;g.write(0xffe7,clock);g.r[7]=g.read(0xc121);indices.clear();g.call(0x4709,2)
                        pose=lib.spin(ctypes.byref(n),clock)
                        self.assertEqual(n.value,g.read(0xc121),(direction,start_frame,frame));self.assertEqual([direction*8+pose],indices)
                    self.assertIn(frame,(25,26));self.assertEqual(n.value,0)
if __name__=='__main__':unittest.main(verbosity=2)
