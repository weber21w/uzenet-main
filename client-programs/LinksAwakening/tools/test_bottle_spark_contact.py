"""Production Spark damage regression at wrapped left/top edge positions."""
import ctypes,re,subprocess,tempfile,unittest
from pathlib import Path
from test_bottle_ai import Actor
from export_bottle_stalfos import ROOT
class SparkContact(unittest.TestCase):
    def test_real_movement_then_contact_including_wrapped_edges_and_immunity(self):
        with tempfile.TemporaryDirectory() as folder:
            c=Path(folder)/'contact.c';so=Path(folder)/'contact.so'
            body=re.search(r'static void BottleSpark\(Actor \*e\)\{[\s\S]*?\n\}',(ROOT/'bottle.h').read_text())[0]
            c.write_text('''#include <stdint.h>
#include <stdlib.h>
typedef uint8_t u8;typedef int8_t s8;typedef int16_t s16;typedef uint16_t u16;
#define PROGMEM
#define pgm_read_byte(p) (*(const u8*)(p))
typedef struct{u8 x,y,dir,hp,stun,frame;} Actor;
u8 physics[80],jump_time,invincible,sounds,huds;Actor actors[2];
#define SFX_HURT 1
static void Sfx(u8 n){sounds+=n;}static void OpeningHud(void){++huds;}
static s16 BottleCoordinate(u8 v){return v>=240?(s8)v:v;}
#include "default/combat/dungeons.h"
#include "bottle_ai.h"
'''+body+'\nvoid step(void){BottleSpark(actors+1);}\n')
            subprocess.run(['gcc','-shared','-fPIC','-O2','-I',str(ROOT),str(c),'-o',str(so)],check=True)
            lib=ctypes.CDLL(str(so));a=(Actor*2).in_dll(lib,'actors');jump=ctypes.c_uint8.in_dll(lib,'jump_time');inv=ctypes.c_uint8.in_dll(lib,'invincible');sounds=ctypes.c_uint8.in_dll(lib,'sounds');huds=ctypes.c_uint8.in_dll(lib,'huds')
            for hx,hy,ex,ey,d,j,i,hp in ((8,64,0,68,2,0,0,2),(136,64,0,68,2,0,0,3),(64,0,64,0,3,0,0,2),(20,20,20,20,128,1,0,3),(20,20,20,20,128,0,30,3),(20,20,20,20,128,0,0,2)):
                a[0]=Actor(hx,hy,0,3,0,0);a[1]=Actor(ex,ey,d,1,22,0);jump.value=j;inv.value=i;sounds.value=huds.value=0
                lib.step();self.assertEqual(a[0].hp,hp,(hx,hy,ex,ey,d,j,i));self.assertEqual((sounds.value,huds.value),(1,1) if hp==2 else (0,0));self.assertEqual(a[1].hp,1)
if __name__=='__main__':unittest.main(verbosity=2)
