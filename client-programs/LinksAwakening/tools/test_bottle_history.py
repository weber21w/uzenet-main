"""Six-room persistence against original1:5F02 and0:3F78 death marking."""
import ctypes,random,subprocess,tempfile,unittest
from pathlib import Path
from export_bottle_stalfos import ROOT,source
class History(ctypes.Structure):_fields_=[('next',ctypes.c_uint8),('room',ctypes.c_uint8*6),('dead',ctypes.c_uint8*6)]
class HistoryAI(unittest.TestCase):
    def test_2048_original_visits_and_enemy_clear_mask_evictions(self):
        with tempfile.TemporaryDirectory() as folder:
            c=Path(folder)/'history.c';so=Path(folder)/'history.so'
            c.write_text('#include <stdint.h>\ntypedef uint8_t u8;\n#include "bottle_history_ai.h"\nvoid visit(BottleHistory *h,u8 r){BottleHistoryVisit(h,r);}\nvoid mark(BottleHistory *h,u8 r,u8 n){BottleHistoryMark(h,r,n);}\nu8 mask(BottleHistory *h,u8 r){return BottleHistoryMask(h,r);}\n')
            subprocess.run(['gcc','-shared','-fPIC','-O2','-I',str(ROOT),str(c),'-o',str(so)],check=True);lib=ctypes.CDLL(str(so));lib.visit.argtypes=[ctypes.POINTER(History),ctypes.c_uint8];lib.mark.argtypes=[ctypes.POINTER(History),ctypes.c_uint8,ctypes.c_uint8];lib.mask.argtypes=[ctypes.POINTER(History),ctypes.c_uint8];lib.mask.restype=ctypes.c_uint8
            g=source(0x39,bytes([144,145,156,147]))[0]['g'];h=History();rng=random.Random(0xcf20)
            for at in range(0xce80,0xce87):g.write(at,0)
            for at in range(0xcf00,0xd000):g.write(at,0)
            for i in range(2048):
                room=0x20+rng.randrange(32) if i%5 else 0x34;g.write(0xfff6,room);g.call(0x5f02,1);lib.visit(ctypes.byref(h),room)
                self.assertEqual(h.next,g.read(0xce80));self.assertEqual(list(h.room),list(g.mem[0xce81:0xce87]))
                order=rng.randrange(10);g.r[7]=order;g.setpair(0,0);g.call(0x3f78);lib.mark(ctypes.byref(h),room,order)
                for r in range(0x20,0x40):self.assertEqual(lib.mask(ctypes.byref(h),r),g.read(0xcf00+r),(i,room,order,r))
            self.assertEqual(ctypes.sizeof(h),13)
if __name__=='__main__':unittest.main(verbosity=2)
