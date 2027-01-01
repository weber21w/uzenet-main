"""Original stance_setup/anirate over supplied heaps, not exporter expectations."""
import ctypes,json,os,re,struct,subprocess,tempfile,unittest
from pathlib import Path
from psx_assets import Disc,Fighter
from native_picture import asset_dir
from source_object_flags import function
from source_ground import stance_rates,idle_loop
from source_combat import CHARACTERS
ROOT=Path(__file__).resolve().parents[1]
NAMES=('KANO','SUBZERO','SONYA','LKANG','ROBO1','ROBO2','SWAT','ROBO3')
class Trace(ctypes.Structure):
    _fields_=[('poses',ctypes.c_uint32*256),('cursor',ctypes.c_uint32),('rate',ctypes.c_uint16),('count',ctypes.c_uint16)]
def harness():
    setup=function('MKGUYS.C','stance_setup')
    # Original cast-lvalues advance raw four-byte script words. uintptr_t
    # transports host addresses; it must never change that raw word stride.
    changes={
        '((ADDRESS *)current_proc->a7)+=2;':'current_proc->a7+=2*sizeof(uint32_t);',
        '((ADDRESS *)current_proc->a7)+=6;':'current_proc->a7+=6*sizeof(uint32_t);',
        '((ADDRESS *)current_proc->a7)++;':'current_proc->a7+=sizeof(uint32_t);',
        '(ADDRESS)current_proc->pa9=current_proc->a5;':'current_proc->pa9=(const uint32_t *)current_proc->a5;'}
    for old,new in changes.items():assert setup.count(old)==1;setup=setup.replace(old,new)
    text=r'''
#include <stdint.h>
#include <assert.h>
#include <string.h>
typedef uint8_t BYTE;typedef uint16_t WORD;typedef uintptr_t ADDRESS;
typedef struct {uint32_t pose;WORD ochar,oflags2;} OBJECT;
typedef struct {const uint32_t *pa9;OBJECT *pa8;ADDRESS a5,a7;struct {WORD p_action,p_anirate,p_anicount;} pdata;} PROC;
typedef struct {uint32_t poses[256],cursor;WORD rate,count;} Trace;
static PROC proc,*current_proc=&proc;static const uint32_t *heap;
#define GET_LONG(p) (*(const uint32_t *)(p))
#define ANI_END 0
#define ANI_JUMP 1
#define ANI_OCHAR_JUMP 8
#define NEVER_ANI 0x0fff
#define M_MULTIPART 2
#define ACT_STANCE 0x303
#define ANIM_TABLE1 0
#define ANIM_STANCE 0
static void get_char_ani(WORD table,WORD n){assert(table==0&&n==0);proc.pa9=heap+heap[0]/4;}
/* Raw idle_loop independently rejects every command except JUMP/picture. */
static void do_next_a9_frame(OBJECT *obj){uint32_t v=*proc.pa9++;if(v==ANI_JUMP){proc.pa9=heap+*proc.pa9/4;v=*proc.pa9++;}assert(v>15);obj->pose=v;}
static void frame_a9(OBJECT *obj){(void)obj;assert(0);}
'''
    for name,args in [('init_anirate','WORD anispeed'),('next_anirate','void')]:text+='static void '+name+'('+args+'){'+function('MKANI.C',name)+'}\n'
    text+='static void stance_setup(void){'+setup+'}\n'
    return text+r'''
void source_stance(const uint32_t *data,WORD character,uint32_t previous,WORD fields,Trace *out){
    assert(fields<=255&&character<26);OBJECT obj={0x12345678,character,M_MULTIPART};memset(&proc,0,sizeof(proc));memset(out,0,sizeof(*out));heap=data;proc.pa8=&obj;proc.pa9=heap+previous/4;
    stance_setup();out->poses[0]=obj.pose;out->cursor=(uint32_t)((const uint8_t *)proc.pa9-(const uint8_t *)heap);out->rate=proc.pdata.p_anirate;out->count=proc.pdata.p_anicount;
    for(WORD t=1;t<=fields;t++){next_anirate();out->poses[t]=obj.pose;}
}
'''
class NativeStance(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        d=Disc(next((ROOT/'assets/ps1-data').glob('*Track 01*.bin')));exe=d.get('MK3.EXE');cls.fighters=[Fighter(d.get(f'{n}/{n}.BIN'),exe) for n in NAMES];d.file.close()
        cls.tmp=tempfile.TemporaryDirectory(prefix='umk3-stance-');out=Path(cls.tmp.name);(out/'original.c').write_text(harness())
        flags=['-fsanitize=undefined','-fno-sanitize-recover=undefined'] if os.environ.get('UMK3_CPU_RNG_SANITIZE')=='1' else []
        result=subprocess.run(['cc','-std=c99','-Wall','-Wextra','-Werror','-O2','-shared','-fPIC',*flags,str(out/'original.c'),'-o',str(out/'stance.so')],capture_output=True,text=True)
        if result.returncode:raise RuntimeError(result.stderr)
        cls.lib=ctypes.CDLL(str(out/'stance.so'));cls.lib.source_stance.argtypes=[ctypes.c_void_p,ctypes.c_uint16,ctypes.c_uint32,ctypes.c_uint16,ctypes.POINTER(Trace)]
    @classmethod
    def tearDownClass(cls):cls.tmp.cleanup()
    def test_all_original_character_rates_execute_and_match_extraction(self):
        expected=(6,6,6,6,6,6,6,6,8,6,8,6,6,4,6,6,6,6,6,6,6,6,6,6,6,8)
        self.assertEqual(stance_rates(),expected)
        heap=ctypes.create_string_buffer(self.fighters[0].data)
        for character,rate in enumerate(expected):
            trace=Trace();self.lib.source_stance(heap,character,0,0,ctypes.byref(trace));self.assertEqual((trace.rate,trace.count),(rate,1),character)
    def test_retained_picture_and_two_raw_heap_cycles_all_eight_fighters(self):
        for character,f in zip(CHARACTERS,self.fighters):
            frames,loop=idle_loop(f);self.assertEqual(loop,0);rate=stance_rates()[character];fields=len(frames)*rate*2+3
            trace=Trace();self.lib.source_stance(ctypes.create_string_buffer(f.data),character,0,fields,ctypes.byref(trace))
            self.assertEqual(trace.poses[0],0x12345678)
            self.assertEqual(list(trace.poses)[1:fields+1],[frames[((t-1)//rate)%len(frames)] for t in range(1,fields+1)])
    def test_original_stance_cursor_retention_and_rate_reset(self):
        for character,f in zip(CHARACTERS,self.fighters):
            frames,_=idle_loop(f);start=f.u32(0);end=start+len(frames)*4;heap=ctypes.create_string_buffer(f.data)
            for previous in (start-4,*range(start,end+1,4),end+8):
                trace=Trace();self.lib.source_stance(heap,character,previous,1,ctypes.byref(trace));expected=previous if start<=previous<=end else start
                self.assertEqual((trace.cursor,trace.rate,trace.count),(expected,stance_rates()[character],1))
                index=(expected-start)//4;self.assertEqual(trace.poses[1],frames[index%len(frames)])
    def test_exported_eight_fighter_bank_matches_original_c_wake_pictures(self):
        out=asset_dir();ground=json.loads((out/'ground.json').read_text())['fighters'];pictures=json.loads((out/'reactions.json').read_text())['fighters'];bank=(out/'MK.DAT').read_bytes()
        for slot,(character,f) in enumerate(zip(CHARACTERS,self.fighters)):
            row=ground[slot]['states']['0'];trace=Trace();self.lib.source_stance(ctypes.create_string_buffer(f.data),character,0,row['length']*2,ctypes.byref(trace))
            self.assertEqual(row['rate'],trace.rate,(slot,'exported stance rate differs from original C'))
            ids=struct.unpack_from('<%dH'%row['length'],bank,row['offset']);self.assertEqual(list(ids),row['poses']);raw=[pictures[slot]['frames'][i] for i in ids]
            self.assertEqual(raw*2,list(trace.poses)[1:row['length']*2+1])
if __name__=='__main__':unittest.main()
