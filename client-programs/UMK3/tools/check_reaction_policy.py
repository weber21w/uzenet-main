"""Differentially execute full reaction startup/corner C before/after packing.

The retained port baseline is independent of the flag generator. This proves
preservation of that baseline, not new PS1 fidelity or hardware execution.
"""
import argparse,ctypes,hashlib,json,os,random,re,subprocess,tempfile
from pathlib import Path
from source_reaction_policy import policy,record
ROOT=Path(__file__).resolve().parents[1]

def extract(text,name):
    m=re.search(r'static\s+(?:void|u8)\s+'+name+r'\([^;]*?\)\s*\{',text);assert m,name
    end=m.end();depth=1
    while depth:
        depth+=(text[end]=='{')-(text[end]=='}');end+=1
    return text[m.start():end]


def harness(functions,constants):
    names=sorted(set(re.findall(r'\b(\w+)\[(?:target|i|other|moving)\]',functions))-{'react_rule'}|{'mk_stamina','mk_run_delay'})
    assert names==['attack_facing','dispatch_pose','mk_action','mk_action_tick','mk_air_chain','mk_button_mode','mk_combo_hits','mk_damage_scale','mk_fighter','mk_guard_stun','mk_jump_fraction','mk_jump_height','mk_native_jump','mk_no_block','mk_react_age','mk_react_blocks','mk_react_elapsed','mk_reaction','mk_run_delay','mk_running','mk_skill_step','mk_skill_tick','mk_stamina','mk_stance','mk_stun','mk_unthrowable','native_power','react_direction','react_edge','react_origin','react_pose']
    types={'dispatch_pose':'u16','mk_jump_fraction':'u16','react_pose':'u16','react_origin':'s32'}
    decl=''.join(types.get(name,'u8')+' '+name+'[2];\n' for name in names)
    aliases=''.join('#define '+name+' (state.'+name+')\n' for name in names)
    return '''#include <stdint.h>
#include <string.h>
typedef uint8_t u8;typedef uint16_t u16;typedef uint32_t u32;typedef int16_t s16;typedef int32_t s32;
#define ACT_FALL 4
#define BTN_DOWN 32
#define MK_RULE_CORNER_THRESHOLD 0
'''+constants+'''
typedef struct __attribute__((packed)){u8 offset[3],policy,length,landing,getup,descent;} PsxReaction;
typedef struct __attribute__((packed)){
'''+decl+'''PsxReaction rules[2];s32 requested[2],actual[2],reaction_y[2];u8 corner;u32 trace,calls;
} State;
static State state;
'''+aliases+'''
#define react_rule state.rules
#define corner_transfer state.corner
static const u8 policies[62]={'''+','.join(str(policy(k)) for k in range(62))+'''};
static s16 height[2],lift[2],wall[2];static u16 carry[2],keys[2];static u8 right[2],back[2],rule_length,rule_landing;
static u8 runtime_rules[29],mk_game_mode;static const u8 reaction_shakes[25]={0x21,0x30,0x04,0x50};
static void event(u8 code){state.trace=(state.trace^code)*UINT32_C(16777619);state.calls++;}
static s16 PsxHeight(u8 i){event(1+i);return height[i];}
#define psx_reaction_directories 5
static void PsxOwnRead(u8 directory,u8 i,u16 offset,void *out,u8 count){
    event(3);event(directory);event(i);event(offset);event(offset>>8);event(count);
    PsxReaction r={{0x56,0x34,0x12},policies[offset/16],rule_length,rule_landing,7,33};memcpy(out,&r,8);
}
static void NativeMove(u8 i,s32 v){event(4+i);state.requested[i]=v;}
static void NativeStop(u8 i){event(6+i);state.actual[i]=state.requested[i]=0;}
static s16 PsxLift(u8 i){event(8+i);return lift[i];}
static u16 JumpCarry(u8 i){event(10+i);return carry[i];}
static void PsxReactionY(u8 i,s32 y){event(12+i);state.reaction_y[i]=y;}
static u8 NativeOtherRight(u8 i){event(14+i);return right[i];}
static u16 CombatKeys(u8 i){event(16+i);return keys[i];}
static s16 WallGap(u8 i,u8 facing){event(18+i);event(facing);return wall[i];}
static u8 BackHeld(u8 i,u16 key){event(20+i);event(key);event(key>>8);return back[i];}
static void PsxTakeoverStop(u8 i){event(22+i);}
static void PsxBlockExit(u8 i){event(24+i);}
static void ShakeStart(u8 n,u8 cycles){event(26);event(n);event(cycles);}
static void PsxReactionMove(u8 i){event(27+i);}
static u8 PsxCornerCheck(u8,u8);
'''+functions+'''
unsigned state_bytes(void){return sizeof(state);}
void probe(const u8 *seed,u8 target,u8 kind,u8 fighter,u8 mode,u8 length,u8 landing,s16 h,s16 y,s16 edge,u8 *out){
    memcpy(&state,seed,sizeof(state));state.trace=UINT32_C(2166136261);state.calls=0;
    mk_fighter[target]=fighter;mk_game_mode=mode;rule_length=length;rule_landing=landing;
    for(u8 i=0;i<2;i++){height[i]=h;lift[i]=y;wall[i]=edge;carry[i]=(u16)seed[i]*257;keys[i]=(u16)seed[i+2]*257;right[i]=seed[i+4]&1;back[i]=seed[i+6]&1;}
    memcpy(runtime_rules,seed+8,29);PsxReactionStart(target,kind);memcpy(out,&state,sizeof(state));
}
'''


