"""Original bank2 floor-button charge, release and event trigger."""
import ctypes,subprocess,tempfile,unittest
from pathlib import Path
from export_bottle_stalfos import ROOT,source
class ButtonAI(unittest.TestCase):
    def test_1024_original_button_fields_and_floor_release(self):
        with tempfile.TemporaryDirectory() as folder:
            c=Path(folder)/'button.c';so=Path(folder)/'button.so'
            c.write_text('#include <stdint.h>\ntypedef uint8_t u8;\n#include "bottle_button_ai.h"\nu8 step(u8 *a,u8 *b,u8 c){return BottleButtonStep(a,b,c);}\n')
            subprocess.run(['gcc','-shared','-fPIC','-O2','-I',str(ROOT),str(c),'-o',str(so)],check=True)
            lib=ctypes.CDLL(str(so));lib.step.argtypes=[ctypes.POINTER(ctypes.c_uint8)]*2+[ctypes.c_uint8]
            g=source(0x39,bytes([144,145,156,147]))[0]['g'];original=g.step
            # End the ground branch after its floor-button decision; the
            # unrelated DF pot/ice tracking is not part of this state machine.
            def step():
                if g.pc==0x7840:g.pc=g.pop();g.steps+=1
                else:original()
            g.step=step;charge=ctypes.c_uint8();pressed=ctypes.c_uint8();activations=0
            for frame in range(1024):
                button=frame%83>=12
                if frame%127==0:pressed.value=0
                for at,v in {0xc1ca:charge.value,0xc1cb:pressed.value,0xffaf:0xaa if button else 0x0d,0xc13b:80,0xfff6:0x39,0xffa5:0}.items():g.write(at,v)
                old=pressed.value;g.call(0x7804,2);flags=lib.step(ctypes.byref(charge),ctypes.byref(pressed),button)
                self.assertEqual((charge.value,pressed.value),(g.read(0xc1ca),g.read(0xc1cb)),frame)
                self.assertEqual(bool(flags&1),bool(pressed.value and not old));self.assertEqual(bool(flags&2),g.read(0xc13b)==77)
                if flags&1:activations+=1;self.assertEqual(g.read(0xffa5),3)
                g.write(0xc18f,0);g.call(0x5fe3,2)
                self.assertEqual(bool(g.read(0xc18f)),bool(pressed.value))
            self.assertGreater(activations,3)
if __name__=='__main__':unittest.main(verbosity=2)
