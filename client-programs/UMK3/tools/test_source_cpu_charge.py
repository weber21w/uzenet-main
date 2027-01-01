"""Original q_is_kano_charging/get_last_kano_charge/get_tsl versus binding."""
import ctypes,itertools,os,random,subprocess,tempfile,unittest
from pathlib import Path
from source_object_flags import function
from source_cpu_charge import verify
from psx_assets import Disc
ROOT=Path(__file__).resolve().parents[1]
def harness():
    text=r'''
#include <stdint.h>
#include "cpu_charge.h"
typedef uint16_t WORD;
typedef struct {WORD oid,ochar;} OBJECT;
static OBJECT me,other;
static struct {OBJECT *pa8;struct {OBJECT *p_otherguy;} pdata;} proc;
#define current_proc (&proc)
static struct {struct {WORD p1pad,p2pad;} u;} swcurr;
static WORD l_lk[2],tick;
#define FT_KANO 0
#define OID_P1 1
#define PID_P2 2
#define P1B4 0x40
#define P2B4 0x40
#define SYSTEM_CARRY_CLR 0x4000
#define SYSTEM_CARRY_SET 0x8000
#define q_no return SYSTEM_CARRY_CLR
#define q_yes return SYSTEM_CARRY_SET
'''
    for f,n,params in (('MKUTIL.C','get_tsl','WORD *mtime,OBJECT *obj'),('MKDRONE.C','get_last_kano_charge','OBJECT *pa8'),('MKDRONE.C','q_is_kano_charging','void')):
        text+='static WORD '+n+'('+params+'){'+function(f,n)+'}\n'
    return text+r'''
uint8_t original_charge(uint8_t own_side,uint8_t other_side,uint8_t character,
    uint16_t pad1,uint16_t pad2,uint16_t time,uint16_t stamp1,uint16_t stamp2){
    me.oid=own_side+1;other.oid=other_side+1;other.ochar=character;
    proc.pa8=&me;proc.pdata.p_otherguy=&other;swcurr.u.p1pad=pad1;swcurr.u.p2pad=pad2;
    tick=time;l_lk[0]=stamp1;l_lk[1]=stamp2;
    return q_is_kano_charging()==SYSTEM_CARRY_SET;
}
'''
class NativeCharge(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.tmp=tempfile.TemporaryDirectory(prefix='umk3-charge-');out=Path(cls.tmp.name);(out/'original.c').write_text(harness())
        flags=['-fsanitize=undefined','-fno-sanitize-recover=undefined'] if os.environ.get('UMK3_CPU_RNG_SANITIZE')=='1' else []
        r=subprocess.run(['cc','-std=c99','-Wall','-Wextra','-Werror','-O2','-shared','-fPIC',*flags,'-I'+str(ROOT/'tools/reference'),str(out/'original.c'),str(ROOT/'tools/reference/cpu_charge.c'),'-o',str(out/'charge.so')],capture_output=True,text=True)
        if r.returncode:raise RuntimeError(r.stderr)
        cls.lib=ctypes.CDLL(str(out/'charge.so'))
        cls.lib.original_charge.argtypes=[ctypes.c_uint8]*3+[ctypes.c_uint16]*5;cls.lib.original_charge.restype=ctypes.c_uint8
        cls.lib.umk3_cpu_kano_charging.argtypes=[ctypes.c_uint8,ctypes.c_uint8,ctypes.c_uint16];cls.lib.umk3_cpu_kano_charging.restype=ctypes.c_uint8
    @classmethod
    def tearDownClass(cls):cls.tmp.cleanup()
    def compare(self,own,other,char,pads,time,stamps):
        stamp=stamps[other];age=(time-stamp)&65535 if stamp else 1920
        expected=self.lib.original_charge(own,other,char,*pads,time,*stamps)
        actual=self.lib.umk3_cpu_kano_charging(char==0,bool(pads[own]&64),age)
        self.assertEqual(actual,expected,(own,other,char,pads,time,stamps,age))
    def test_source_and_supplied_retail_agree_on_roles_and_threshold(self):
        d=Disc(next((ROOT/'assets/ps1-data').glob('*Track 01*.bin')))
        try:self.assertEqual(verify(d.get('MK3.EXE'))['inclusive_age_threshold'],72)
        finally:d.file.close()
    def test_all_ages_and_both_actor_roles(self):
        for age in range(65536):
            for own in (0,1):
                other=1-own;stamps=[123,123];stamps[other]=1
                self.compare(own,other,0,(64,64),(1+age)&65535,stamps)
    def test_zero_sentinel_wrap_edges_character_and_held_button_roles(self):
        for own,other,char,p1,p2,time,stamp in itertools.product((0,1),(0,1),(0,1,4,14),(0,64,128,65535),(0,64,128,65535),(0,1,71,72,73,65535),(0,1,65535)):
            stamps=[65535,65535];stamps[other]=stamp;self.compare(own,other,char,(p1,p2),time,stamps)
    def test_random_independent_stamp_and_pad_inputs(self):
        r=random.Random(0x8005bf10)
        for _ in range(8192):self.compare(r.randrange(2),r.randrange(2),r.choice((0,1,4,13,14)),[r.randrange(65536) for _ in range(2)],r.randrange(65536),[r.randrange(65536) for _ in range(2)])
if __name__=='__main__':unittest.main()
