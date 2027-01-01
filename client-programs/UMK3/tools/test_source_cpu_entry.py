"""Execute original drone_entry and hangout checks; compare event order/RNG."""
import ctypes,itertools,os,random,subprocess,tempfile,unittest
from pathlib import Path
from source_object_flags import function
from test_source_cpu_random import State
from source_cpu_entry import contract
ROOT=Path(__file__).resolve().parents[1]
def harness():
    text=r'''
#include <setjmp.h>
#include <assert.h>
#include <string.h>
#include "cpu_entry.h"
typedef uint16_t WORD;
typedef void (*FUNC)(void);
typedef struct {WORD d_prop;FUNC d_routine;} DCHANCE;
static uint8_t flags,events[32],length,hangout_chosen,diff,dv_hangout;
static uint16_t duration;
static Umk3Random *random_state;
static jmp_buf escape;
#define POLLING
#define SYSTEM_CARRY_SET 0x8000
#define SYSTEM_CARRY_CLR 0x4000
#define d_rets return
#define stack_jump(f) do {f();return;} while(0)
static void emit(uint8_t n){assert(length<32);events[length++]=n;}
static void transfer(uint8_t n){emit(n);longjmp(escape,1);}
static void d_to_normal(void){emit(UMK3_ENTRY_NORMAL);}
static void check_winner_status(void){emit(UMK3_ENTRY_WINNER);if(flags&1)longjmp(escape,1);}
static void d_beware(void){emit(UMK3_ENTRY_BEWARE);if(flags&2)longjmp(escape,1);}
static void stance_setup(void){emit(UMK3_ENTRY_STANCE);}
static WORD am_i_facing_him(void){emit(UMK3_ENTRY_FACING);return flags&4?SYSTEM_CARRY_SET:SYSTEM_CARRY_CLR;}
static void boss_branch(WORD n){assert(n==0x10);emit(UMK3_ENTRY_BOSS);if(flags&8)longjmp(escape,1);}
static WORD am_i_short(void){emit(UMK3_ENTRY_SHORT);return flags&16?SYSTEM_CARRY_SET:SYSTEM_CARRY_CLR;}
static void d_backup_jsrp(void){emit(UMK3_ENTRY_BACKUP);if(flags&128)longjmp(escape,1);}
static void hangout_check(void){emit(UMK3_ENTRY_HANGOUT_CHECK);if(flags&32)transfer(UMK3_ENTRY_HANGOUT);}
static WORD q_is_he_reacting(void){emit(UMK3_ENTRY_REACTING);return flags&64?SYSTEM_CARRY_SET:SYSTEM_CARRY_CLR;}
static void d_turnaround(void){transfer(UMK3_ENTRY_TURN);}
static void d_wait_finish_react(void){transfer(UMK3_ENTRY_WAIT);}
static void d_attack(void){transfer(UMK3_ENTRY_ATTACK);}
'''
    text+='static void original_entry(void){'+function('MKDRONE.C','drone_entry')+'}\n'
    text+=r'''
uint8_t source_entry(uint8_t f,uint8_t *out){flags=f;length=0;if(setjmp(escape)==0)original_entry();memcpy(out,events,length);return length;}
static WORD randper(WORD p){return umk3_randper(random_state,p)?SYSTEM_CARRY_SET:SYSTEM_CARRY_CLR;}
static void chosen_hangout(void){hangout_chosen=1;}
static DCHANCE c_hc={200,chosen_hangout};
'''
    text+='static void chance_do(DCHANCE *pa0){'+function('MKDRONE.C','chance_do')+'}\n'
    text+='static void original_hangout_check(void){'+function('MKDRONE.C','hangout_check')+'}\n'
    text+=r'''
uint8_t source_hangout_check(Umk3Random *rng,uint8_t difficulty,uint8_t remaining){random_state=rng;diff=difficulty;dv_hangout=remaining;hangout_chosen=0;original_hangout_check();return hangout_chosen;}
#define randu_minimum(a,b) ((b)+umk3_randu(random_state,(a))-1)
static void d_stance_pause(WORD n){duration=n;}
static void d_reaction_exit(void){}
'''
    text+='static void original_hangout(void){'+function('MKDRONE.C','d_hang_out')+'}\n'
    return text+r'''
uint16_t source_hangout_duration(Umk3Random *rng,uint8_t remaining){random_state=rng;dv_hangout=remaining;original_hangout();assert(dv_hangout==remaining-1);return duration;}
'''

