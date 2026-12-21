"""Compare staged Bottle room wall rollback with original entity collision."""
import ctypes,random,subprocess,tempfile,unittest
from pathlib import Path
from export_bottle_stalfos import source,ROOT
from test_stalfos_states import Motion

class Collision(unittest.TestCase):
    def test_room32_walls_alcoves_fine_corners_and_west_east_doors(self):
        with tempfile.TemporaryDirectory() as folder:
            src=Path(folder)/'collision.c';so=Path(folder)/'collision.so'
            src.write_text('''#include <stdint.h>
typedef uint8_t u8;typedef int8_t s8;typedef uint16_t u16;typedef int16_t s16;
#define PROGMEM
#define pgm_read_byte(p) (*(const u8*)(p))
#include "default/combat/dungeons.h"
u8 physics[80],switch_state;
#define STALFOS_SWITCH_STATE() switch_state
#define STALFOS_PHYSICS(x,y) physics[((y)>>4)*10+((x)>>4)]
#define STALFOS_FINE(f,x,y) (!!(pgm_read_byte(dungeon_fine_collision+(f)-0x80)&(1<<((((y)&8)>>2)|(((x)&8)>>3)))))
#define STALFOS_BACKGROUND(e) ((void)(e))
#include "stalfos_ai.h"
u8 collide(StalfosMotion *e,u8 x,u8 y){return StalfosBackground(e,x,y,0);}
''')
            subprocess.run(['gcc','-shared','-fPIC','-O2','-I',str(ROOT),str(src),'-o',str(so)],check=True)
            lib=ctypes.CDLL(str(so));lib.collide.argtypes=[ctypes.POINTER(Motion),ctypes.c_uint8,ctypes.c_uint8];lib.collide.restype=ctypes.c_uint8
            physics=(ctypes.c_uint8*80).in_dll(lib,'physics');physics[:]=(ROOT/'default/bottle/12.bin').read_bytes()[11880:11960]
            g=source(0x32)[0]['g'];g.call(0x6cce,1)
            for at in range(0xc200,0xc490,16):g.write(at,0)
            for at,v in {0xc280:5,0xc3a0:26,0xc340:18,0xc350:0,0xc430:8,
                0xffea:5,0xffeb:26,0xffbe:0,0xdbaf:3,0xffe8:3}.items():g.write(at,v)
            edges=(0,1,2,7,8,13,14,15,16,23,24,31,32,39,40,47,48,55,56,63,64,71,72,79,80,87,88,95,96,103,104,111,112)
            cases=[(x,y,vx,vy,z) for x in edges if x<=144 for y in edges if y<=112
                for vx,vy in ((8,0),(-8,0),(0,8),(0,-8),(8,8),(-8,-8)) for z in (0,16)]
            rng=random.Random(320126)
            cases.extend((rng.randrange(145),rng.randrange(113),rng.choice((-18,0,18)),rng.choice((-18,0,18)),rng.choice((0,8,26))) for _ in range(512))
            masks=set();switch_state=ctypes.c_uint8.in_dll(lib,'switch_state')
            for cell,f in enumerate(physics):
                if f==4:self.assertEqual(g.read(0xd711+(cell//10)*16+cell%10),0xdb)
            cases=[(*c,state) for c in cases for state in (0,2)]
            for x,y,vx,vy,z,state in cases:
                switch_state.value=state;g.write(0xd6fb,state)
                oldx=x-(1 if vx>0 else -1 if vx<0 else 0);oldy=y-(1 if vy>0 else -1 if vy<0 else 0)
                oldx=max(0,min(144,oldx));oldy=max(0,min(112,oldy))
                for at,v in {0xc200:x+8,0xc210:y+16,0xc240:vx&255,0xc250:vy&255,0xc310:z,
                    0xc4f0:0,0xc5d0:0,0xffee:oldx+8,0xffef:oldy+16,0xffec:oldy+16-z,0xc410:0}.items():g.write(at,v)
                g.setpair(0,0);g.call(0x7893,3)
                e=Motion(x=x,y=y,vx=vx,vy=vy,z=z);mask=lib.collide(ctypes.byref(e),oldx,oldy)
                self.assertEqual((e.x,e.y,mask,e.ledge),(g.read(0xc200)-8,g.read(0xc210)-16,g.read(0xc2a0),g.read(0xc4f0)),(x,y,vx,vy,z,state))
                masks.add(mask)
            self.assertTrue({0,1,2,4,8}<=masks);self.assertGreater(len(cases),10000)
if __name__=='__main__':unittest.main(verbosity=2)
