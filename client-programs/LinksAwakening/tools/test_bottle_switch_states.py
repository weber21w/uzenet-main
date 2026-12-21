"""Switch activation and nine-stage state/graphics updates against source."""
import ctypes,subprocess,tempfile,unittest
from pathlib import Path
from export_bottle_stalfos import ROOT,source
class SwitchStates(unittest.TestCase):
    def test_activation_debounce_timer_and_entire_original_tile_update_cycle(self):
        with tempfile.TemporaryDirectory() as folder:
            c=Path(folder)/'switch.c';so=Path(folder)/'switch.so'
            c.write_text('''#include <stdint.h>
typedef uint8_t u8;
#include "bottle_switch_ai.h"
u8 start(u8 *stage,u8 *timer,u8 hit){return BottleSwitchStart(stage,timer,hit);}
u8 step(u8 *stage,u8 *state){return BottleSwitchStep(stage,state);}
''')
            subprocess.run(['gcc','-shared','-fPIC','-O2','-I',str(ROOT),str(c),'-o',str(so)],check=True)
            lib=ctypes.CDLL(str(so));byte=ctypes.c_uint8;lib.start.argtypes=[ctypes.POINTER(byte),ctypes.POINTER(byte),byte];lib.step.argtypes=[ctypes.POINTER(byte),ctypes.POINTER(byte)]
            lib.start.restype=byte;lib.step.restype=byte
            g=source(0x33)[0]['g']
            for stage in range(10):
                for hit in (0,1,24,255):
                    s=byte(stage);t=byte(17)
                    for at,v in {0xd6f8:stage,0xc420:hit,0xc2e0:17,0xfff3:0}.items():g.write(at,v)
                    g.setpair(0,0);g.call(0x4347,0x15);started=lib.start(ctypes.byref(s),ctypes.byref(t),hit)
                    self.assertEqual((s.value,t.value),(g.read(0xd6f8),g.read(0xc2e0)))
                    self.assertEqual(bool(started),g.read(0xfff3)==14);self.assertEqual(g.read(0xc420),0)
            for initial in (0,2):
                g.write(0xd6fb,initial)
                for stage in (7,9):g.r[7]=stage;g.call(0x1ed7)
                s=byte(1);state=byte(initial)
                for stage in range(1,10):
                    before=bytes(g.vram[0][0x1040:0x10c0]);g.r[7]=stage;g.call(0x1ed7);after=bytes(g.vram[0][0x1040:0x10c0])
                    mask=int(before[:64]!=after[:64])|int(before[64:]!=after[64:])<<1
                    self.assertEqual(lib.step(ctypes.byref(s),ctypes.byref(state)),mask)
                    self.assertEqual((s.value,state.value),(g.read(0xd6f8),g.read(0xd6fb)))
                    self.assertEqual(g.read(0xffa1),1)
                self.assertEqual((s.value,state.value),(0,initial^2));self.assertEqual(lib.step(ctypes.byref(s),ctypes.byref(state)),0)
if __name__=='__main__':unittest.main(verbosity=2)
