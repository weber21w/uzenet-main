"""Original Spike Trap movement/collisions in the actual west room geometry."""
import ctypes,subprocess,tempfile,unittest
from pathlib import Path
from export_bottle_stalfos import ROOT,source
from test_bottle_trap_states import Trap,FIELDS,ADDR
class TrapRoom(unittest.TestCase):
    def test_four_source_traps_actual_walls_and_all_attack_axes_4096_fields(self):
        with tempfile.TemporaryDirectory() as folder:
            c=Path(folder)/'trap.c';so=Path(folder)/'trap.so'
            c.write_text('''#include <stdint.h>
typedef uint8_t u8;typedef int8_t s8;typedef uint16_t u16;typedef int16_t s16;
#define PROGMEM
#define pgm_read_byte(p) (*(const u8*)(p))
#include "default/combat/dungeons.h"
#include "stalfos_ai.h"
u8 physics[80];
#define TRAP_PHYSICS(x,y) physics[((y)>>4)*10+((x)>>4)]
#define TRAP_FINE(f,x,y) (!!(pgm_read_byte(dungeon_fine_collision+(f)-0x80)&(1<<((((y)&8)>>2)|(((x)&8)>>3)))))
struct BottleTrapUnused;
static u8 contact(void *e);
#define SPIKE_COLLISION(e) contact(e)
#include "bottle_trap_ai.h"
#include "bottle_trap_collision.h"
static u8 contact(void *e){return BottleTrapCollision(e);}
u8 step(BottleTrapMotion *e,u8 x,u8 y){if(e->timer)--e->timer;return BottleTrapStep(e,x,y);}
''')
            subprocess.run(['gcc','-shared','-fPIC','-O2','-I',str(ROOT),str(c),'-o',str(so)],check=True)
            lib=ctypes.CDLL(str(so));lib.step.argtypes=[ctypes.POINTER(Trap),ctypes.c_uint8,ctypes.c_uint8];lib.step.restype=ctypes.c_uint8
            p=(ctypes.c_uint8*80).in_dll(lib,'physics');p[:]=(ROOT/'default/bottle/10.bin').read_bytes()[11880:11960]
            g=source(0x30)[0]['g'];g.call(0x6cce,1);traps=[Trap(x=x,y=y) for x,y in ((16,16),(128,16),(16,96),(128,96))]
            for i,e in enumerate(traps):
                for at in range(0xc200,0xc490,16):g.write(at+i,0)
                g.setpair(0,i);g.setpair(1,39);g.call(0x4871,3)
                self.assertEqual((g.read(0xc340+i),g.read(0xc350+i),g.read(0xc430+i)),(2,130,82))
                g.write(0xc200+i,e.x+8);g.write(0xc210+i,e.y+16)
            states=set();dirs=set();sounds=set()
            for frame in range(1024):
                target=((80,16),(80,96),(16,64),(128,64),(16,16),(128,96),(80,64),(80,16))[frame//128]
                for i,e in enumerate(traps):
                    for at,v in {0xff98:target[0]+8,0xff99:target[1]+16,0xffee:g.read(0xc200+i),0xffef:g.read(0xc210+i),
                        0xffec:g.read(0xc210+i),0xffeb:39,0xffbe:1,0xfff2:0,0xfff4:0,0xffe7:frame&255,0xdbaf:6,0xffe8:6}.items():g.write(at,v)
                    if g.read(0xc2e0+i):g.write(0xc2e0+i,g.read(0xc2e0+i)-1)
                    g.setpair(0,i);g.call((0x752e,0x753f,0x75a1,0x75c2)[g.read(0xc290+i)],6)
                    sound=lib.step(ctypes.byref(e),*target);expected=[g.read(at+i) for at in ADDR]
                    for index,offset in ((0,8),(1,16),(9,8),(10,16)):expected[index]-=offset
                    self.assertEqual(tuple(getattr(e,n)&255 for n in FIELDS),tuple(expected),(frame,i))
                    self.assertEqual(sound,1 if g.read(0xfff4)==10 else 2 if g.read(0xfff2)==7 else 0,(frame,i))
                    states.add(e.state);dirs.add(e.dir);sounds.add(sound)
            self.assertEqual(states,{1,2,3});self.assertEqual(dirs,{0,1,2,3});self.assertEqual(sounds,{0,1,2})
if __name__=='__main__':unittest.main(verbosity=2)
