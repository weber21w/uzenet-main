"""Moblin sword clash and body contact against original geometric branches."""
import ctypes,json,random,subprocess,tempfile,unittest
from pathlib import Path
from export_bottle_stalfos import ROOT,source
from test_bottle_moblin import Motion
class MoblinCombat(unittest.TestCase):
    def test_source_sword_boxes_and_clash_before_body_priority(self):
        m=json.loads((ROOT/'default/bottle-south/manifest.json').read_text());g=source(0x38)[0]['g'];original=g.step;event=[]
        def step():
            if g.pc in (0x744d,0x6e9b):event.append(1 if g.pc==0x744d else 2);g.pc=g.pop();g.steps+=1
            elif g.pc in (0x74e1,0x73e6):g.pc=g.pop();g.steps+=1
            elif g.pc==0x15af:g.pc=g.pop();g.steps+=1
            else:original()
        g.step=step
        for d in range(4):
            for phase in (1,2,3):
                for at,v in {0xff9e:d,0xff98:72,0xc145:80,0xff99:80,0xc137:phase,0xc140:0,0xc141:0,0xc142:0,0xc143:0,0xc15b:0,0xc1c4:0,0xc14a:0,0xc5b0:0}.items():g.write(at,v)
                g.call(0x4827,2);box=m['sword_boxes'][d*3+phase-1]
                actual=[int(g.read(0xc140)!=0),(g.read(0xc140)-72)&255,g.read(0xc141),(g.read(0xc142)-80)&255,g.read(0xc143)]
                if box[0]:self.assertEqual(actual,box,(d,phase))
                else:self.assertEqual(g.read(0xc140),0)
        with tempfile.TemporaryDirectory() as folder:
            c=Path(folder)/'combat.c';so=Path(folder)/'combat.so'
            c.write_text('''#include <stdint.h>
typedef uint8_t u8;typedef int8_t s8;typedef uint16_t u16;typedef int16_t s16;
#include "stalfos_ai.h"
#define MOBLIN_BACKGROUND(e) 0
#include "bottle_moblin_ai.h"
#include "bottle_moblin_combat.h"
u8 hit(BottleMoblinMotion *e,u8 px,u8 py,u8 dir,const u8 *box,const u8 *weapon){return BottleMoblinSwordContact(e,px,py,dir,box,weapon);}
''')
            subprocess.run(['gcc','-shared','-fPIC','-O2','-I',str(ROOT),str(c),'-o',str(so)],check=True)
            lib=ctypes.CDLL(str(so));lib.hit.argtypes=[ctypes.POINTER(Motion)]+[ctypes.c_uint8]*3+[ctypes.POINTER(ctypes.c_uint8)]*2
            rng=random.Random(0x1438);results=set()
            for case in range(8192):
                px,py=rng.randrange(145),rng.randrange(113);ex=max(0,min(144,px+rng.randrange(-36,37)));ey=max(0,min(112,py+rng.randrange(-36,37)))
                direction=rng.randrange(4);phase=rng.randrange(3);variant=rng.randrange(8);edir=3-(variant>>1)
                box=m['sword_boxes'][direction*3+phase];weapon=m['weapon_boxes'][variant]
                for at,v in {0xc13e:0,0xc1ac:0,0xffb6:0,0xc121:0,0xc140:((px+8+box[1])&255) if box[0] else 0,0xc141:box[2],0xc142:(py+16+box[3])&255,0xc143:box[4],0xff9e:direction,0xc380:edir,0xffee:ex+8,0xffec:ey+16,0xc410:0,0xc420:0,0xd580:8,0xd581:5,0xd582:8,0xd583:5}.items():g.write(at,v)
                for q,v in enumerate(weapon):g.write(0xd5c0+q,v)
                event.clear();g.setpair(0,0);g.call(0x73eb,3)
                if not event:g.setpair(0,0);g.call(0x6e2b,3)
                expected=event[0] if event else 0
                e=Motion(x=ex,y=ey,dir=edir,variant=variant);b=(ctypes.c_uint8*5)(*box);w=(ctypes.c_uint8*4)(*weapon)
                self.assertEqual(lib.hit(ctypes.byref(e),px,py,direction,b,w),expected,(case,px,py,ex,ey,direction,phase,variant));results.add(expected)
            self.assertEqual(results,{0,1,2})
if __name__=='__main__':unittest.main(verbosity=2)
