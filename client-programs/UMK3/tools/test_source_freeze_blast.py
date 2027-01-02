"""Source-native centers, three-field pictures and bounded effect lifetimes."""
import ctypes,json,re,struct,subprocess,tempfile,unittest
from pathlib import Path
from native_picture import asset_dir
from source_freeze_blast import FRAMES,HOLD

ROOT=Path(__file__).resolve().parents[1]

class FreezeBlast(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.out=asset_dir();cls.bank=(cls.out/'MK.DAT').read_bytes()
        cls.meta=json.loads((cls.out/'freeze-blast.json').read_text())
        cls.actors=json.loads((cls.out/'psx.json').read_text())['fighters']
        header=(cls.out/'psx_assets.h').read_text()
        cls.own=int(re.search(r'#define PSX_OWN_TABLE (\d+)',header)[1])
        cls.hurt=int(re.search(r'#define psx_hurt_directories (\d+)',header)[1])
        cls.tmp=tempfile.TemporaryDirectory();tmp=Path(cls.tmp.name)
        source=tmp/'freeze.c';library=tmp/'freeze.so'
        collision=(ROOT/'actor_video/psx_collision.inc').read_text()
        native_box=collision[collision.index('static PsxBox PsxImageBox'):collision.index('/* MKUTIL get_my_height')]
        source.write_text(r''' 
#include <stdint.h>
#include <string.h>
#include <assert.h>
typedef uint8_t u8; typedef int8_t s8; typedef uint16_t u16;
typedef int16_t s16; typedef uint32_t u32;
static const u8 *bank;static u32 bank_size;
static void Read(u32 a,void *p,u16 n){assert(n&&a+n<=bank_size);memcpy(p,bank+a,n);}
static u32 SpiLong(u32 a,u16 n){u32 v;Read(a+n*4,&v,4);return v;}
static u16 dispatch_pose[2];static u8 dispatch_face[2];
static u8 PsxOwnSlot(u8 n){return n;}
static s16 PsxRootX(u8 n){return n*200;}
static s16 PsxRootY(u8 n){return -120;}
#include "psx_assets.h"
typedef struct {s16 left,top,right,bottom;} PsxBox;
static PsxBox mk_hurt_box[2];static u16 mk_collision_frame[2];static s16 mk_collision_root[2][2];
#define SIZE_TUNED(x)
static u32 PsxOwnAddress(u8 slot,u8 k){return SpiLong(PSX_OWN_TABLE,slot*16+k);}
'''+native_box+r'''
#include "freeze_state.inc"
void set_bank(const u8 *p,u32 n){bank=p;bank_size=n;}
void reset_state(void){FreezeReset();}
void spawn(u8 s,u16 p,s16 x,s16 y){
 PsxBox b=PsxImageBox(s,p);b.left+=x;b.right+=x;b.top+=y;b.bottom+=y;
 FreezeStart(b);
}
void player(u8 n){FreezePlayer(n);}
void tick(void){FreezeStep();}
u8 count(void){return mk_freeze_count;}
void state(u8 *p){memcpy(p,mk_freeze_blast,sizeof mk_freeze_blast);}
''')
        subprocess.run(['cc','-std=c99','-O2','-shared','-fPIC','-fsanitize=undefined',
            '-fno-sanitize-recover=all','-I'+str(ROOT/'actor_video'),'-I'+str(cls.out),
            str(source),'-o',str(library)],check=True,capture_output=True)
        cls.lib=ctypes.CDLL(str(library));cls.blob=ctypes.create_string_buffer(cls.bank)
        cls.lib.set_bank.argtypes=[ctypes.c_void_p,ctypes.c_uint32]
        cls.lib.spawn.argtypes=[ctypes.c_uint8,ctypes.c_uint16,ctypes.c_int16,ctypes.c_int16]
        cls.lib.count.restype=ctypes.c_uint8;cls.lib.state.argtypes=[ctypes.c_void_p]
        cls.lib.set_bank(cls.blob,len(cls.bank))

    @classmethod
    def tearDownClass(cls):cls.tmp.cleanup()

    def setUp(self):self.lib.reset_state()

    def state(self):
        data=ctypes.create_string_buffer(30);self.lib.state(data)
        return [struct.unpack_from('<hhB',data.raw,n*5) for n in range(self.lib.count())]

    def box(self,slot,picture):
        directory=struct.unpack_from('<I',self.bank,self.own+slot*64+self.hurt*4)[0]
        return struct.unpack_from('<4h',self.bank,directory+picture*8)

    def test_native_centers_match_every_picture_and_facing(self):
        cases=0
        for slot,actor in enumerate(self.actors):
            for picture in range(actor['native_frames']):
                l,t,r,b=self.box(slot,picture)
                for flip in (False,True):
                    left,right=(-r,-l) if flip else (l,r)
                    for x,y in ((0,0),(300,-200),(-200,256)):
                        self.lib.reset_state();self.lib.spawn(slot,picture|(32768 if flip else 0),x,y)
                        self.assertEqual(self.state(),[(x+left+(right-left)//2,y+t+(b-t)//2,1)])
                        cases+=1
        self.assertEqual(cases,10542)

    def test_expanded_picture_table_has_exact_three_field_holds(self):
        self.assertEqual(self.meta['raw_frames'],list(FRAMES));self.assertEqual(HOLD,3)
        base=self.meta['expanded_frames']
        for field in range(36):
            p=self.meta['art']['pictures'][field//3]
            expected=struct.pack('<IBBhb',p['offset'],p['width'],p['height'],*p['origin'])
            self.assertEqual(self.meta['expanded_frame_bytes'],9)
            self.assertEqual(self.bank[base+field*9:base+(field+1)*9],expected)
        self.lib.spawn(1,0,300,-120)
        for age in range(1,37):
            self.assertEqual(self.state()[0][2],age);self.lib.tick()
        self.assertEqual(self.state(),[])

    def test_capacity_expiry_reuse_and_native_overlap_order(self):
        reference=[];serial=0
        l,t,r,b=self.box(1,0);cx=l+(r-l)//2;cy=t+(b-t)//2
        for field in range(160):
            if field:
                self.lib.tick();reference=[(x,y,age+1,born) for x,y,age,born in reference if age<36]
            for j in range(2 if field%3==0 else 1):
                x=120+(field*13+j*17)%140;y=(-60,-20,-60,10)[(field+j)%4]
                self.lib.spawn(1,0,x-cx,y-cy)
                if len(reference)<6:
                    reference.append((x,y,1,serial));serial+=1
                    reference.sort(key=lambda p:(p[1],-p[3]))
                self.assertEqual(self.state(),[p[:3] for p in reference])
        self.lib.reset_state();self.assertEqual(self.state(),[])

if __name__=='__main__':unittest.main()
