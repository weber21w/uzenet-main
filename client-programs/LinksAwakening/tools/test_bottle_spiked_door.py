"""Real paired-door backing, key consumption and per-file boundary checks."""
import ctypes,subprocess,tempfile,unittest
from pathlib import Path
from export_bottle_stalfos import ROOT
class SpikedDoor(unittest.TestCase):
    def test_target_backing_and_single_key_consumption_both_directions_three_files(self):
        with tempfile.TemporaryDirectory() as folder:
            c=Path(folder)/'door.c';so=Path(folder)/'door.so'
            c.write_text('''#include <stdint.h>
#include <string.h>
typedef uint8_t u8;typedef uint16_t u16;
typedef struct {u8 x,y,dir,hp,stun,frame;} Actor;
Actor actors[1];u8 memory[65536],data[65536],flags[3][32],sprite[128],physics[80];
u8 world_room,selection,interior=241,exploration,dialogue,jump_time,bottle_lock_pending,sounds;
u16 previous_buttons;
#define BOTTLE_SOUTH_ROOM 24
#define BOTTLE_BUTTON_ROOM 25
#define BOTTLE_SPIKED_ROOM 21
#define BOTTLE_SPIKED_NORTH 15
#define BOTTLE_KEYS 0xf61
#define ASSET_PHYSICS 11880U
#define ASSET_ATTRIBUTES 11520U
#define BTN_UP 16
#define BTN_DOWN 32
#define SFX_TREASURE 1
u8 BottleStatus(u8 r){return flags[selection][r];}
void BottleStatusSet(u8 r,u8 f){flags[selection][r]|=f;}
void SpiRamReadInto(u8 b,u16 a,void *p,u16 n){memcpy(p,(b?data:memory)+a,n);}
void SpiRamWriteFrom(u8 b,u16 a,const void *p,u16 n){memcpy((b?data:memory)+a,p,n);}
u8 SpiRamReadU8(u8 b,u16 a){return (b?data:memory)[a];}
void SpiRamWriteU8(u8 b,u16 a,u8 v){(b?data:memory)[a]=v;}
void Sfx(u8 n){++sounds;}
void PatchObject(u8 c,u16 at){}
#include "bottle_chest_backing.h"
#include "bottle_spiked_door.h"
void backing(u8 room){BottleSpikedDoorBacking(room);}
void frame(void){BottleSpikedDoorFrame();}
''')
            subprocess.run(['gcc','-shared','-fPIC','-O2','-I',str(ROOT),str(c),'-o',str(so)],check=True);lib=ctypes.CDLL(str(so));lib.backing.argtypes=[ctypes.c_uint8]
            def scalar(n):return ctypes.c_uint8.in_dll(lib,n)
            memory=(ctypes.c_uint8*65536).in_dll(lib,'memory');data=(ctypes.c_uint8*65536).in_dll(lib,'data');flags=(ctypes.c_uint8*96).in_dll(lib,'flags');physics=(ctypes.c_uint8*80).in_dll(lib,'physics');actor=(ctypes.c_uint8*6).in_dll(lib,'actors');buttons=ctypes.c_uint16.in_dll(lib,'previous_buttons')
            for slot in range(3):
                scalar('selection').value=slot
                for room,cell,bit,mask,y in ((21,7,1,16,13),(15,77,2,32,99)):
                    raw=(ROOT/f'default/bottle/{room:02X}.bin').read_bytes()
                    for old in (0,15,20,21,25):
                        for opened in (False,True):
                            memory[:]=bytes(65536);memory[:len(raw)]=raw;flags[:]=bytes(96);flags[slot*32+room]=bit if opened else 0;scalar('world_room').value=old;expected=bytearray(memory)
                            if opened:
                                for i in range(2):
                                    for q in range(4):
                                        c0=cell//10*40+(cell%10+i)*2+q//2*20+q%2;at=16264+i*132+q*33;expected[c0*32:c0*32+32]=raw[at+1:at+33];expected[11520+c0]=raw[at]
                                    expected[11880+cell+i]=0x7c+i
                            lib.backing(room);self.assertEqual(bytes(memory),bytes(expected),(slot,old,room,opened));self.assertEqual(scalar('world_room').value,old)
                    for count in (0,1,2):
                        for invalid in ('valid','jump','wrong direction','x outside','y outside','dialogue','exploration'):
                            flags[:]=bytes(96);data[:]=bytes(65536);data[0xf61+slot]=count;physics[:]=bytes(80);scalar('world_room').value=room;scalar('bottle_lock_pending').value=scalar('sounds').value=0
                            for n in ('jump_time','dialogue','exploration'):scalar(n).value=0
                            actor[:]=bytes([120,y,0,8,0,0]);buttons.value=mask
                            if invalid in ('dialogue','exploration'):scalar(invalid).value=1
                            elif invalid=='jump':scalar('jump_time').value=128
                            elif invalid=='wrong direction':buttons.value=mask^48
                            elif invalid=='x outside':actor[0]=110
                            elif invalid=='y outside':actor[1]=y+(1 if room==21 else -1)
                            lib.frame();spend=int(count>0 and invalid=='valid')
                            self.assertEqual(data[0xf61+slot],count-spend,(slot,room,count,invalid));self.assertEqual(flags[slot*32+21],0x41 if spend else 0);self.assertEqual(flags[slot*32+15],0x42 if spend else 0)
                            self.assertTrue(all(not flags[f*32+r] for f in range(3) if f!=slot for r in range(32)))
                            if spend:
                                self.assertEqual(bytes(physics[cell:cell+2]),b'\x7c\x7d');self.assertEqual(scalar('bottle_lock_pending').value,3);lib.frame();self.assertEqual(data[0xf61+slot],count-1);self.assertEqual(scalar('sounds').value,1)
if __name__=='__main__':unittest.main(verbosity=2)
