"""Actual backing code at target-load/old-world scroll boundary."""
import ctypes,subprocess,tempfile,unittest
from pathlib import Path
from export_bottle_stalfos import ROOT
class ChestBacking(unittest.TestCase):
    def test_target_room_flags_and_all_source_patch_bytes_before_world_room_changes(self):
        with tempfile.TemporaryDirectory() as folder:
            c=Path(folder)/'backing.c';so=Path(folder)/'backing.so'
            c.write_text('''#include <stdint.h>
#include <string.h>
typedef uint8_t u8;typedef uint16_t u16;
u8 memory[65536],flags[32],sprite[128],world_room;
#define BOTTLE_SOUTH_ROOM 24
#define BOTTLE_BUTTON_ROOM 25
#define ASSET_PHYSICS 11880U
#define ASSET_ATTRIBUTES 11520U
u8 BottleStatus(u8 r){return flags[r];}
void SpiRamReadInto(u8 b,u16 a,void *p,u16 n){memcpy(p,memory+a,n);}
void SpiRamWriteFrom(u8 b,u16 a,const void *p,u16 n){memcpy(memory+a,p,n);}
void SpiRamWriteU8(u8 b,u16 a,u8 v){memory[a]=v;}
#include "bottle_chest_backing.h"
void patch(u8 room){BottleChestBacking(room);}
''')
            subprocess.run(['gcc','-shared','-fPIC','-O2','-I',str(ROOT),str(c),'-o',str(so)],check=True);lib=ctypes.CDLL(str(so));lib.patch.argtypes=[ctypes.c_uint8];memory=(ctypes.c_uint8*65536).in_dll(lib,'memory');flags=(ctypes.c_uint8*32).in_dll(lib,'flags');world=ctypes.c_uint8.in_dll(lib,'world_room')
            cases=((24,16,21527,(166,167,186,187),43),(25,8,16000,(96,97,116,117),28),(25,24,16132,(96,97,116,117),28),(25,40,16264,(136,137,156,157),38),(25,56,16396,(136,137,156,157),38),(24,0,None,(),43),(25,0,None,(),28))
            for old in (0,19,20,24,25):
                for target,status,at,cells,cell in cases:
                    raw=(ROOT/f'default/bottle/{target:02X}.bin').read_bytes();memory[:]=bytes(65536);memory[:len(raw)]=raw;flags[:]=bytes(32);flags[target]=status;world.value=old
                    expected=bytearray(memory)
                    if at is not None:
                        for q,c0 in enumerate(cells):expected[c0*32:c0*32+32]=raw[at+q*33+1:at+q*33+33];expected[11520+c0]=raw[at+q*33]
                        if target==25:expected[11880+cell]=0x60
                    lib.patch(target);self.assertEqual(bytes(memory),bytes(expected),(old,target,status));self.assertEqual(world.value,old)
if __name__=='__main__':unittest.main(verbosity=2)