class NativeEntry(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.tmp=tempfile.TemporaryDirectory(prefix='umk3-entry-');out=Path(cls.tmp.name);(out/'original.c').write_text(harness())
        flags=['-fsanitize=undefined','-fno-sanitize-recover=undefined'] if os.environ.get('UMK3_CPU_RNG_SANITIZE')=='1' else []
        r=subprocess.run(['cc','-std=c99','-Wall','-Wextra','-Werror','-O2','-shared','-fPIC',*flags,'-I'+str(ROOT/'tools/reference'),str(out/'original.c'),str(ROOT/'tools/reference/cpu_entry.c'),str(ROOT/'tools/reference/cpu_random.c'),'-o',str(out/'entry.so')],capture_output=True,text=True)
        if r.returncode:raise RuntimeError(r.stderr)
        cls.lib=ctypes.CDLL(str(out/'entry.so'))
        cls.lib.source_entry.argtypes=[ctypes.c_uint8,ctypes.c_void_p];cls.lib.source_entry.restype=ctypes.c_uint8
        cls.lib.umk3_cpu_entry_next.argtypes=[ctypes.c_uint8]*2;cls.lib.umk3_cpu_entry_next.restype=ctypes.c_uint8
        for n in ('source_hangout_check','umk3_cpu_hangout_check'):
            f=getattr(cls.lib,n);f.argtypes=[ctypes.POINTER(State),ctypes.c_uint8,ctypes.c_uint8];f.restype=ctypes.c_uint8
        cls.lib.source_hangout_duration.argtypes=[ctypes.POINTER(State),ctypes.c_uint8];cls.lib.source_hangout_duration.restype=ctypes.c_uint16
        cls.lib.umk3_cpu_hangout_duration.argtypes=[ctypes.POINTER(State)];cls.lib.umk3_cpu_hangout_duration.restype=ctypes.c_uint8
    @classmethod
    def tearDownClass(cls):cls.tmp.cleanup()
    def test_source_tables_and_picture_retention_contract(self):
        self.assertEqual(contract()['ground_punch_reaction_action'],'0x509')
    def test_all_predicates_and_nonreturning_transfers_match_original_call_order(self):
        bits={2:1,3:2,5:4,6:8,7:16,8:128,9:32,10:64}
        for flags in range(256):
            out=(ctypes.c_uint8*32)();n=self.lib.source_entry(flags,out);actual=[];event=1
            while event:
                actual.append(event);event=self.lib.umk3_cpu_entry_next(event,bool(flags&bits.get(event,0)))
            self.assertEqual(actual,list(out)[:n],flags)
    def test_hangout_short_circuit_and_native_rng_state(self):
        r=random.Random(0x554d4b33)
        for _ in range(100):
            initial=[r.randrange(65536) for _ in range(3)]
            for diff,count in itertools.product((*range(10),255),(0,1,2)):
                a=State(*initial);b=State(*initial)
                got=self.lib.umk3_cpu_hangout_check(ctypes.byref(a),diff,count);expected=self.lib.source_hangout_check(ctypes.byref(b),diff,count)
                self.assertEqual((got,bytes(a)),(expected,bytes(b)),(initial,diff,count))
                if diff>4 or not count:self.assertEqual(bytes(a),bytes(State(*initial)))
    def test_hangout_duration_range_and_rng_follow_source(self):
        r=random.Random(175);seen=set()
        for _ in range(2048):
            initial=[r.randrange(65536) for _ in range(3)];a=State(*initial);b=State(*initial)
            got=self.lib.umk3_cpu_hangout_duration(ctypes.byref(a));expected=self.lib.source_hangout_duration(ctypes.byref(b),1+(_&1))
            self.assertEqual((got,bytes(a)),(expected,bytes(b)));self.assertTrue(48<=got<=175);seen.add(got)
        self.assertEqual(seen,set(range(48,176)))

if __name__=='__main__':unittest.main()
