"""Execute original default projectile dispatch, including its easy fallback.

This establishes entry arguments and query order, not projectile physics.
The existing supplied-heap cast/flight exporters own those independent checks.
"""
import ctypes,itertools,os,re,subprocess,tempfile,unittest
from pathlib import Path
from source_object_flags import function

ROOT=Path(__file__).resolve().parents[1]
OCHARS=(0,4,1,13,7,8,5,14) # Existing native heap/roster order.
DEFAULT_ZAPS=(0,12,1,23,9,11,26,30)

class Trace(ctypes.Structure):
    _fields_=[('result',ctypes.c_uint16),('allowed_queries',ctypes.c_uint8),('distance_queries',ctypes.c_uint8)]

def harness():
    source=(ROOT/'build/reference/umk3/src/MKDRONE.C').read_text()
    table=re.search(r'short ochar_zaps\[\]\s*=\s*\{(.*?)\};',source,re.S)
    assert table
    text=r'''
#include <stdint.h>
#include <string.h>
#include <setjmp.h>
typedef uint16_t WORD;
typedef struct {WORD result;uint8_t allowed_queries,distance_queries;} Trace;
static Trace *trace;static jmp_buf escape;static WORD diff,dist;
static struct {uint8_t ochar;} obj;
static struct {int16_t a0;typeof(obj) *pa8;} proc;
#define current_proc (&proc)
#define SYSTEM_CARRY_SET 0x8000
#define SYSTEM_CARRY_CLR 0x4000
#define q_no return SYSTEM_CARRY_CLR
#define q_yes return SYSTEM_CARRY_SET
#define SCX(n) ((n)*80/100)
#define stack_jump(f) do {f();return;} while(0)
static void selected(WORD n){trace->result=n;longjmp(escape,1);}
static WORD distance(void){trace->distance_queries++;return dist;}
#define d_get_x_dist distance()
static void d_lo_kick(void){selected(6);}
static void stalk_in_close(void){selected(10);}
static void do_zap(WORD n){selected(0x100|n);}
static WORD is_throwing_allowed(void);
static void diff_no_zap(void);static void d_zap_now(void);
'''
    text+='static short ochar_zaps[]={'+table[1]+'};\n'
    for name,result in (('is_throwing_allowed','WORD'),('diff_no_zap','void'),('d_zap_now','void'),('d_zap','void')):
        body=function('MKDRONE.C',name)
        if name=='d_zap_now':
            # The original compiler accepts a cast lvalue. Its stored value
            # is exactly int16_t here; retain the separate comparison cast.
            needle='(short)current_proc->a0=ochar_zaps'
            assert body.count(needle)==1
            body=body.replace(needle,'current_proc->a0=ochar_zaps')
        text+='static '+result+' '+name+'(void){'+body+'}\n'
    # Instrument the actual predicate body, without changing its decision.
    text=text.replace('static WORD is_throwing_allowed(void){','static WORD is_throwing_allowed(void){trace->allowed_queries++;',1)
    return text+r'''
void original_zap(uint8_t ochar,uint8_t difficulty,WORD distance,Trace *out){
    memset(out,0,sizeof(*out));trace=out;obj.ochar=ochar;proc.pa8=&obj;
    diff=difficulty;dist=distance;if(setjmp(escape)==0)d_zap();
}
'''

class NativeDefaultZap(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.tmp=tempfile.TemporaryDirectory(prefix='umk3-default-zap-');out=Path(cls.tmp.name)
        (out/'original.c').write_text(harness())
        flags=['-fsanitize=undefined','-fno-sanitize-recover=undefined'] if os.environ.get('UMK3_CPU_RNG_SANITIZE')=='1' else []
        r=subprocess.run(['cc','-std=gnu99','-Wall','-Wextra','-Werror','-O2','-shared','-fPIC',*flags,str(out/'original.c'),'-o',str(out/'zap.so')],capture_output=True,text=True)
        if r.returncode:raise RuntimeError(r.stderr)
        cls.lib=ctypes.CDLL(str(out/'zap.so'))
        cls.lib.original_zap.argtypes=[ctypes.c_uint8,ctypes.c_uint8,ctypes.c_uint16,ctypes.POINTER(Trace)]
    @classmethod
    def tearDownClass(cls):cls.tmp.cleanup()
    def source(self,ochar,difficulty,distance):
        t=Trace();self.lib.original_zap(ochar,difficulty,distance,ctypes.byref(t));return t
    def test_supported_default_projectile_ids_and_query_order(self):
        for ochar,zap in zip(OCHARS,DEFAULT_ZAPS):
            for diff,distance in itertools.product(range(2,10),(0,56,57,58,65535)):
                t=self.source(ochar,diff,distance)
                self.assertEqual((t.result,t.allowed_queries,t.distance_queries),(0x100|zap,1,0),(ochar,diff,distance))
    def test_easy_fallback_uses_scaled_strict_distance_boundary(self):
        for ochar,diff,distance in itertools.product(range(26),range(2),(0,56,57,58,65535)):
            t=self.source(ochar,diff,distance)
            self.assertEqual((t.result,t.allowed_queries,t.distance_queries),(6 if distance<57 else 10,1,1),(ochar,diff,distance))
    def test_absent_character_projectiles_transfer_to_stalk(self):
        for ochar,diff,distance in itertools.product((23,24,25),range(2,10),(0,56,57,65535)):
            t=self.source(ochar,diff,distance)
            self.assertEqual((t.result,t.allowed_queries,t.distance_queries),(10,1,0),(ochar,diff,distance))

if __name__=='__main__':unittest.main()