def main():
    parser=argparse.ArgumentParser();parser.add_argument('--actor-dir',type=Path,required=True);parser.add_argument('--artifacts',type=Path,required=True);parser.add_argument('--report',type=Path,required=True);args=parser.parse_args()
    path=args.actor_dir/'psx_reactions.inc';text=path.read_text();baseline=ROOT/'tools/reference/reaction_start_baseline.c'
    actual='\n'.join(extract(text,name) for name in ('PsxReactionStart','PsxCornerCheck'))
    assert '.policy' in actual and 'RP_' in actual,'Expected optimized reaction dispatch'
    constants='enum {'+re.search(r'enum \{ ([^}]+) \};',text)[1]+'};'
    cases=0;random_cases=0;rng=random.Random(0x94201)
    with tempfile.TemporaryDirectory(prefix='umk3-reaction-policy-') as directory:
        out=Path(directory);libs=[]
        for name,source in [('baseline',baseline.read_text()),('packed',actual)]:
            c=out/(name+'.c');c.write_text(harness(source,constants));lib=out/(name+'.so')
            flags=['-fsanitize=undefined','-fno-sanitize-recover=undefined'] if os.environ.get('UMK3_REACTION_SANITIZE')=='1' else []
            build=subprocess.run(['cc','-std=gnu99','-Wall','-Wextra','-Werror','-O2','-shared','-fPIC',*flags,c,'-o',lib],capture_output=True,text=True)
            assert build.returncode==0,build.stderr
            dll=ctypes.CDLL(str(lib));dll.probe.argtypes=[ctypes.c_void_p]+[ctypes.c_uint8]*6+[ctypes.c_int16]*3+[ctypes.c_void_p];dll.probe.restype=None;dll.state_bytes.restype=ctypes.c_uint;libs.append(dll)
        size=libs[0].state_bytes();assert size==libs[1].state_bytes()
        def compare(target,kind,fighter,mode,length,landing,h,y,edge):
            nonlocal cases
            seed=rng.randbytes(size);outputs=[]
            for lib in libs:
                result=ctypes.create_string_buffer(size);lib.probe(seed,target,kind,fighter,mode,length,landing,h,y,edge,result);outputs.append(result.raw)
            assert outputs[0]==outputs[1],('reaction startup/corner mismatch',target,kind,fighter,mode,length,landing,h,y,edge,outputs[0].hex(),outputs[1].hex())
            cases+=1
        for kind in range(62):
          for preserve in (0,128):
           for target in (0,1):
            for fighter in range(1,9):
             for height in (86,87,108,109):
              compare(target,kind|preserve,fighter,(kind+target)&1,0 if height==109 else 100,64 if height==87 else 0,height,-1 if preserve else 1,82 if height==86 else 83)
        for _ in range(20000):
            compare(rng.randrange(2),rng.randrange(62)|(rng.randrange(2)<<7),rng.randrange(1,9),rng.randrange(2),rng.choice((0,1,127,255)),rng.choice((0,64,128)),rng.randrange(-32768,32768),rng.randrange(-32768,32768),rng.randrange(-32768,32768));random_cases+=1
    bank=(args.artifacts/'MK.DAT').read_bytes();meta=json.loads((args.artifacts/'reactions.json').read_text())['fighters'];records=0
    for fighter in meta:
        start=fighter['reaction_directory']
        for n in range(124):
            raw=bank[start+n*8:start+(n+1)*8];offset=int.from_bytes(raw[:3],'little')
            assert raw==record(offset,*raw[4:],n//2) and offset<len(bank)
            records+=1
    report=dict(passed=True,production_ready=False,full_gameplay_parity=False,cases=cases,random_cases=random_cases,bank_records=records,snapshot_bytes=size,undefined_behavior_sanitizer=os.environ.get('UMK3_REACTION_SANITIZE')=='1',scope='Complete port startup and corner-check C bodies versus retained pre-policy baseline; all state bytes and helper call traces. Not a new original-game oracle, linked AVR proof or full match check.',baseline_sha256=hashlib.sha256(baseline.read_bytes()).hexdigest(),optimized_source_sha256=hashlib.sha256(text.encode()).hexdigest(),generator_sha256=hashlib.sha256((ROOT/'tools/source_reaction_policy.py').read_bytes()).hexdigest(),checker_sha256=hashlib.sha256(Path(__file__).read_bytes()).hexdigest(),bank_sha256=hashlib.sha256(bank).hexdigest())
    args.report.write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))

if __name__=='__main__':main()
