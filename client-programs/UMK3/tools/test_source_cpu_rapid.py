"""Field traces versus original drone_rfp/mframew on supplied heap bytes."""
import ctypes,json,os,struct,subprocess,tempfile,unittest
from pathlib import Path
from psx_assets import Disc,Fighter
from source_object_flags import function
from source_cpu_rapid import recover,source_contract,verify_retail
from native_picture import asset_dir
ROOT=Path(__file__).resolve().parents[1]
NAMES=('KANO','SUBZERO','SONYA','LKANG','ROBO1','ROBO2','SWAT','ROBO3')

class Rapid(ctypes.Structure):
    _fields_=[(n,ctypes.c_uint8) for n in ('phase','remaining','variant','age')]
class Trace(ctypes.Structure):
    _fields_=[('poses',ctypes.c_uint32*96),('check_poses',ctypes.c_uint32*7),
              ('checks',ctypes.c_uint16*7),('strikes',ctypes.c_uint16*7),
              ('time',ctypes.c_uint16),('count',ctypes.c_uint16)]

def harness():
    # Glue executes raw heap commands. Only END/JUMP/picture are accepted;
    # recover() independently rejects any other commands in these scripts.
    text=r'''
#include <assert.h>
#include <stdint.h>
#include <string.h>
#include "cpu_rapid.h"
typedef uint16_t WORD;
typedef struct {uint32_t pose;} OBJECT;
typedef struct {OBJECT *pa8;uint32_t cursor;struct {WORD p_anirate;} pdata;} PROC;
static PROC proc,*current_proc=&proc;
static const uint32_t *heap;
static uint8_t mask;
typedef struct {uint32_t poses[96],check_poses[7];uint16_t checks[7],strikes[7],time,count;} Trace;
static Trace *trace;
#define SYSTEM_ZERO_MASK 2
#define SYSTEM_ZERO_SET 2
#define SYSTEM_CARRY_MASK 0xc000
#define SYSTEM_CARRY_CLR 0x4000
#define SYSTEM_CARRY_SET 0x8000
#define d_retp return
static void process_sleep(WORD n){assert(n&&trace->time+n<96);while(n--)trace->poses[trace->time++]=proc.pa8->pose;}
static WORD do_next_a9_frame(OBJECT *obj){
    for(unsigned n=0;n<32;n++){
        uint32_t v=heap[proc.cursor/4];proc.cursor+=4;
        if(!v)return SYSTEM_ZERO_SET;
        if(v==1){proc.cursor=heap[proc.cursor/4];continue;}
        assert(v>15);obj->pose=v;return SYSTEM_CARRY_CLR;
    }assert(0);return 0;
}
static void init_special(OBJECT *obj){assert(obj==proc.pa8);}
static void d_get_char_ani(WORD animation){proc.cursor=heap[animation];}
static void find_part2(void){while(heap[proc.cursor/4])proc.cursor+=4;proc.cursor+=4;}
static void find_ani_part2(WORD animation){d_get_char_ani(animation);find_part2();}
static WORD strike_check_a0(OBJECT *obj,WORD strike){
    assert(obj==proc.pa8&&trace->count<7);unsigned n=trace->count++;
    trace->checks[n]=trace->time;trace->strikes[n]=strike;trace->check_poses[n]=obj->pose;
    return mask&(1<<n)?SYSTEM_CARRY_SET:SYSTEM_CARRY_CLR;
}
'''
    text+='static void mframew(WORD sleeptime){'+function('MKANI.C','mframew')+'}\n'
    text+='static void drone_rfp(WORD pa0,WORD pa1,WORD pa2,WORD pa9){'+function('MKDRONE.C','drone_rfp')+'}\n'
    return text+r'''
void original_rapid(const uint32_t *data,uint8_t low,uint8_t hits,Trace *out){
    OBJECT obj={0};memset(out,0,sizeof(*out));proc.pa8=&obj;heap=data;trace=out;mask=hits;
    drone_rfp(7,2,low?3:2,low?15:14);
}
'''

