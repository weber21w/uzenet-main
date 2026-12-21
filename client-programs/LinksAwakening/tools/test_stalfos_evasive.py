"""Staged Bottle evasive AI against original movement and random decisions.

Synthetic open-floor fixtures isolate the state machine; collision response and damage
still require the native room integration tests.
"""
import ctypes,subprocess,tempfile,unittest
from pathlib import Path
from export_bottle_stalfos import source,ROOT
from test_stalfos_states import Motion,FIELDS
ADDRESSES=(0xc200,0xc210,0xc260,0xc270,0xc240,0xc250,0xc310,0xc330,0xc320,0xc3d0,0xc2e0,0xc3b0,0xc2f0,0xc290,0xc4f0)

class EvasiveStates(unittest.TestCase):
    def test_retreat_all_quadrants_held_actions_wander_and_landing(self):
        with tempfile.TemporaryDirectory() as folder:
            src=Path(folder)/'state.c';so=Path(folder)/'state.so'
            src.write_text('''#include <stdint.h>
typedef uint8_t u8;typedef int8_t s8;typedef uint16_t u16;typedef int16_t s16;
u8 random_values[8],random_at;
#define STALFOS_BACKGROUND(e) ((void)(e))
#define STALFOS_COLLISIONS(e) 0
#define STALFOS_RANDOM() random_values[random_at++]
#include "stalfos_ai.h"
void step(StalfosMotion *e,u8 x,u8 y,u8 frame,u8 held){
    if(e->timer)--e->timer;
    if(e->private_timer)--e->private_timer;
    random_at=0;
    StalfosEvasiveStep(e,x,y,frame,held);
}
''')
            subprocess.run(['gcc','-shared','-fPIC','-O2','-I',str(ROOT),str(src),'-o',str(so)],check=True)
            lib=ctypes.CDLL(str(so));lib.step.argtypes=[ctypes.POINTER(Motion),*[ctypes.c_uint8]*4]
            random_values=(ctypes.c_uint8*8).in_dll(lib,'random_values');random_at=ctypes.c_uint8.in_dll(lib,'random_at')
            count=0;landings=0;frozen=0;random_count=0
            for dx,dy in ((0,0),(16,0),(-16,0),(0,16),(0,-16),(12,12),(-12,-12),(36,0),(-36,0)):
                for held in (0,16,32,48):
                    sx=112 if dx>=0 else 48
                    sy=96 if dy>0 or (not dx and not dy) else 48 if dy<0 else 64
                    g=source(0x32)[0]['g'];g.call(0x6cce,1)
                    # Isolate AI from this room's narrow alcoves. Native room
                    # collision is deliberately outside this staged test.
                    g.mem[0xd700:0xd7a0]=bytes([0x0d])*160
                    for at in range(0xc200,0xc490,16):g.write(at,0)
                    for at,v in {0xc200:sx,0xc210:sy,0xc280:5,0xc3a0:30,0xc340:18,
                        0xc350:0,0xc430:8,0xfff7:1,0xdb95:11,0xc16b:4,0xc19f:0,
                        0xc1a8:0,0xc14f:0,0xc124:0,0xffea:5,0xffeb:30,0xc123:0,
                        0xffed:0,0xfff5:0,0xc155:0,0xc125:0,0xdbaf:21,0xffe8:21}.items():g.write(at,v)
                    e=Motion(x=sx,y=sy);values=[];original_step=g.step
                    def step():
                        original_step()
                        if g.pc in (0x4fd9,0x4fe6,0x4ffa):values.append(g.r[7])
                    g.step=step
                    # One jump then release, allowing landing/private countdown
                    # without a second retreat walking into the room walls.
                    for frame in range(80):
                        px,py=sx+dx,sy+dy;buttons=held if frame==0 else 0
                        for at,v in {0xff98:px,0xff99:py,0xffcc:buttons,0xffe7:frame,
                            0xffee:g.read(0xc200),0xffef:g.read(0xc210),
                            0xffec:(g.read(0xc210)-g.read(0xc310))&255,0xfff0:g.read(0xc290)}.items():g.write(at,v)
                        for at in (0xc2e0,0xc2f0):
                            if g.read(at):g.write(at,g.read(at)-1)
                        values.clear();g.setpair(0,0);g.call(0x4f02,21)
                        self.assertLessEqual(len(values),8);random_values[:]=values+[0]*(8-len(values))
                        old_state=e.state;lib.step(ctypes.byref(e),px,py,frame,bool(buttons))
                        actual=tuple(getattr(e,n)&255 for n in FIELDS);expected=tuple(g.read(at) for at in ADDRESSES)
                        self.assertEqual(actual,expected,((dx,dy,held),frame,dict(zip(FIELDS,actual)),dict(zip(FIELDS,expected))))
                        self.assertEqual(random_at.value,len(values));random_count+=len(values)
                        self.assertEqual(g.read(0xc2a0),0,('fixture reached wall',dx,dy,held,frame))
                        landings+=bool(old_state and not e.state);frozen+=e.private_timer==1;count+=1
            self.assertEqual(count,2880);self.assertGreater(landings,10);self.assertGreater(frozen,10);self.assertGreater(random_count,100)
if __name__=='__main__':unittest.main(verbosity=2)
