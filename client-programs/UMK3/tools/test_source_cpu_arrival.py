"""Execute the original post-locomotion parents, including their RNG calls."""
import ctypes,itertools,os,random,subprocess,tempfile,unittest
from pathlib import Path
from source_cpu_arrival import extracted,verify_retail,FUNCTIONS
from source_cpu_attack import extracted as attack
from test_source_cpu_attack import Input,harness
from test_source_cpu_random import State

ROOT=Path(__file__).resolve().parents[1]
PARENTS=(10,11,17,4,8)
def source_harness(data):
    text=harness(attack())
    text+='''
#include <assert.h>
#define SYSTEM_ZERO_SET 2
static WORD return_remaining;
static uint8_t short_query;
static WORD is_he_short(void){return short_query?SYSTEM_CARRY_SET:SYSTEM_CARRY_CLR;}
static void d_reaction_exit(void){chosen(UMK3_AI_REACTION_EXIT);}
static void d_crossover_kick(void){chosen(UMK3_AI_CROSSOVER_KICK);}
static WORD d_stalk_a11(WORD *remaining,short distance){
    assert((*remaining==6400&&distance==51)||(*remaining==64&&distance==51)||(*remaining==48&&distance==59));
    *remaining=return_remaining;return SYSTEM_ZERO_SET;
}
static void d_run_a11(WORD time,short distance){assert(time==64&&distance==51);}
'''
    for name in FUNCTIONS:text+=f'void {name if name=="run_in_close_hard" else "source_parent_"+name}(void);\n'
    for name,entries in data['tables'].items():
        text+='FUNC '+name+'[]={(FUNC)'+str(len(entries))+','+','.join(entries)+'};\n'
    for name,body in data['bodies'].items():text+='void '+(name if name=='run_in_close_hard' else 'source_parent_'+name)+'(void){'+body+'}\n'
    text+='''
uint8_t native_source_arrive(Umk3Random *rng,const Umk3CpuAttackInput *in,
                             uint8_t parent,uint16_t remaining,uint8_t short_result){
    input=in;random_state=rng;return_remaining=remaining;short_query=short_result;
    leaf=0;if(setjmp(escape)==0){switch(parent){
    case 10:source_parent_stalk_in_close();break;
    case 11:case 17:source_parent_run_in_close_now();break;
    case 4:source_parent_d_stalk_crossk();break;
    case 8:source_parent_d_walk_in_4_combos();break;
    }}return leaf;
}
'''
    return text

class NativeArrival(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.data=extracted();cls.tmp=tempfile.TemporaryDirectory(prefix='umk3-cpu-arrival-')
        out=Path(cls.tmp.name);source=out/'original.c';source.write_text(source_harness(cls.data))
        flags=['-fsanitize=undefined','-fno-sanitize-recover=undefined'] if os.environ.get('UMK3_CPU_RNG_SANITIZE')=='1' else []
        result=subprocess.run(['cc','-std=c99','-Wall','-Wextra','-Werror','-O2','-shared','-fPIC',*flags,
            '-I'+str(ROOT/'tools/reference'),str(source),
            *[str(ROOT/'tools/reference'/p) for p in ('cpu_arrival.c','cpu_attack.c','cpu_random.c')],
            '-o',str(out/'arrival.so')],capture_output=True,text=True)
        if result.returncode:raise RuntimeError(result.stderr)
        cls.lib=ctypes.CDLL(str(out/'arrival.so'))
        for name in ('umk3_cpu_arrive','native_source_arrive'):
            f=getattr(cls.lib,name);f.argtypes=[ctypes.POINTER(State),ctypes.POINTER(Input),ctypes.c_uint8,ctypes.c_uint16,ctypes.c_uint8];f.restype=ctypes.c_uint8
    @classmethod
    def tearDownClass(cls):cls.tmp.cleanup()
    def compare(self,state,input,parent,remaining,short):
        a=State(*state);b=State(*state)
        actual=self.lib.umk3_cpu_arrive(ctypes.byref(a),ctypes.byref(input),parent,remaining,short)
        expected=self.lib.native_source_arrive(ctypes.byref(b),ctypes.byref(input),parent,remaining,short)
        self.assertEqual((actual,bytes(a)),(expected,bytes(b)),(state,bytes(input),parent,remaining,short))
        return actual
    def test_source_weights_and_no_walk_combo_fallthrough(self):
        self.assertEqual(self.data['tables']['dtbl_ric'],['d_elbow','d_knee','d_knee','d_sweep_kick'])
        self.assertEqual(self.data['tables']['dtbl_rich'],['d_elbow','d_knee','d_slam'])
        for parent,remaining in itertools.product((4,8),(0,1,64,6400)):
            expected=20 if parent==4 and remaining else 19
            self.assertEqual(self.compare([1,2,3],Input(51,9,1,1,1,1,9),parent,remaining,1),expected)
    def test_supplied_mk3_short_query_and_policy_difference(self):
        from psx_assets import Disc
        disc=Disc(next((ROOT/'assets/ps1-data').glob('*Track 01*.bin')))
        try:evidence=verify_retail(disc.get('MK3.EXE'))
        finally:disc.file.close()
        self.assertEqual(evidence['short_query_uses'],'current process actor')
        self.assertEqual((evidence['supplied_mk3_hard_run_difficulty'],evidence['umk3_source_hard_run_difficulty']),(6,5))
    def test_all_parents_profiles_flags_and_counter_edges(self):
        r=random.Random(94202);covered=set()
        for parent,difficulty,flags,remaining in itertools.product(PARENTS,range(10),itertools.product((0,1),repeat=5),(0,1,64,6400)):
            # Irrelevant distance/corner/clock deliberately vary: stalk's
            # follow-up is direct d_attack_close, never a fresh d_attack.
            airborne,towards,kano,short,cornered=flags
            value=Input(r.randrange(260),difficulty,cornered,airborne,towards,kano,r.randrange(10))
            covered.add(self.compare([r.randrange(65536) for _ in range(3)],value,parent,remaining,short))
        self.assertEqual(covered,{1,2,3,4,5,6,7,8,9,15,16,17,19,20})
    def test_stateful_parent_rng_consumption(self):
        r=random.Random(21);state=[0x8000,0xffff,0x7fff]
        for _ in range(4096):
            value=Input(r.randrange(260),r.randrange(10),*[r.randrange(2) for _ in range(4)],r.randrange(10))
            parent=r.choice(PARENTS);remaining=r.randrange(65);short=r.randrange(2)
            a=State(*state);b=State(*state)
            self.assertEqual(self.lib.umk3_cpu_arrive(ctypes.byref(a),ctypes.byref(value),parent,remaining,short),
                             self.lib.native_source_arrive(ctypes.byref(b),ctypes.byref(value),parent,remaining,short))
            self.assertEqual(bytes(a),bytes(b));state=[a.first,a.second,a.addend]
    def test_invalid_input_keeps_random_state(self):
        for difficulty,parent in itertools.product(range(256),range(256)):
            if difficulty<10 and parent in PARENTS:continue
            a=State(1,2,3)
            self.assertEqual(self.lib.umk3_cpu_arrive(ctypes.byref(a),ctypes.byref(Input(51,difficulty,0,0,0,0,9)),parent,1,0),0)
            self.assertEqual(bytes(a),bytes(State(1,2,3)))

if __name__=='__main__':unittest.main()
