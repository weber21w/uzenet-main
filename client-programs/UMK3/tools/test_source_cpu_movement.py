"""Resumable movement trace versus executed MKDRONE C, plus retail word checks."""
import ctypes,itertools,os,subprocess,tempfile,unittest
from pathlib import Path
from source_cpu_movement import verify
from source_object_flags import function
from psx_assets import Disc
ROOT=Path(__file__).resolve().parents[1]
class Frame(ctypes.Structure):
    _fields_=[('distance',ctypes.c_uint16),('facing',ctypes.c_uint8),('winner',ctypes.c_uint8),('beware',ctypes.c_uint8)]
def harness():
    walk=function('MKDRONE.C','d_stalk_a11');run=function('MKDRONE.C','d_run_a11').replace('return(dist_retp());','native_left=pa10;return(dist_retp());');stop=function('MKDRONE.C','dist_retp')
    return '''#include <stdint.h>
#include <setjmp.h>
#include "cpu_move.h"
typedef uint16_t WORD;
typedef struct {uint16_t distance;uint8_t facing,winner,beware;} Frame;
static const Frame *frames;static uint16_t count,elapsed,native_left;
static uint32_t hash,events;static uint8_t reason;static jmp_buf escape;
static struct {int pa8;} process;
#define current_proc (&process)
#define SYSTEM_CARRY_CLR 0x4000
#define SYSTEM_CARRY_SET 0x8000
#define SYSTEM_ZERO_SET 2
#define stack_jump(f) f()
static void log_event(char c){hash=(hash^(uint8_t)c)*UINT32_C(16777619);events++;}
static const Frame *frame(void){return frames+(elapsed<count?elapsed:count-1);}
static uint16_t distance(void){log_event('D');return frame()->distance;}
#define d_get_x_dist distance()
static void face_opponent(int p){(void)p;log_event('F');}
static void d_walkf_setup(void){log_event('W');}
static void run_setup(void){log_event('R');}
static WORD am_i_facing_him(void){log_event('f');return frame()->facing?SYSTEM_CARRY_SET:SYSTEM_CARRY_CLR;}
static void d_turnaround(void){log_event('U');reason=1;longjmp(escape,1);}
static void process_sleep(int n){(void)n;log_event('S');elapsed++;}
static void reduce_turbo_bar(void){log_event('T');}
static void interrupt(void){log_event('I');reason=2;longjmp(escape,1);}
static void d_check_winner_status(void){log_event('N');if(frame()->winner)interrupt();}
static void d_next_anirate(void){log_event('A');}
static void d_beware(void){log_event('B');if(frame()->beware)interrupt();}
static void d_stop_me(int p){(void)p;log_event('X');}
static WORD dist_retp(void);
'''+'static WORD original_walk(WORD *pa10,short pa11){'+walk+'}\nstatic WORD original_run(WORD pa10,short pa11){'+run+'}\nstatic WORD dist_retp(void){'+stop+'''}
static void setup(const Frame *script,uint16_t length){frames=script;count=length;elapsed=0;native_left=0;hash=UINT32_C(2166136261);events=0;reason=0;}
static void finish(uint32_t *out,uint16_t left,uint8_t result){out[0]=reason;out[1]=result;out[2]=left;out[3]=elapsed;out[4]=events;out[5]=hash;}
void run_original(const Frame *script,uint16_t length,uint16_t fields,uint16_t threshold,uint8_t running,uint32_t *out){
    uint8_t result=0;setup(script,length);native_left=fields;
    if(setjmp(escape)==0){
        result=running?original_run(fields,(short)threshold):original_walk(&native_left,(short)threshold);
        log_event('Z');
    }
    finish(out,reason?0:native_left,result);
}
void run_candidate(const Frame *script,uint16_t length,uint16_t fields,uint16_t threshold,uint8_t running,uint32_t *out){
    Umk3CpuMove move;uint8_t event,result,returned=0;setup(script,length);
    event=umk3_cpu_move_begin(&move,fields,threshold,running);
    while(event!=UMK3_MOVE_DONE){
        result=0;
        switch(event){
        case UMK3_MOVE_FACE:log_event('F');break;
        case UMK3_MOVE_WALK_SETUP:log_event('W');break;
        case UMK3_MOVE_RUN_SETUP:log_event('R');break;
        case UMK3_MOVE_FACING:log_event('f');result=frame()->facing;break;
        case UMK3_MOVE_SLEEP:log_event('S');elapsed++;break;
        case UMK3_MOVE_TURBO:log_event('T');break;
        case UMK3_MOVE_WINNER:log_event('N');result=frame()->winner;break;
        case UMK3_MOVE_ANIMATE:log_event('A');break;
        case UMK3_MOVE_BEWARE:log_event('B');result=frame()->beware;break;
        case UMK3_MOVE_DISTANCE:log_event('D');break;
        case UMK3_MOVE_STOP:log_event('X');break;
        case UMK3_MOVE_RETURN_ZERO:log_event('Z');returned=2;break;
        case UMK3_MOVE_TURN:log_event('U');reason=1;break;
        case UMK3_MOVE_TRANSFER:log_event('I');reason=2;break;
        default:reason=255;break;
        }
        event=umk3_cpu_move_next(&move,result,frame()->distance);
    }
    finish(out,reason?0:move.remaining,returned);
}
'''
class NativeMovement(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.tmp=tempfile.TemporaryDirectory(prefix='umk3-native-move-');out=Path(cls.tmp.name);code=out/'harness.c';code.write_text(harness());lib=out/'movement.so'
        flags=['-fsanitize=undefined','-fno-sanitize-recover=undefined'] if os.environ.get('UMK3_CPU_RNG_SANITIZE')=='1' else []
        subprocess.run(['cc','-std=c99','-Wall','-Wextra','-Werror','-O2','-shared','-fPIC',*flags,'-I'+str(ROOT/'tools/reference'),str(code),str(ROOT/'tools/reference/cpu_move.c'),'-o',str(lib)],check=True,capture_output=True)
        cls.lib=ctypes.CDLL(str(lib))
        for name in ('run_original','run_candidate'):
            getattr(cls.lib,name).argtypes=[ctypes.POINTER(Frame),ctypes.c_uint16,ctypes.c_uint16,ctypes.c_uint16,ctypes.c_uint8,ctypes.POINTER(ctypes.c_uint32)]
    @classmethod
    def tearDownClass(cls):cls.tmp.cleanup()
    def compare(self,frames,fields,threshold,running):
        script=(Frame*len(frames))(*(Frame(*f) for f in frames));a=(ctypes.c_uint32*6)();b=(ctypes.c_uint32*6)()
        self.lib.run_original(script,len(frames),fields,threshold,running,a);self.lib.run_candidate(script,len(frames),fields,threshold,running,b)
        self.assertEqual(list(a),list(b),(frames,fields,threshold,running));return list(a)
    def test_retail_return_branch_and_strict_distance_threshold(self):
        disc=Disc(next((ROOT/'assets/ps1-data').glob('*Track 01*.bin')))
        try:self.assertEqual(verify(disc.get('MK3.EXE'))['return_word'],2)
        finally:disc.file.close()
    def test_full_source_trace_boundaries_and_native_durations(self):
        for fields,threshold,running in itertools.product((1,2,3,48,64,6400),(0,1,51,59,32767),(0,1)):
            far=min(threshold+1,65535);near=max(0,threshold-1)
            scripts=[[(far,1,0,0)],[(near,1,0,0)],[(threshold,1,0,0)],[(far,1,0,0),(near,1,0,0)],[(far,1,0,0),(far,0,0,0)],[(far,1,0,0),(far,1,1,0)],[(far,1,0,0),(near,1,0,1)],[(far,1,1,1)]]
            for script in scripts:self.compare(script,fields,threshold,running)
    def test_arrival_sleeps_once_and_keeps_last_remaining_field(self):
        for running in (0,1):
            result=self.compare([(0,1,0,0)],1,51,running)
            self.assertEqual(result[:4],[0,2,1,1])
            result=self.compare([(51,1,0,0)],1,51,running)
            self.assertEqual(result[:4],[0,2,0,1])
    def test_interrupts_precede_distance_and_timer_changes(self):
        for running in (0,1):
            for winner,beware in ((1,0),(0,1),(1,1)):
                result=self.compare([(100,1,0,0),(0,1,winner,beware)],64,51,running)
                self.assertEqual(result[:2],[2,0]);self.assertEqual(result[3],1)
if __name__=='__main__':unittest.main()
