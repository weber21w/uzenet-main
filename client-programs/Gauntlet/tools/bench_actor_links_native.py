"""Actual cached scheduler sweeps: exact cache, ABI and per-link timing."""
import argparse,hashlib,json
from pathlib import Path
from emulator_calls import Calls,ROOT


def fixture(column,columns):
    cache=bytearray((i*37+columns)&255 for i in range(1952))
    for slot in range(128):
        offset=(slot&63)+(256 if slot&64 else 0)
        cache[40+offset]=slot-1 if slot&3 else 128
        cache[1064+offset]=64
        cache[1576+offset]=255  # Timer filters every handler; cache reads only.
    for col in range(32):cache[808+col]=col*4+3
    for offset in (4,9,13,22,23):cache[552+offset]=0
    cache[552+29]=column*4+3
    cache[552+45]=column;cache[552+46]=columns
    return cache


def capture(game,out):
    samples=[]
    with Calls(game,out/'emulator') as c:
        assert Path(c.api.command('GET_ROM_INFO')['path']).resolve()==c.rom.resolve()
        c.api.command('WRITE_MEM IO 95 0')
        for column in (0,1,15,31):
            for columns in (1,2,15):
                c.write('SRAM',c.sym['s240_cache'],fixture(column,columns))
                for first,last in ((2,10),(10,18),(28,30)):
                    c.api.commands([f'WRITE_REG R{r} {(r*73+column)&255}' for r in range(first,last)])
                _,cycles=c.call('NesActorScan')
                cache=c.api.memory('SRAM',c.sym['s240_cache'],1952)
                assert cache[552+46]==0 and cache[552+45]==(column+columns)&31
                samples.append(dict(column=column,columns=columns,links=columns*4,cycles=cycles,
                                    cache_sha256=hashlib.sha256(cache).hexdigest()))
        report=dict(passed=True,binary_sha256=hashlib.sha256((game/'GAUNT128.UZE').read_bytes()).hexdigest(),
                    cases=len(samples),minimum_stack_guard=c.minimum_guard,samples=samples)
    (out/'result.json').write_text(json.dumps(report,indent=2)+'\n');return report


def main():
    parser=argparse.ArgumentParser();parser.add_argument('--baseline',required=True,type=Path)
    parser.add_argument('--out',type=Path,default=ROOT/'build/128k-checkpoint-links/native-links')
    args=parser.parse_args();args.out.mkdir(parents=True,exist_ok=True)
    a=capture(args.baseline.resolve(),args.out/'baseline')
    b=capture(ROOT/'default',args.out/'candidate')
    for x,y in zip(a['samples'],b['samples']):
        assert {k:v for k,v in x.items() if k!='cycles'}=={k:v for k,v in y.items() if k!='cycles'}
        assert y['cycles']-x['cycles']==-4*x['links'],(x,y)
    assert len(a['samples'])==len(b['samples'])==12
    report=dict(passed=True,cases=12,binary_sha256=b['binary_sha256'],cycles_saved_per_cached_link=4,
                before_stack_guard=a['minimum_stack_guard'],after_stack_guard=b['minimum_stack_guard'],
                scope='Actual 1/2/15-column cached sweeps, 4 actors per column, both cache bands, player slots, column wrap, full cache hashes and saved-register ABI. Timers filter handlers; IRQ-off component timing.')
    (args.out/'comparison.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))


if __name__=='__main__':main()
