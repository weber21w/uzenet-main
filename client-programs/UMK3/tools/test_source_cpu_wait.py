"""Execute original reacting-wait/backoff control flow with scripted queries."""
import ctypes,os,subprocess,tempfile,unittest
from pathlib import Path
from source_object_flags import function
ROOT=Path(__file__).resolve().parents[1]
DIST,SETUP,ANI,BEWARE,PRED,SLEEP,FACE,WALK,FACING,EDGE,STOP,NORMAL,TURN,CORNER=range(1,15)
class Frame(ctypes.Structure):
    _fields_=[('distance',ctypes.c_uint16),('edge',ctypes.c_uint16),('facing',ctypes.c_uint8),('beware',ctypes.c_uint8),('reacting',ctypes.c_uint8)]
class Trace(ctypes.Structure):
    _fields_=[('events',ctypes.c_uint16*2048),('fields',ctypes.c_uint16*2048),('count',ctypes.c_uint16),('time',ctypes.c_uint16),('reason',ctypes.c_uint16)]
def harness():
    text=r'''
#include <assert.h>
#include <stdint.h>
#include <string.h>
#include <setjmp.h>
typedef uint16_t WORD;typedef WORD (*FUNCW)(void);
typedef struct {WORD distance,edge;uint8_t facing,beware,reacting;} Frame;
typedef struct {WORD events[2048],fields[2048],count,time,reason;} Trace;
static Trace *t;static const Frame *script;static WORD length;static jmp_buf escape;
static struct {int pa8;} proc;
#define current_proc (&proc)
#define SYSTEM_CARRY_SET 0x8000
#define SYSTEM_CARRY_CLR 0x4000
#define SYSTEM_ZERO_SET 2
#define SCX(n) ((n)*80/100)
#define stack_jump(f) do {f();return 0;} while(0)
static const Frame *frame(void){return script+(t->time<length?t->time:length-1);}
static void event(WORD n){assert(t->count<2048);t->events[t->count]=n;t->fields[t->count++]=t->time;}
static void transfer(WORD n){event(n);t->reason=n;longjmp(escape,1);}
static WORD distance(void){event(1);return frame()->distance;}
#define d_get_x_dist distance()
static void d_stance_setup(void){event(2);}
static void next_anirate(void){event(3);}
#define d_next_anirate next_anirate
static void d_beware(void){event(4);if(frame()->beware)transfer(4);}
static WORD q_is_he_reacting(void){event(5);return frame()->reacting?SYSTEM_CARRY_SET:SYSTEM_CARRY_CLR;}
static void process_sleep(WORD n){assert(n==1);event(6);t->time++;}
static void face_opponent(int p){(void)p;event(7);}
static void d_walkb_setup(void){event(8);}
static WORD am_i_facing_him(void){event(9);return frame()->facing?SYSTEM_CARRY_SET:SYSTEM_CARRY_CLR;}
static WORD d_either_edge_a5(void){event(10);return frame()->edge;}
static void d_stop_me(int p){(void)p;event(11);}
static void d_reaction_exit(void){transfer(12);}
static void d_turnaround(void){transfer(13);}
static void d_cornered(void){transfer(14);}
'''
    for n,result,args in [('dist_retp','WORD','void'),('stance_wait_no','WORD','WORD pa10,FUNCW pa11'),('d_retreat_a11','WORD','WORD pa10,short pa11'),('d_backoff_a_bit','void','void'),('d_wait_finish_react','void','void')]:
        text+='static '+result+' '+n+'('+args+'){'+function('MKDRONE.C',n)+'}\n'
    return text+r'''
void source_wait(const Frame *data,WORD n,Trace *out){assert(n);memset(out,0,sizeof(*out));t=out;script=data;length=n;if(setjmp(escape)==0)d_wait_finish_react();}
'''
class NativeReactingWait(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.tmp=tempfile.TemporaryDirectory(prefix='umk3-reacting-wait-');out=Path(cls.tmp.name);(out/'original.c').write_text(harness())
        flags=['-fsanitize=undefined','-fno-sanitize-recover=undefined'] if os.environ.get('UMK3_CPU_RNG_SANITIZE')=='1' else []
        r=subprocess.run(['cc','-std=c99','-Wall','-Wextra','-Werror','-O2','-shared','-fPIC',*flags,str(out/'original.c'),'-o',str(out/'wait.so')],capture_output=True,text=True)
        if r.returncode:raise RuntimeError(r.stderr)
        cls.lib=ctypes.CDLL(str(out/'wait.so'));cls.lib.source_wait.argtypes=[ctypes.POINTER(Frame),ctypes.c_uint16,ctypes.POINTER(Trace)]
    @classmethod
    def tearDownClass(cls):cls.tmp.cleanup()
    def run_source(self,frames):
        trace=Trace();self.lib.source_wait((Frame*len(frames))(*frames),len(frames),ctypes.byref(trace))
        return trace,list(zip(list(trace.events)[:trace.count],list(trace.fields)[:trace.count]))
    def test_far_boundary_predicate_clear_and_timeout(self):
        for distance in (76,77,96,200):
            for clear in range(97):
                frames=[Frame(distance,0,t&1,0,int(t!=clear)) for t in range(97)]
                trace,events=self.run_source(frames)
                expected=[(DIST,0),(SETUP,0)]+[(e,t) for t in range(clear) for e in (ANI,BEWARE,PRED,SLEEP)]
                if clear<96:expected += [(e,clear) for e in (ANI,BEWARE,PRED)]
                expected += [(NORMAL,clear)]
                self.assertEqual((trace.time,trace.reason,events),(clear,NORMAL,expected),(distance,clear))
    def test_far_beware_precedes_predicate_on_every_loop_wake(self):
        for wake in range(97):
            frames=[Frame(120,0,0,int(t==wake),1) for t in range(97)]
            trace,events=self.run_source(frames)
            expected=[(DIST,0),(SETUP,0)]+[(e,t) for t in range(min(wake,96)) for e in (ANI,BEWARE,PRED,SLEEP)]
            expected += [(ANI,wake),(BEWARE,wake),(BEWARE,wake)] if wake<96 else [(NORMAL,96)]
            self.assertEqual((trace.time,trace.reason,events),(min(wake,96),BEWARE if wake<96 else NORMAL,expected))
    def test_near_distance_edge_timeout_and_transfer_order(self):
        for distance in (0,75):
            for stop in range(1,65):
                for mode in ('distance','edge','threat','facing','timeout'):
                    frames=[Frame(distance if t==0 else 103 if mode=='distance' and t>=stop else 102,63 if mode=='edge' and t>=stop else 64,int(not(mode=='facing' and t>=stop)),int(mode=='threat' and t>=stop),1) for t in range(65)]
                    trace,events=self.run_source(frames);expected=[(DIST,0),(FACE,0),(WALK,0),(FACING,0),(SLEEP,0)]
                    end=64 if mode=='timeout' else stop
                    for t in range(1,end+1):
                        expected += [(ANI,t),(BEWARE,t)]
                        if mode=='threat' and t==stop:expected += [(BEWARE,t)];break
                        expected += [(EDGE,t)]
                        if mode=='edge' and t==stop:expected += [(CORNER,t)];break
                        expected += [(DIST,t)]
                        if (mode=='distance' and t==stop) or t==64:expected += [(STOP,t),(NORMAL,t)];break
                        expected += [(FACING,t)]
                        if mode=='facing' and t==stop:expected += [(TURN,t)];break
                        expected += [(SLEEP,t)]
                    reason=BEWARE if mode=='threat' else CORNER if mode=='edge' else TURN if mode=='facing' and stop<64 else NORMAL
                    self.assertEqual((trace.time,trace.reason,events),(end,reason,expected),(distance,stop,mode))

if __name__=='__main__':unittest.main()