class NativeRapid(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        d=Disc(next((ROOT/'assets/ps1-data').glob('*Track 01*.bin')))
        cls.exe=d.get('MK3.EXE');cls.fighters=[Fighter(d.get(f'{n}/{n}.BIN'),cls.exe) for n in NAMES];d.file.close()
        cls.plans=[recover(f) for f in cls.fighters]
        cls.tmp=tempfile.TemporaryDirectory(prefix='umk3-rapid-');out=Path(cls.tmp.name)
        (out/'original.c').write_text(harness())
        flags=['-fsanitize=undefined','-fno-sanitize-recover=undefined'] if os.environ.get('UMK3_CPU_RNG_SANITIZE')=='1' else []
        result=subprocess.run(['cc','-std=c99','-Wall','-Wextra','-Werror','-O2','-shared','-fPIC',*flags,
            '-I'+str(ROOT/'tools/reference'),str(out/'original.c'),str(ROOT/'tools/reference/cpu_rapid.c'),'-o',str(out/'rapid.so')],capture_output=True,text=True)
        if result.returncode:raise RuntimeError(result.stderr)
        cls.lib=ctypes.CDLL(str(out/'rapid.so'))
        cls.lib.original_rapid.argtypes=[ctypes.c_void_p,ctypes.c_uint8,ctypes.c_uint8,ctypes.POINTER(Trace)]
        cls.lib.umk3_cpu_rapid_begin.argtypes=[ctypes.POINTER(Rapid),ctypes.c_uint8]
        cls.lib.umk3_cpu_rapid_wake.argtypes=[ctypes.POINTER(Rapid)];cls.lib.umk3_cpu_rapid_wake.restype=ctypes.c_uint8
        cls.lib.umk3_cpu_rapid_contact.argtypes=[ctypes.POINTER(Rapid),ctypes.c_uint8]
        cls.lib.umk3_cpu_rapid_frame.argtypes=[ctypes.POINTER(Rapid)];cls.lib.umk3_cpu_rapid_frame.restype=ctypes.c_uint8
        cls.punches=json.loads((asset_dir()/'punches.json').read_text())['fighters']
    @classmethod
    def tearDownClass(cls):cls.tmp.cleanup()
    def test_source_and_supplied_executable_contract(self):
        self.assertEqual(source_contract()['first_check_field'],9)
        self.assertEqual(verify_retail(self.exe)['executable'],'SCUS_94201')
    def test_all_contact_masks_all_fighters_against_executed_original(self):
        # 2,048 traces. Block vs hit is intentionally the same CarrySet here;
        # actual collision, reaction, sound and process dispatch are game gates.
        for slot,fighter in enumerate(self.fighters):
          data=ctypes.create_string_buffer(fighter.data)
          for low in (0,1):
            for hits in range(128):
              expected=Trace();self.lib.original_rapid(data,low,hits,ctypes.byref(expected))
              p=Rapid();self.lib.umk3_cpu_rapid_begin(ctypes.byref(p),low)
              poses=[];checks=[];checkposes=[];t=0
              while True:
                if t and self.lib.umk3_cpu_rapid_wake(ctypes.byref(p)):break
                programs=self.punches[slot]['programs']
                if p.phase==1 and p.age==9:
                    checks.append(t);checkposes.append(programs[p.variant]['poses'][8])
                    self.lib.umk3_cpu_rapid_contact(ctypes.byref(p),bool(hits&(1<<(len(checks)-1))))
                age=self.lib.umk3_cpu_rapid_frame(ctypes.byref(p))
                poses.append(programs[p.variant]['poses'][age]);t+=1
                self.assertLess(t,96)
              key=(slot,low,hits)
              self.assertEqual((t,poses),(expected.time,list(expected.poses)[:expected.time]),key)
              self.assertEqual(checks,list(expected.checks)[:expected.count],key)
              self.assertEqual(checkposes,list(expected.check_poses)[:expected.count],key)
              self.assertEqual([3 if low else 2]*len(checks),list(expected.strikes)[:expected.count],key)
              self.assertEqual(p.remaining,7-len(checks)+(not(hits&(1<<(len(checks)-1)))),key)
    def test_existing_bank_rows_match_raw_heap_picture_ids(self):
        out=asset_dir();bank=(out/'MK.DAT').read_bytes();meta=json.loads((out/'reactions.json').read_text())
        import re
        header=(out/'psx_assets.h').read_text()
        table=int(re.search(r'#define PSX_OWN_TABLE (\d+)',header)[1])
        for slot,programs in enumerate(self.punches):
            address=struct.unpack_from('<I',bank,table+(slot*16+3)*4)[0]
            for variant in range(6):
                for age,raw_pose in enumerate(programs['programs'][variant]['poses']):
                    image=struct.unpack_from('<H',bank,address+variant*36+age*2)[0]
                    self.assertEqual(meta['fighters'][slot]['frames'][image&0x7fff],raw_pose,(slot,variant,age))

if __name__=='__main__':unittest.main()
