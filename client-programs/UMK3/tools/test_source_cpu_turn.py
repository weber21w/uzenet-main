"""Run original turnaround/anirate functions on the eight supplied raw heaps."""
import ctypes,json,os,struct,subprocess,tempfile,unittest
from pathlib import Path
from psx_assets import Disc,Fighter
from native_picture import asset_dir
from source_object_flags import function
from source_cpu_turn import contract,recover
ROOT=Path(__file__).resolve().parents[1]
NAMES=('KANO','SUBZERO','SONYA','LKANG','ROBO1','ROBO2','SWAT','ROBO3')
class Trace(ctypes.Structure):
    _fields_=[('poses',ctypes.c_uint32*5),('faces',ctypes.c_uint16*5),('checks',ctypes.c_uint16*5),('time',ctypes.c_uint16),('count',ctypes.c_uint16),('stopped',ctypes.c_uint16),('exited',ctypes.c_uint16),('pose',ctypes.c_uint32),('face',ctypes.c_uint16)]
def harness():
    text=r'''
#include <assert.h>
#include <stdint.h>
#include <string.h>
#include <setjmp.h>
typedef uint16_t WORD;
typedef struct {uint32_t pose;WORD face,oflags2;} OBJECT;
typedef struct {const uint32_t *pa9;OBJECT *pa8;struct {WORD p_anirate,p_anicount;} pdata;} PROC;
typedef struct {uint32_t poses[5];WORD faces[5],checks[5],time,count,stopped,exited;uint32_t pose;WORD face;} Trace;
static PROC proc,*current_proc=&proc;
static const uint32_t *heap;
static Trace *trace;
static WORD facing,interrupt;
static jmp_buf escape;
#define NEVER_ANI 0x0fff
#define M_MULTIPART 2
#define ANI_END 0
#define ANIM_TURN 3
#define SYSTEM_CARRY_SET 0x8000
#define GET_LONG(p) (*(p))
#define d_retp return
static WORD am_i_facing_him(void){return facing?SYSTEM_CARRY_SET:0;}
static void d_stop_me(OBJECT *obj){assert(obj==proc.pa8);trace->stopped++;}
static void d_get_char_ani(WORD n){assert(n==3);proc.pa9=heap+heap[n]/4;}
/* The raw scripts are asserted by recover(): only picture and FLIP commands.
 * Decode that restricted transport here; all sleeps/counts/exit tests below
 * execute the original C functions unchanged. */
static void do_next_a9_frame(OBJECT *obj){
    uint32_t v=*proc.pa9++;
    if(v==2){obj->face^=1;v=*proc.pa9++;}
    assert(v>15);obj->pose=v;
}
static void frame_a9(OBJECT *obj){(void)obj;assert(0);}
static void process_sleep(WORD n){assert(n==1&&trace->time<5);trace->poses[trace->time]=proc.pa8->pose;trace->faces[trace->time++]=proc.pa8->face;}
static void d_beware(void){assert(trace->count<5);trace->checks[trace->count++]=trace->time;if(interrupt==trace->count)longjmp(escape,1);}
static void d_reaction_exit(void){trace->exited++;}
'''
    for file,name,args in [('MKANI.C','init_anirate','WORD anispeed'),('MKANI.C','next_anirate','void'),('MKDRONE.C','d_turnaround_jsrp','void'),('MKDRONE.C','d_turnaround','void')]:
        text+='static void '+name+'('+args+'){'+function(file,name)+'}\n'
    return text+r'''
void source_turn(const uint32_t *data,WORD initial_face,WORD already_facing,WORD handoff,Trace *out){
    OBJECT obj={0x12345678,initial_face,M_MULTIPART};memset(out,0,sizeof(*out));memset(&proc,0,sizeof(proc));proc.pa8=&obj;
    heap=data;trace=out;facing=already_facing;interrupt=handoff;
    if(setjmp(escape)==0)d_turnaround();out->pose=obj.pose;out->face=obj.face;
}
'''
class NativeTurn(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        contract();d=Disc(next((ROOT/'assets/ps1-data').glob('*Track 01*.bin')));exe=d.get('MK3.EXE');cls.fighters=[Fighter(d.get(f'{n}/{n}.BIN'),exe) for n in NAMES];d.file.close()
        cls.tmp=tempfile.TemporaryDirectory(prefix='umk3-turn-');out=Path(cls.tmp.name);(out/'original.c').write_text(harness())
        flags=['-fsanitize=undefined','-fno-sanitize-recover=undefined'] if os.environ.get('UMK3_CPU_RNG_SANITIZE')=='1' else []
        r=subprocess.run(['cc','-std=c99','-Wall','-Wextra','-Werror','-Wno-misleading-indentation','-O2','-shared','-fPIC',*flags,str(out/'original.c'),'-o',str(out/'turn.so')],capture_output=True,text=True)
        if r.returncode:raise RuntimeError(r.stderr)
        cls.lib=ctypes.CDLL(str(out/'turn.so'));cls.lib.source_turn.argtypes=[ctypes.c_void_p,*([ctypes.c_uint16]*3),ctypes.POINTER(Trace)]
    @classmethod
    def tearDownClass(cls):cls.tmp.cleanup()
    def test_raw_source_clock_facing_and_every_beware_transfer(self):
        for slot,f in enumerate(self.fighters):
            plan=recover(f);heap=ctypes.create_string_buffer(f.data)
            for face in (0,1):
              for handoff in range(6):
                trace=Trace();self.lib.source_turn(heap,face,0,handoff,ctypes.byref(trace));end=handoff or 5
                poses=[0x12345678,*[r['pose'] for r in plan['displayed']]]
                self.assertEqual((trace.time,trace.count,trace.stopped,trace.exited),(end,end,1,int(not handoff)),(slot,face,handoff))
                self.assertEqual(list(trace.poses)[:end],poses[:end]);self.assertEqual(list(trace.faces)[:end],[face]*end)
                self.assertEqual(list(trace.checks)[:end],list(range(1,end+1)))
                self.assertEqual((trace.pose,trace.face),(poses[end-1],face) if handoff else (plan['return_picture'],face^1))
    def test_already_facing_returns_without_stop_sleep_or_animation(self):
        for f in self.fighters:
          for face in (0,1):
            trace=Trace();self.lib.source_turn(ctypes.create_string_buffer(f.data),face,1,0,ctypes.byref(trace))
            self.assertEqual((trace.time,trace.count,trace.stopped,trace.exited,trace.pose,trace.face),(0,0,0,1,0x12345678,face))
    def test_existing_human_turn_bank_supplies_exact_cpu_pictures(self):
        out=asset_dir();ground=json.loads((out/'ground.json').read_text())['fighters'];pictures=json.loads((out/'reactions.json').read_text())['fighters'];bank=(out/'MK.DAT').read_bytes()
        for slot,f in enumerate(self.fighters):
            plan=recover(f);row=ground[slot]['states']['8'];self.assertEqual((row['length'],row['rate']),(6,2))
            ids=struct.unpack_from('<6H',bank,row['offset']);self.assertEqual(list(ids),row['poses'])
            decoded=[(pictures[slot]['frames'][n&0x7fff],n>>15) for n in ids]
            a,b,_,_,_=plan['raw_words'];self.assertEqual(decoded,[(a,0),(a,0),(b,0),(b,0),(a,1),(a,1)])
if __name__=='__main__':unittest.main()
