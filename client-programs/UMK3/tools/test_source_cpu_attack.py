"""Compare portable decisions with extracted, executed MKDRONE function bodies."""
import ctypes,itertools,os,random,subprocess,tempfile,unittest
from pathlib import Path
from source_cpu_attack import extracted,FUNCTIONS,ACTIONS
from test_source_cpu_random import State
ROOT=Path(__file__).resolve().parents[1]
class Input(ctypes.Structure):
    _fields_=[('distance',ctypes.c_uint16)]+[(n,ctypes.c_uint8) for n in ('difficulty','cornered','opponent_airborne','towards','kano_charging','clock_tens')]
def harness(data):
    text='''#include <setjmp.h>
#include "cpu_attack.h"
typedef uint16_t WORD;
typedef void (*FUNC)(void);
static const Umk3CpuAttackInput *input;
static Umk3Random *random_state;
static struct {uint32_t a3;} process;
#define current_proc (&process)
#define diff (input->difficulty)
#define clk_tens (input->clock_tens)
#define d_get_x_dist (input->distance)
#define SCX(x) ((long)((float)80/100*(long)(x)))
#define SYSTEM_CARRY_SET 0x8000
#define SYSTEM_CARRY_CLR 0x4000
#define q_no return SYSTEM_CARRY_CLR
#define d_rets return
#define stack_jump(f) do {f();return;} while(0)
static jmp_buf escape;
static uint8_t leaf;
static void chosen(uint8_t action){leaf=action;longjmp(escape,1);}
static WORD randper(WORD p){return umk3_randper(random_state,p)?SYSTEM_CARRY_SET:SYSTEM_CARRY_CLR;}
static WORD ask_mr_diff(const WORD *p){return randper(p[diff]);}
static WORD q_am_i_cornered(void){return input->cornered?SYSTEM_CARRY_SET:SYSTEM_CARRY_CLR;}
static WORD is_he_airborn(void){return input->opponent_airborne?SYSTEM_CARRY_SET:SYSTEM_CARRY_CLR;}
static WORD is_towards_me(void){return input->towards?SYSTEM_CARRY_SET:SYSTEM_CARRY_CLR;}
static WORD q_is_kano_charging(void){return input->kano_charging?SYSTEM_CARRY_SET:SYSTEM_CARRY_CLR;}
static void d_retreat_a11(WORD time,short threshold){(void)time;(void)threshold;chosen(UMK3_AI_ZONE_RETREAT);}
static void drone_zone(void){chosen(UMK3_AI_ZONE_RETREAT);}
static void random_do(FUNC *table){table[umk3_randu(random_state,(uint32_t)(uintptr_t)table[0])]();}
'''
    for name in FUNCTIONS:text+=('WORD' if name=='q_airborn_counter' else 'void')+' '+name+'(void);\n'
    for name,action in ACTIONS.items():text+=f'void {name}(void){{chosen({action});}}\n'
    for name,entries in data['tables'].items():text+='FUNC '+name+'[]={(FUNC)'+str(len(entries))+','+','.join(entries)+'};\n'
    for name,values in data['odds'].items():text+='WORD '+name+'[]={'+','.join(map(str,values))+'};\n'
    for name,body in data['bodies'].items():text+=('WORD' if name=='q_airborn_counter' else 'void')+' '+name+'(void){'+body+'}\n'
    return text+'''uint8_t native_source_attack(Umk3Random *rng,const Umk3CpuAttackInput *in){
input=in;random_state=rng;leaf=0;if(setjmp(escape)==0)d_attack();return leaf;
}
'''
class NativeAttack(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.data=extracted();cls.tmp=tempfile.TemporaryDirectory(prefix='umk3-native-attack-');out=Path(cls.tmp.name)
        original=out/'native_source.c';original.write_text(harness(cls.data));library=out/'attack.so'
        flags=['-fsanitize=undefined','-fno-sanitize-recover=undefined'] if os.environ.get('UMK3_CPU_RNG_SANITIZE')=='1' else []
        subprocess.run(['cc','-std=c99','-Wall','-Wextra','-Werror','-O2','-shared','-fPIC',*flags,'-I'+str(ROOT/'tools/reference'),str(original),str(ROOT/'tools/reference/cpu_attack.c'),str(ROOT/'tools/reference/cpu_random.c'),'-o',str(library)],check=True,capture_output=True)
        cls.lib=ctypes.CDLL(str(library))
        for name in ('umk3_cpu_attack','native_source_attack'):
            f=getattr(cls.lib,name);f.argtypes=[ctypes.POINTER(State),ctypes.POINTER(Input)];f.restype=ctypes.c_uint8
    @classmethod
    def tearDownClass(cls):cls.tmp.cleanup()
    def compare(self,initial,input):
        a=State(*initial);b=State(*initial)
        actual=self.lib.umk3_cpu_attack(ctypes.byref(a),ctypes.byref(input));expected=self.lib.native_source_attack(ctypes.byref(b),ctypes.byref(input))
        self.assertEqual((actual,bytes(a)),(expected,bytes(b)),(initial,bytes(input)));return actual
    def test_extracted_menu_weights_and_integer_native_thresholds(self):
        self.assertEqual(self.data['thresholds'],[55,96,192])
        self.assertEqual(self.data['tables']['dtbl_avf'],['d_fflip_jump','run_in_close','run_in_close','d_zap'])
        self.assertEqual(self.data['tables']['dtbl_avfh'],['d_fflip_jump','run_in_close','run_in_close'])
    def test_all_distance_edges_profiles_and_snapshot_flags(self):
        r=random.Random(94201);covered=set()
        for distance,difficulty,flags,clock in itertools.product((0,54,55,56,95,96,97,191,192,193,65535),range(10),itertools.product((0,1),repeat=4),(3,4)):
            input=Input(distance,difficulty,*flags,clock)
            for n in range(2):covered.add(self.compare([r.randrange(65536) for _ in range(3)],input))
        self.assertEqual(covered,set(range(1,19)))
    def test_stateful_queries_preserve_random_consumption(self):
        r=random.Random(3);state=[0x8000,0xffff,0x7fff]
        for step in range(4096):
            input=Input(r.randrange(260),r.randrange(10),*[r.randrange(2) for _ in range(4)],r.randrange(10))
            a=State(*state);b=State(*state)
            self.assertEqual(self.lib.umk3_cpu_attack(ctypes.byref(a),ctypes.byref(input)),self.lib.native_source_attack(ctypes.byref(b),ctypes.byref(input)))
            self.assertEqual(bytes(a),bytes(b));state=[a.first,a.second,a.addend]
    def test_invalid_profile_does_not_touch_random_state(self):
        for difficulty in range(10,256):
            a=State(1,2,3);self.assertEqual(self.lib.umk3_cpu_attack(ctypes.byref(a),ctypes.byref(Input(100,difficulty,0,0,0,0,9))),0);self.assertEqual(bytes(a),bytes(State(1,2,3)))
if __name__=='__main__':unittest.main()
