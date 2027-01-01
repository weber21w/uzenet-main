"""Execute d_backup_jsrp on raw heaps; verify existing reverse-duck rows."""
import ctypes,json,os,struct,subprocess,tempfile,unittest
from pathlib import Path
from psx_assets import Disc,Fighter
from native_picture import asset_dir
from source_object_flags import function
from source_cpu_entry import backup
ROOT=Path(__file__).resolve().parents[1]
NAMES=('KANO','SUBZERO','SONYA','LKANG','ROBO1','ROBO2','SWAT','ROBO3')
class Trace(ctypes.Structure):
    _fields_=[('poses',ctypes.c_uint32*8),('checks',ctypes.c_uint16*2),('time',ctypes.c_uint16),('count',ctypes.c_uint16),('action',ctypes.c_uint16)]
def harness():
    body=function('MKDRONE.C','d_backup_jsrp')
    # Old compiler cast-lvalues are expressed as byte offsets into the same
    # 32-bit heap, never native host pointers. Each adaptation is asserted.
    changes={'((ADDRESS *)current_proc->pa9)+=2;':('current_proc->pa9+=8;',1),
             '((ADDRESS *)current_proc->pa9)++;':('current_proc->pa9+=4;',1),
             '(ADDRESS)current_proc->pa9=current_proc->a10;':('current_proc->pa9=current_proc->a10;',2)}
    for old,(new,n) in changes.items():assert body.count(old)==n;body=body.replace(old,new)
    text=r'''
#include <assert.h>
#include <stdint.h>
#include <string.h>
#include <setjmp.h>
typedef uint32_t ADDRESS;
typedef struct {uint32_t pose;} OBJECT;
typedef struct {uint32_t pa9,a10;OBJECT *pa8;struct {uint16_t p_action;} pdata;} PROC;
static PROC proc,*current_proc=&proc;
typedef struct {uint32_t poses[8];uint16_t checks[2],time,count,action;} Trace;
static Trace *trace;
static const uint32_t *heap;
static uint8_t interrupt;
static jmp_buf escape;
#define ACT_BACKUP 0x301
#define ANIM_DUCK 4
#define d_retp return
static void d_get_char_ani(uint16_t n){proc.pa9=heap[n];}
static void d_do_next_a9_frame(OBJECT *obj){uint32_t v=heap[proc.pa9/4];proc.pa9+=4;assert(v>15);obj->pose=v;}
static void process_sleep(uint16_t n){assert(n==2&&trace->time+n<=8);while(n--)trace->poses[trace->time++]=proc.pa8->pose;}
static void d_beware(void){assert(trace->count<2);trace->checks[trace->count++]=trace->time;if(interrupt==trace->count)longjmp(escape,1);}
'''
    return text+'static void original_backup(void){'+body+r'''}
void source_backup(const uint32_t *data,uint8_t handoff,Trace *out){
    OBJECT obj={0};memset(out,0,sizeof(*out));proc.pa8=&obj;heap=data;trace=out;interrupt=handoff;
    if(setjmp(escape)==0)original_backup();out->action=proc.pdata.p_action;
}
'''
class NativeBackup(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        d=Disc(next((ROOT/'assets/ps1-data').glob('*Track 01*.bin')));exe=d.get('MK3.EXE');cls.fighters=[Fighter(d.get(f'{n}/{n}.BIN'),exe) for n in NAMES];d.file.close()
        cls.tmp=tempfile.TemporaryDirectory(prefix='umk3-backup-');out=Path(cls.tmp.name);(out/'original.c').write_text(harness())
        flags=['-fsanitize=undefined','-fno-sanitize-recover=undefined'] if os.environ.get('UMK3_CPU_RNG_SANITIZE')=='1' else []
        r=subprocess.run(['cc','-std=c99','-Wall','-Wextra','-Werror','-Wno-misleading-indentation','-O2','-shared','-fPIC',*flags,str(out/'original.c'),'-o',str(out/'backup.so')],capture_output=True,text=True)
        if r.returncode:raise RuntimeError(r.stderr)
        cls.lib=ctypes.CDLL(str(out/'backup.so'));cls.lib.source_backup.argtypes=[ctypes.c_void_p,ctypes.c_uint8,ctypes.POINTER(Trace)]
    @classmethod
    def tearDownClass(cls):cls.tmp.cleanup()
    def test_raw_source_pictures_sleep_times_and_both_beware_transfers(self):
        for slot,f in enumerate(self.fighters):
            plan=backup(f);heap=ctypes.create_string_buffer(f.data)
            for handoff in (0,1,2):
                trace=Trace();self.lib.source_backup(heap,handoff,ctypes.byref(trace));end=6 if not handoff else handoff*2
                self.assertEqual(trace.time,end,(slot,handoff));self.assertEqual(list(trace.poses)[:end],plan['poses'][:end],(slot,handoff))
                self.assertEqual(list(trace.checks)[:trace.count],[2,4][:handoff if handoff else 2]);self.assertEqual(trace.action,0x301)
    def test_existing_rise_bank_is_exact_for_all_supported_fighters(self):
        out=asset_dir();ground=json.loads((out/'ground.json').read_text())['fighters'];pictures=json.loads((out/'reactions.json').read_text())['fighters'];bank=(out/'MK.DAT').read_bytes()
        for slot,f in enumerate(self.fighters):
            row=ground[slot]['states']['5'];self.assertEqual((row['length'],row['rate']),(6,2))
            ids=struct.unpack_from('<6H',bank,row['offset']);self.assertEqual(list(ids),row['poses'])
            self.assertEqual([pictures[slot]['frames'][n] for n in ids],backup(f)['poses'])
if __name__=='__main__':unittest.main()
