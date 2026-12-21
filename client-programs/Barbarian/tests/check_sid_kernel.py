"""Linked SID samples/state/ABI versus arithmetic and the preceding AVR kernel."""
from pathlib import Path
import argparse,collections,hashlib,json,random,struct
import sfa_avr_model as avr
R=Path(__file__).resolve().parents[1];O=R/'default'
p=argparse.ArgumentParser();p.add_argument('--baseline-dir',type=Path);p.add_argument('--allow-equal',action='store_true');args=p.parse_args()
class Kernel(avr.AVR):
    def io_read(self,p):raise AssertionError('Synth touched IO')
    def io_write(self,p,v):raise AssertionError('Synth touched IO')
    def before_step(self):
        assert self.code[self.pc][1] not in ('cli','sei'),'Synth changed interrupt state'
        return False

def load(folder):
    avr.artifact=lambda profile,suffix:folder/('Barbarian'+suffix)
    return Kernel('three'),avr.symbols('three')
new,ns=load(O);old,os=load(args.baseline_dir.resolve()) if args.baseline_dir else (None,None)
rng=random.Random(0x6581);groups=collections.defaultdict(lambda:dict(cases=0,samples=0,before_cycles=0,after_cycles=0))
max_cycles=samples=cases=0;mode_seen=set();split_cases=0

