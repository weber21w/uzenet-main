"""Execute every checklist command in the arcade ROM and log what happens.

This is a trace-only pass: it establishes which commands the ROM accepts, the
actions they run, their helper actors and their hits, before any art is drawn.
"""
import argparse,concurrent.futures,shutil,struct
from collections import defaultdict
from pathlib import Path
import build_samsho4 as build
from samsho4_combat import action,long,trace,word
from samsho4_special_commands import COMMANDS,cases_for,encode_plan

# Freed actors clear their first tag byte. Sparks, voices and camera helpers
# are common contact feedback rather than part of a particular move.
NOISE={b'JDG SPRK',b'JdgSpark',b'HitSpark',b'DmgVoice',b'SeDmgStp'}

def run(directory,name,plan,**env):
    if (directory/'complete').exists():return
    if directory.exists():shutil.rmtree(directory)
    directory.parent.mkdir(parents=True,exist_ok=True)
    count=plan.count(',')+1;fields=int(env.get('SAMSHO4_CASE_FIELDS',400))
    build.capture(directory,'capture_samsho4_combat.lua',50+count*fields//57,SAMSHO4_FIGHTER=name,
        SAMSHO4_SPECIAL_PLAN=plan,SAMSHO4_SPECIAL_DELAY='1',SAMSHO4_CHILD_TRACE='1',**env)
    trace(directory,count);(directory/'complete').write_text(plan+'\n')

def children(directory):
    rows=defaultdict(list);data=(directory/'children.bin').read_bytes()
    for case,tick,address,actor in struct.iter_unpack('<HHI256s',data):rows[case].append((tick,address,actor))
    return rows

def raws(directory):
    rows=defaultdict(list)
    for line in (directory/'damage.txt').read_text().splitlines():
        case,pc,value,_,victim=line.split()
        if pc=='44f0e' and victim=='108612':rows[int(case)].append(int(value,16))
    return rows

def runs(values):
    out=[]
    for tick,value in values:
        if not out or out[-1][0]!=value:out.append([value,tick,1])
        else:out[-1][2]+=1
    return ' '.join(f'{v:x}@{t}x{n}' for v,t,n in out)

def describe(directory,labels):
    data=trace(directory,len(labels));kids=children(directory);raw=raws(directory)
    for case,label in enumerate(labels,1):
        rows=[r for r in data[case] if r[0]>=30]
        hits=[(t,old[1]-hp) for old,(t,hp,_,_) in zip(rows,rows[1:]) if hp<old[1]]
        print(f'  [{case}] {label}\n      P1 {runs([(t,action(a)) for t,_,a,_ in rows])}')
        if hits:print('      P2',runs([(t,action(b)) for t,_,_,b in rows]),'\n      hits',hits,'raw',raw[case])
        kinds=defaultdict(list)
        for tick,address,actor in kids[case]:
            if actor[0x10]==0 or bytes(actor[0x10:0x18]) in NOISE:continue
            kinds[address,bytes(actor[0x10:0x18])].append((tick,actor))
        for (address,tag),found in kinds.items():
            boxes=sorted({a[0x7d]&7 for _,a in found})
            print(f'      child {address:x} {tag!r} ticks {found[0][0]}-{found[-1][0]} scripts {len({long(a,0x4e) for _,a in found})} boxes {boxes} x {word(found[0][1],0x2e,True)}->{word(found[-1][1],0x2e,True)} actions {runs([(t,action(a)) for t,a in found])[:120]}')

if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--output',type=Path,default=build.ROOT/'build/special-moves/probe')
    parser.add_argument('--workers',type=int,default=6)
    parser.add_argument('--fighters',default=','.join(COMMANDS))
    parser.add_argument('--report',action='store_true')
    args=parser.parse_args();names=args.fighters.split(',');args.output.mkdir(parents=True,exist_ok=True)
    if not args.report:
        with concurrent.futures.ThreadPoolExecutor(args.workers) as pool:
            jobs={pool.submit(run,args.output/n,n,encode_plan(cases_for(n)),SAMSHO4_SPECIAL_TRACE_ONLY='1'):n for n in names}
            for job in concurrent.futures.as_completed(jobs):
                try:job.result();print('captured',jobs[job],flush=True)
                except Exception as error:print('FAILED',jobs[job],repr(error),flush=True)
    for n in names:
        if (args.output/n/'complete').exists():
            print(n);describe(args.output/n,[f'{m.name} {m.motion}{b} {d} {m.setup}' for m,b,d in cases_for(n)])
