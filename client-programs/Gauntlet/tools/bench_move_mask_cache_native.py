"""Compare pure cached perimeter scans, reporting both wins and overhead."""
import argparse,json
from pathlib import Path
from emulator_calls import ROOT
from bench_move_mask_native import capture


def main():
    p=argparse.ArgumentParser();p.add_argument('--baseline',required=True,type=Path)
    p.add_argument('--out',type=Path,default=ROOT/'build/128k-terrain-pass/native-cache');a=p.parse_args()
    a.out.mkdir(parents=True,exist_ok=True);modes={}
    for mode,filtered in (('full',False),('direction',True)):
        before=capture(a.baseline.resolve(),a.out/mode/'baseline',filtered)
        after=capture(ROOT/'default',a.out/mode/'candidate',filtered)
        deltas=[]
        for x,y in zip(before['samples'],after['samples']):
            assert {k:v for k,v in x.items() if k!='cycles'}=={k:v for k,v in y.items() if k!='cycles'}
            deltas.append(x['cycles']-y['cycles'])
        modes[mode]=dict(cases=len(deltas),cycles_saved_min=min(deltas),cycles_saved_max=max(deltas),
                         cycles_saved_mean=sum(deltas)/len(deltas),improved=sum(n>0 for n in deltas),
                         regressed=sum(n<0 for n in deltas),
                         stack_guards=[before['minimum_stack_guard'],after['minimum_stack_guard']])
    r=dict(passed=True,binary_sha256=after['binary_sha256'],modes=modes,
           scope='Actual pure SPI-backed scans with oracle, both bands, wrap, exclusions, cache/SPI guards and ABI; IRQ-off component timing, including misses in the new cache.')
    (a.out/'comparison.json').write_text(json.dumps(r,indent=2)+'\n');print(json.dumps(r,indent=2))


if __name__=='__main__':main()
