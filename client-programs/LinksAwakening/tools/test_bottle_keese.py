"""Staged Keese against original circling AI and actual west-room collisions."""
import ctypes,subprocess,tempfile,unittest
from pathlib import Path
from export_bottle_stalfos import ROOT,source
FIELDS=('x','y','xf','yf','vx','vy','state','timer','angle','spin','turn','variant')
ADDR=(0xc200,0xc210,0xc260,0xc270,0xc240,0xc250,0xc290,0xc2e0,0xc2b0,0xc2c0,0xc2d0,0xc3b0)
class Keese(ctypes.Structure):
    _fields_=[(n,ctypes.c_int8 if n in ('vx','vy','spin') else ctypes.c_uint8) for n in FIELDS]
class KeeseAI(unittest.TestCase):
    def test_two_authored_keese_source_motion_random_decisions_and_animation_2048_fields(self):
        with tempfile.TemporaryDirectory() as folder:
            c=Path(folder)/'keese.c';so=Path(folder)/'keese.so'
            c.write_text('''#include <stdint.h>
typedef uint8_t u8;typedef int8_t s8;typedef uint16_t u16;typedef int16_t s16;
#define PROGMEM
#define pgm_read_byte(p) (*(const u8*)(p))
#include "stalfos_ai.h"
u8 random_values[8],random_at,oldx,oldy;
static void wall(void *e);
#define KEESE_BACKGROUND(e) wall(e)
#define KEESE_RANDOM() random_values[random_at++]
#include "bottle_keese_ai.h"
static s16 coord(u8 p){return p>=240?(s8)p:p;}
static u8 outside(s16 x,s16 y){return x<0 || x>=160 || y<0 || y>=128;}
static void wall(void *v){
    BottleKeeseMotion *e=v;
    if(e->vx && outside(coord(e->x)+(e->vx<0?2:13),coord(e->y)+8))e->x=oldx;
    if(e->vy && outside(coord(e->x)+8,coord(e->y)+(e->vy<0?2:13)))e->y=oldy;
}
void step(BottleKeeseMotion *e,u8 x,u8 y,u8 frame){
    oldx=e->x;oldy=e->y;random_at=0;if(e->timer)--e->timer;BottleKeeseStep(e,x,y,frame);
}
''')
            subprocess.run(['gcc','-shared','-fPIC','-O2','-I',str(ROOT),str(c),'-o',str(so)],check=True)
            lib=ctypes.CDLL(str(so));lib.step.argtypes=[ctypes.POINTER(Keese),ctypes.c_uint8,ctypes.c_uint8,ctypes.c_uint8]
            random_values=(ctypes.c_uint8*8).in_dll(lib,'random_values');random_at=ctypes.c_uint8.in_dll(lib,'random_at')
            g=source(0x30)[0]['g'];g.call(0x6cce,1);keese=[Keese(x=48,y=48),Keese(x=96,y=48)]
            for i,e in enumerate(keese):
                for at in range(0xc200,0xc490,16):g.write(at+i,0)
                g.setpair(0,i);g.setpair(1,25);g.call(0x4871,3);g.write(0xc200+i,e.x+8);g.write(0xc210+i,e.y+16)
            original=g.step;values=[]
            def step():
                original()
                if g.pc in (0x677e,0x67d7,0x67de):values.append(g.r[7])
            g.step=step;states=set();variants=set();angles=set();spins=set()
            targets=((72,56),(32,64),(128,64),(64,16),(64,112),(80,64),(72,56),(72,56))
            for frame in range(1024):
                px,py=targets[frame//128]
                for i,e in enumerate(keese):
                    for at,v in {0xff98:px+8,0xff99:py+16,0xffee:g.read(0xc200+i),0xffef:g.read(0xc210+i),0xffec:g.read(0xc210+i),
                        0xffeb:25,0xffbe:0,0xfff0:g.read(0xc290+i),0xffe7:frame&255,0xdbaf:6,0xffe8:6}.items():g.write(at,v)
                    if g.read(0xc2e0+i):g.write(0xc2e0+i,g.read(0xc2e0+i)-1)
                    values.clear();g.setpair(0,i);g.call(0x674f if not g.read(0xc290+i) else 0x678f,6)
                    self.assertLessEqual(len(values),8);random_values[:]=values+[0]*(8-len(values));lib.step(ctypes.byref(e),px,py,frame&255)
                    expected=[g.read(at+i) for at in ADDR];expected[0]=(expected[0]-8)&255;expected[1]=(expected[1]-16)&255
                    self.assertEqual(tuple(getattr(e,n)&255 for n in FIELDS),tuple(expected),(frame,i,values))
                    self.assertEqual(random_at.value,len(values));states.add(e.state);variants.add(e.variant);angles.add(e.angle);spins.add(e.spin)
            self.assertEqual(states,{0,1});self.assertEqual(variants,{0,1});self.assertEqual(angles,set(range(16)));self.assertEqual(spins,{1,-1})
if __name__=='__main__':unittest.main(verbosity=2)