def reference(phases,params,n,half,low):
    phases=phases[:];result=[]
    for _ in range(n):
        total=0
        for i in range(3):
            step=params[i*5]|params[i*5+1]<<8;w,mode,v=params[i*5+2:i*5+5]
            phases[i]=(phases[i]+step)&65535;h=phases[i]>>8
            if mode&16:h=(255-h if h>=128 else h)*2
            if mode&48:total+=2*(h*v//256)-v
            else:total+=v if h>=w else -v
        assert -45<=total<=45
        sample=8+total//8
        if not half:low=sample;half=1
        else:result.append(low|sample<<4);half=0
    return bytes(result),phases,half,low

def exercise(phases,params,n,half,low,group):
    global cases,samples,max_cycles
    result,want_phase,want_half,want_low=reference(phases,params,n,half,low)
    registers=[rng.randrange(256) for _ in range(32)];registers[1]=0
    for cpu,sym in ((new,ns),(old,os)):
        if cpu is None:continue
        cpu.mem[:]=bytes([165])*65536;cpu.r[:]=registers;cpu.stack=[];cpu.calls=[];cpu.cycles=0;cpu.t=rng.randrange(2)
        for i,v in enumerate(phases):cpu.mem[sym['sidPhase']+i*2:sym['sidPhase']+i*2+2]=v.to_bytes(2,'little')
        cpu.mem[sym['sidParameters']:sym['sidParameters']+15]=params
        cpu.mem[sym['sidHalf']]=half;cpu.mem[sym['sidLow']]=low
        dest=0x30fe;expected=bytearray(cpu.mem);expected[dest:dest+len(result)]=result
        for i,v in enumerate(want_phase):expected[sym['sidPhase']+i*2:sym['sidPhase']+i*2+2]=v.to_bytes(2,'little')
        expected[sym['sidHalf']]=want_half;expected[sym['sidLow']]=want_low
        cpu.setword(24,dest);cpu.r[22]=n;saved=cpu.r[:];cpu.run(sym['SidRender'],-1)
        assert cpu.mem==expected,('Whole memory',group,cases,n,params,[(i,a,b) for i,(a,b) in enumerate(zip(cpu.mem,expected)) if a!=b][:5])
        assert cpu.r[2:18]==saved[2:18] and cpu.r[28:30]==saved[28:30] and cpu.r[1]==0,('ABI',cases)
        assert not cpu.stack and not cpu.calls
        groups[group]['after_cycles' if cpu is new else 'before_cycles']+=cpu.cycles
    if old:
        assert new.cycles<=old.cycles,('Slower batch',group,cases,n,new.cycles,old.cycles)
    g=groups[group];g['cases']+=1;g['samples']+=n;cases+=1;samples+=n;max_cycles=max(max_cycles,new.cycles)
    return result,want_phase,want_half,want_low

# Every signed sum and both packing states, including the negative rounding
# boundaries. Pulse levels partition abs(total) across the three voices.
for total in range(-45,46):
    remain=abs(total);params=bytearray()
    for i in range(3):
        level=min(15,remain);remain-=level
        params.extend([0,0,0 if total>=0 else 255,64,level])
    for half in (0,1):
        exercise([0,0,0],params,1,half,7,'packing-boundaries')

for case in range(5000):
    phases=[rng.randrange(65536) for _ in range(3)];params=bytearray()
    for i in range(3):
        step=rng.randrange(65536);pulse=rng.choice((0,1,127,128,254,255)) if case%3==0 else rng.randrange(256)
        mode=rng.randrange(256);level=rng.choice((0,1,15)) if case%3==0 else rng.randrange(16)
        if case%5==0:mode=64
        mode_seen.add(mode&48);params.extend([step&255,step>>8,pulse,mode,level])
    n=case%32+1
    exercise(phases,params,n,case&1,rng.randrange(16),'random-pulse' if case%5==0 else 'random-mixed')
    # Odd split points must carry the exact pending low nibble and phases.
    if case%10==0:
        half=case&1;low=rng.randrange(16);whole,_,_,_=reference(phases,params,32,half,low)
        first=rng.randrange(1,32)
        a,phase,half,low=exercise(phases,params,first,half,low,'split')
        b,_,_,_=exercise(phase,params,32-first,half,low,'split')
        assert a+b==whole;split_cases+=1

# Actual catalog states and scheduler-sized batches, including silent voices.
archive=(R/'data/BARB-SID.DAT').read_bytes();meta=json.loads((R/'data/sid-catalog.json').read_text())
for track in meta['tracks']:
    pos=track['begin'];params=bytearray(15);states=[];remaining=[]
    while pos<track['end']:
        count,mask=struct.unpack_from('<HH',archive,pos);pos+=4
        if not count:continue # Four-byte loop marker; mask is the 0xffff sentinel.
        for i in range(15):
            if mask>>i&1:params[i]=archive[pos];pos+=1
        if count:states.append(bytes(params));remaining.append(count)
    assert pos==track['end']
    for j in range(1600):
        at=j*(len(states)-1)//1599;params=states[at];count=min(32,remaining[at])
        exercise([rng.randrange(65536) for _ in range(3)],params,count,j&1,rng.randrange(16),'catalog-'+str(track['song']))

if old:
    assert sum(g['after_cycles'] for g in groups.values())<=sum(g['before_cycles'] for g in groups.values())
    if not args.allow_equal:assert sum(g['after_cycles'] for g in groups.values())<sum(g['before_cycles'] for g in groups.values())
    for name in ('catalog-1','catalog-2','catalog-3'):
        assert groups[name]['after_cycles']<=groups[name]['before_cycles']
        if not args.allow_equal:assert groups[name]['after_cycles']<groups[name]['before_cycles']
report=dict(passed=True,cases=cases,samples=samples,split_cases=split_cases,max_batch_cycles=max_cycles,
    whole_memory_exact=True,independent_arithmetic=True,abi_preserved=True,interrupts_unchanged=True,
    wave_mode_masks=sorted(mode_seen),maximum_batch_samples=32,spi_accesses=0,groups=dict(groups),
    rom_sha256=hashlib.sha256((O/'BARBARIN.UZE').read_bytes()).hexdigest())
if old:report['per_case_no_slowdown']=True
if old:report['baseline_sha256']=hashlib.sha256(avr.rom_path(args.baseline_dir).read_bytes()).hexdigest()
(R/'build/sid').mkdir(exist_ok=True)
(R/'build/sid/kernel-check.json').write_text(json.dumps(report,indent=2)+'\n',encoding='utf-8',newline='\n')
print(json.dumps(report,indent=2))
