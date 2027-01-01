"""First primitive dispatch versus executed original MKDRONE C bodies."""
import ctypes,itertools,os,subprocess,tempfile,unittest
from pathlib import Path
from source_object_flags import function

ROOT=Path(__file__).resolve().parents[1]
def harness():
    text='''#include <setjmp.h>
#include "cpu_ordinary.h"
#define SYSTEM_CARRY_SET 0x8000
#define SYSTEM_CARRY_CLR 0x4000
#define stack_jump(f) do {f();return;} while(0)
static uint8_t air,short_result,boss,result;
static jmp_buf escape;
static void chosen(uint8_t n){result=n;longjmp(escape,1);}
static uint16_t q_is_he_airborn(void){return air?SYSTEM_CARRY_SET:SYSTEM_CARRY_CLR;}
static uint16_t q_is_he_a_boss(void){return boss?SYSTEM_CARRY_SET:SYSTEM_CARRY_CLR;}
static uint16_t is_he_short(void){return short_result?SYSTEM_CARRY_SET:SYSTEM_CARRY_CLR;}
static void d_rapid_lo(void){chosen(UMK3_AI_RAPID_LOW);}
static void d_rapid_hi(void){chosen(UMK3_AI_RAPID_HIGH);}
static void do_elbow(void){chosen(UMK3_AI_ELBOW);}
static void do_knee(void){chosen(UMK3_AI_KNEE);}
static void do_body_slam(void){chosen(UMK3_AI_SLAM);}
static void d_reaction_exit(void){chosen(0);}
void d_elbow(void);void d_knee(void);void d_slam(void);
'''
    for name in ('d_elbow','d_knee','d_slam'):text+='void '+name+'(void){'+function('MKDRONE.C',name)+'}\n'
    return text+'''uint8_t native_ordinary(uint8_t action,uint8_t airborne,uint8_t short_query,uint8_t is_boss){
    air=airborne;short_result=short_query;boss=is_boss;result=0;
    if(setjmp(escape)==0){switch(action){case 1:d_elbow();break;case 2:d_knee();break;case 3:d_slam();break;}}
    return result;
}
'''

class OrdinaryDispatch(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.tmp=tempfile.TemporaryDirectory(prefix='umk3-ordinary-');out=Path(cls.tmp.name);code=out/'original.c';code.write_text(harness())
        flags=['-fsanitize=undefined','-fno-sanitize-recover=undefined'] if os.environ.get('UMK3_CPU_RNG_SANITIZE')=='1' else []
        subprocess.run(['cc','-std=c99','-Wall','-Wextra','-Werror','-O2','-shared','-fPIC',*flags,'-I'+str(ROOT/'tools/reference'),str(code),str(ROOT/'tools/reference/cpu_ordinary.c'),'-o',str(out/'ordinary.so')],check=True,capture_output=True)
        cls.lib=ctypes.CDLL(str(out/'ordinary.so'))
        for name in ('umk3_cpu_ordinary','native_ordinary'):
            f=getattr(cls.lib,name);f.argtypes=[ctypes.c_uint8]*4;f.restype=ctypes.c_uint8
    @classmethod
    def tearDownClass(cls):cls.tmp.cleanup()
    def test_all_supported_dispatches_and_predicate_combinations(self):
        for action,air,short,boss in itertools.product((1,2,3),(0,1,255),(0,1,255),(0,1,255)):
            self.assertEqual(self.lib.umk3_cpu_ordinary(action,air,short,boss),self.lib.native_ordinary(action,air,short,boss),(action,air,short,boss))
    def test_other_processes_are_not_reinterpreted(self):
        for action in range(256):
            if action not in (1,2,3):self.assertEqual(self.lib.umk3_cpu_ordinary(action,0,0,0),0)

if __name__=='__main__':unittest.main()
