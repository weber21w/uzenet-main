"""Original backward setup/anirate versus all eight reused walking banks."""
import ctypes,json,os,subprocess,tempfile,unittest
from pathlib import Path
from psx_assets import Disc,Fighter
from native_picture import Pictures,asset_dir
from source_combat import CHARACTERS
from source_object_flags import function
ROOT=Path(__file__).resolve().parents[1]
NAMES=('KANO','SUBZERO','SONYA','LKANG','ROBO1','ROBO2','SWAT','ROBO3')
FIGHTERS=(1,2,3,5,6,4,7,8)
class Trace(ctypes.Structure):
    _fields_=[('poses',ctypes.c_uint32*181),('velocity',ctypes.c_int32),('rate',ctypes.c_uint16),('count',ctypes.c_uint16)]
def recover(fighter):
    start=fighter.u32(8);words=[]
    for n in range(128):
        v=fighter.u32(start+4*n)
        if v==1:
            assert fighter.u32(start+4*(n+1))==start
            return words
        assert v>15,('unsupported raw walk-back command',v);words.append(v)
    raise AssertionError('unterminated walk-back list')
def harness():
    text=r'''
#include <assert.h>
#include <stdint.h>
#include <string.h>
typedef uint16_t WORD;typedef int32_t LONG;
typedef struct {uint32_t pose;WORD ochar,oflags,oflags2;} OBJECT;
typedef struct {const uint32_t *pa9;OBJECT *pa8;int32_t a0,a1,a2;struct {WORD p_anirate,p_anicount;} pdata;} PROC;
typedef struct {uint32_t poses[181];int32_t velocity;WORD rate,count;} Trace;
static PROC proc,*current_proc=&proc;static const uint32_t *heap;static int32_t velocity;
#define NEVER_ANI 0x0fff
#define M_MULTIPART 2
#define M_FLIPH 1
#define ANIM_WALKB 2
#define ANI_END 0
#define GET_LONG(p) (*(p))
#define SCX(n) ((n)*80/100)
static void d_get_char_ani(WORD n){assert(n==2);proc.pa9=heap+heap[2]/4;}
static void set_x_vel(OBJECT *obj,int32_t v){assert(obj==proc.pa8);velocity=v;}
/* Every supported raw list is checked by recover: pictures and one JUMP. */
static void do_next_a9_frame(OBJECT *obj){uint32_t v=*proc.pa9++;if(v==1){proc.pa9=heap+*proc.pa9/4;v=*proc.pa9++;}assert(v>15);obj->pose=v;}
static void frame_a9(OBJECT *obj){(void)obj;assert(0);}
'''
    for f,n,result,args in [('MKGUYS.C','get_walk_info_b','LONG','void'),('MKANI.C','init_anirate','void','WORD anispeed'),('MKANI.C','next_anirate','void','void'),('MKDRONE.C','d_walkb_setup','void','void')]:
        body=function(f,n)
        if n=='get_walk_info_b':
            for old,new in [('(LONG)current_proc->a0=','current_proc->a0='),('(long)current_proc->a1=','current_proc->a1='),('(LONG)current_proc->a2=','current_proc->a2=')]:
                assert body.count(old)==1;body=body.replace(old,new)
        text+='static '+result+' '+n+'('+args+'){'+body+'}\n'
    return text+r'''
void source_backwalk(const uint32_t *data,WORD character,WORD face,WORD fields,Trace *out){
    assert(fields<=180);OBJECT obj={0x12345678,character,face?M_FLIPH:0,M_MULTIPART};
    memset(&proc,0,sizeof(proc));memset(out,0,sizeof(*out));proc.pa8=&obj;heap=data;velocity=0;
    d_walkb_setup();out->poses[0]=obj.pose;out->velocity=velocity;out->rate=proc.pdata.p_anirate;out->count=proc.pdata.p_anicount;
    for(WORD n=1;n<=fields;n++){next_anirate();out->poses[n]=obj.pose;}
}
'''
class NativeBackoffPictures(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        d=Disc(next((ROOT/'assets/ps1-data').glob('*Track 01*.bin')));exe=d.get('MK3.EXE');cls.fighters=[Fighter(d.get(f'{n}/{n}.BIN'),exe) for n in NAMES];d.file.close()
        cls.tmp=tempfile.TemporaryDirectory(prefix='umk3-backoff-');out=Path(cls.tmp.name);(out/'original.c').write_text(harness())
        flags=['-fsanitize=undefined','-fno-sanitize-recover=undefined'] if os.environ.get('UMK3_CPU_RNG_SANITIZE')=='1' else []
        r=subprocess.run(['cc','-std=c99','-Wall','-Wextra','-Werror','-O2','-shared','-fPIC',*flags,str(out/'original.c'),'-o',str(out/'backoff.so')],capture_output=True,text=True)
        if r.returncode:raise RuntimeError(r.stderr)
        cls.lib=ctypes.CDLL(str(out/'backoff.so'));cls.lib.source_backwalk.argtypes=[ctypes.c_void_p,*([ctypes.c_uint16]*3),ctypes.POINTER(Trace)]
    @classmethod
    def tearDownClass(cls):cls.tmp.cleanup()
    def test_all_raw_walk_back_lists_and_original_setup_clock(self):
        for character,f in zip(CHARACTERS,self.fighters):
            words=recover(f);heap=ctypes.create_string_buffer(f.data)
            for face in (0,1):
                trace=Trace();self.lib.source_backwalk(heap,character,face,180,ctypes.byref(trace))
                self.assertEqual((trace.velocity,trace.rate,trace.count),((0x1ccc0 if face else -0x1ccc0),5,1))
                self.assertEqual(trace.poses[0],0x12345678)
                self.assertEqual(list(trace.poses)[1:],[words[((t-1)//5)%len(words)] for t in range(1,181)])
    def test_existing_native_walk_banks_supply_exact_pictures_and_wrap(self):
        out=asset_dir();pictures=Pictures(out);art=json.loads((out/'reactions.json').read_text())['fighters']
        wraps=(45,45,45,40,45,45,45,45)
        for slot,(fighter,f) in enumerate(zip(FIGHTERS,self.fighters)):
            words=recover(f);ids=pictures.animation(fighter,2)
            self.assertEqual([art[slot]['frames'][i] for i in ids],words)
            self.assertEqual(len(words)*5,wraps[slot])
if __name__=='__main__':unittest.main()
