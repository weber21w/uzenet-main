"""Original ground reaction action writes and MKDRONE's exact predicate."""
import ctypes,itertools,os,re,subprocess,tempfile,unittest
from pathlib import Path
from source_object_flags import function,SOURCE
from source_combat import CHARACTERS

ROOT=Path(__file__).resolve().parents[1]
KINDS={0:'r_hi_kick',1:'r_lo_kick',2:'r_hi_punch',3:'r_lo_punch',5:'r_duck_punch',6:'r_duck_kickh',7:'r_duck_kickl',9:'r_elbow_knee'}

def harness():
    text=r'''
#include <assert.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <setjmp.h>
#include "cpu_wait.h"
typedef uint16_t WORD;typedef uintptr_t ADDRESS;typedef void (*FUNC)(void);
typedef struct {WORD ochar;struct {int32_t pos;} oxvel;} OBJECT;
typedef struct {OBJECT *pa8;const uint32_t *pa9;uint32_t a10;struct {WORD p_action,p_block,p_hit;} pdata;} PROC;
typedef struct {WORD actions[128],count,terminal;} Trace;
static PROC proc,*current_proc=&proc;static OBJECT obj;static Trace *trace;static WORD height;
static uint32_t animation[4];static jmp_buf escape;
#define SYSTEM_CARRY_SET 0x8000
#define SYSTEM_CARRY_CLR 0x4000
#define q_yes return SYSTEM_CARRY_SET
#define q_no return SYSTEM_CARRY_CLR
#define ACT_REACTING 0x503
#define ACT_PUNCHED 0x509
#define REACT_START 0
#define REACT_BLOCK 1
#define FT_MOTARO 24
#define FT_SK 25
#define ANIM_TABLE1 0
#define ANIM_HITHI 28
#define ANIM_HITLO 29
#define ANIM_DUCKHIT 7
#define BLOOD_FACE_PUNCH 0
#define BLOOD_COMBO 1
#define SCX(n) ((n)*80/100)
#define SCY(n) ((n)*85/100)
#define inc_p_block (proc.pdata.p_block++)
#define dec_my_p_hit (proc.pdata.p_hit--)
#define stack_jump(f) do {f();assert(0);} while(0)
static void event(void){assert(trace->count<128);trace->actions[trace->count++]=proc.pdata.p_action;}
static void unsupported(void){assert(0);}
static FUNC motaro_branches[16],sk_branches[16];
static void reaction_start_chores(void){}
static void zero_my_p_hit(PROC *p){p->pdata.p_hit=0;}
static void lights_on_hit(void){}
static WORD am_i_airborn(OBJECT *p){(void)p;return SYSTEM_CARRY_CLR;}
static void generic_airborn_hit(void){unsupported();}
static void r_airpunch(void){unsupported();}
static void r_duck_airpunch(void){unsupported();}
static void r_airborn_duck_kick(void){unsupported();}
static void cc_ken_masters(void){}
static void cc_hi_punch(void){}
static void cc_lo_punch(void){}
static void rsnd_body_hit(void){}
static void rsnd_react_voice(void){}
static void rsnd_big_smack(void){}
static void rsnd_smack(void){}
static void rsnd_med_smack(void){}
static void group_sound(WORD n){(void)n;}
static void create_blood_proc(WORD n){(void)n;}
static void shake_a11(WORD a,WORD b){(void)a;(void)b;}
static void set_no_block(OBJECT *p){(void)p;}
static void away_x_vel(PROC *p,OBJECT *o,int32_t v){assert(p==&proc&&o==&obj);o->oxvel.pos=v;}
static void stop_me(OBJECT *p){p->oxvel.pos=0;}
static WORD am_i_short(void){return height<87?SYSTEM_CARRY_SET:SYSTEM_CARRY_CLR;}
static WORD get_my_height(void){return height;}
static WORD am_i_joy(void){return SYSTEM_CARRY_SET;}
static void drone_post_duck_hit(void){unsupported();}
static void get_char_ani(WORD table,WORD n){assert(table==0&&(n==7||n==28||n==29));proc.pa9=animation;}
static void do_next_a9_frame(OBJECT *p){assert(p==&obj);event();}
static void process_sleep(WORD n){while(n--)event();}
static void mframew(WORD n){assert(n);event();}
static void animate_a9(WORD rate,WORD n){assert(rate&&n);event();}
static void reaction_exit(OBJECT *p){assert(p==&obj);event();trace->terminal=proc.pdata.p_action;longjmp(escape,1);}
static WORD d_get_his_action(PROC *p){assert(p==&proc);return proc.pdata.p_action;}
'''
    for name,args in [('reaction_start','WORD rid,FUNC airroutine,WORD boss_offset,FUNC ccroutine'),('rek3','void'),*[(n,'void') for n in KINDS.values()]]:
        body=function('MKREACT.C',name)
        if name=='r_hi_kick':
            old='((ADDRESS *)current_proc->pa9)++;';assert body.count(old)==1;body=body.replace(old,'current_proc->pa9++;')
        text+='static void '+name+'('+args+'){'+body+'}\n'
    text+='static WORD source_query(void){'+function('MKDRONE.C','q_is_he_reacting')+'}\n'
    return text+r'''
void source_action(WORD kind,WORD character,WORD h,Trace *out){
    static FUNC routines[10]={r_hi_kick,r_lo_kick,r_hi_punch,r_lo_punch,0,r_duck_punch,r_duck_kickh,r_duck_kickl,0,r_elbow_knee};
    assert(kind<10&&routines[kind]&&character<15);memset(&proc,0,sizeof(proc));memset(out,0,sizeof(*out));
    obj.ochar=character;obj.oxvel.pos=0;proc.pa8=&obj;proc.pa9=animation;proc.pdata.p_action=0x303;height=h;trace=out;
    if(setjmp(escape)==0)routines[kind]();
}
WORD source_is_reacting(WORD action){proc.pdata.p_action=action;return source_query()==SYSTEM_CARRY_SET;}
'''

