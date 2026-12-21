"""Measure real admitted checkpoints; mocked handoffs are covered separately."""
import argparse, hashlib, json
from pathlib import Path
from emulator_calls import Calls, ROOT


def capture(game,out):
    samples=[]
    with Calls(game,out/'emulator') as c:
        assert Path(c.api.command('GET_ROM_INFO')['path']).resolve()==c.rom.resolve()
        c.api.command('WRITE_MEM IO 95 0')
        c.put('s240_enabled',0)
        for seed in range(16):
            c.put('s240_busy',seed*17);c.put('s240_frames',65535-seed,2)
            c.put('s240_missed',(seed*31)&255);c.put('s240_yields',255-seed)
            def state():
                return [int.from_bytes(c.api.memory('SRAM',c.sym[n],z),'little')
                        for n,z in (('s240_busy',1),('s240_frames',2),('s240_missed',1),('s240_yields',1))]
            before=state()
            for reserve in (0,1,8,255):
                for first,last in ((2,10),(10,18),(28,30)):
                    c.api.commands([f'WRITE_REG R{r} {(r*73+seed)&255}' for r in range(first,last)])
                result,cycles=c.call('RenderCheckpoint',[(24,reserve,1)])
                assert result==0 and state()==before,(seed,reserve,result)
                samples.append(dict(seed=seed,reserve=reserve,cycles=cycles))
        report=dict(passed=True,binary_sha256=hashlib.sha256((game/'GAUNT128.UZE').read_bytes()).hexdigest(),
                    cases=len(samples),minimum_stack_guard=c.minimum_guard,samples=samples)
    (out/'result.json').write_text(json.dumps(report,indent=2)+'\n')
    return report


def main():
    parser=argparse.ArgumentParser();parser.add_argument('--baseline',required=True,type=Path)
    parser.add_argument('--out',type=Path,default=ROOT/'build/128k-checkpoint-links/native')
    args=parser.parse_args();args.out.mkdir(parents=True,exist_ok=True)
    a=capture(args.baseline.resolve(),args.out/'baseline')
    b=capture(ROOT/'default',args.out/'candidate')
    deltas=[y['cycles']-x['cycles'] for x,y in zip(a['samples'],b['samples'])]
    assert len(deltas)==64 and deltas==[-16]*64,deltas
    report=dict(passed=True,cases=64,binary_sha256=b['binary_sha256'],cycles_saved_per_admitted_checkpoint=16,
                before_stack_guard=a['minimum_stack_guard'],after_stack_guard=b['minimum_stack_guard'],
                scope='Real RenderDeadline admitted path with rendering disabled, all saved registers seeded, unchanged state, four reservations. IRQ-off component timing; handoffs covered by independent C model.')
    (args.out/'comparison.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))


if __name__=='__main__':main()