class ActionTrace(ctypes.Structure):
    _fields_=[('actions',ctypes.c_uint16*128),('count',ctypes.c_uint16),('terminal',ctypes.c_uint16)]

class NativeReactingAction(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.tmp=tempfile.TemporaryDirectory(prefix='umk3-reacting-action-');out=Path(cls.tmp.name);(out/'original.c').write_text(harness())
        flags=['-fsanitize=undefined','-fno-sanitize-recover=undefined'] if os.environ.get('UMK3_CPU_RNG_SANITIZE')=='1' else []
        r=subprocess.run(['cc','-std=c99','-Wall','-Wextra','-Werror','-Wno-unused-label','-O2','-shared','-fPIC',*flags,'-I'+str(ROOT/'tools/reference'),str(out/'original.c'),str(ROOT/'tools/reference/cpu_wait.c'),'-o',str(out/'action.so')],capture_output=True,text=True)
        if r.returncode:raise RuntimeError(r.stderr)
        cls.lib=ctypes.CDLL(str(out/'action.so'));cls.lib.source_action.argtypes=[ctypes.c_uint16]*3+[ctypes.POINTER(ActionTrace)]
        cls.lib.source_is_reacting.argtypes=[ctypes.c_uint16];cls.lib.source_is_reacting.restype=ctypes.c_uint16
        cls.lib.umk3_cpu_reaction_class.argtypes=[ctypes.c_uint8];cls.lib.umk3_cpu_reaction_class.restype=ctypes.c_uint8
    @classmethod
    def tearDownClass(cls):cls.tmp.cleanup()
    def test_original_ground_action_at_every_explicit_sleep_and_animation_call(self):
        for kind,character,height in itertools.product(KINDS,CHARACTERS,(0,80,86,87,108,200)):
            trace=ActionTrace();self.lib.source_action(kind,character,height,ctypes.byref(trace))
            expected=0x509 if kind in (2,3) else 0x503
            self.assertGreater(trace.count,0);self.assertEqual(list(trace.actions)[:trace.count],[expected]*trace.count,(kind,character,height));self.assertEqual(trace.terminal,expected)
            self.assertEqual(self.lib.umk3_cpu_reaction_class(kind),self.lib.source_is_reacting(expected))
    def test_query_is_exact_action_equality(self):
        for action in range(65536):self.assertEqual(self.lib.source_is_reacting(action),int(action==0x503))
    def test_unadmitted_kinds_stay_unknown_and_airpunch_is_not_assumed_null(self):
        for kind in range(256):
            expected=int(kind not in (2,3)) if kind in KINDS else 2
            self.assertEqual(self.lib.umk3_cpu_reaction_class(kind),expected,kind)
        game=(SOURCE/'MKGAME.H').read_text();self.assertRegex(game,r'#define\s+ACT_AIRPUNCHED\s+0x619\b')
        for name,value in [('ACT_REACTING','0x503'),('ACT_PUNCHED','0x509')]:self.assertRegex(game,r'#define\s+'+name+r'\s+'+value+r'\b')
        header=(SOURCE/'MKREACT.H').read_text()
        for name,value in [('REACT_START',0),('REACT_BLOCK',1)]:self.assertRegex(header,r'#define\s+'+name+r'\s+'+str(value)+r'\b')
        self.assertNotIn('p_action',function('MKREACT.C','reaction_start_chores'))
        drone=re.sub(r'/\*.*?\*/|//[^\n]*','',(SOURCE/'MKDRONE.C').read_text(),flags=re.S)
        unrelated=re.search(r'JUMPTBL\s+counter_unrelated\[\]\s*=\s*\{([^}]+)\}',drone)[1]
        entries=[v.strip() for v in unrelated.split(',') if v.strip()]
        self.assertEqual(len(entries),13);self.assertEqual((entries[3],entries[9]),('NULL','NULL'))
        beware=function('MKDRONE.C','d_beware')
        self.assertLess(beware.index('if (*(tblptr+ta1)==NULL)'),beware.index('(*(tblptr+ta1))();'))

if __name__=='__main__':unittest.main()
