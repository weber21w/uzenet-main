"""Real-ROM palette handoff and hero row equivalence, timing and ABI."""
import argparse,hashlib,json
from pathlib import Path
from emulator_calls import Calls,ROOT


def capture(game,out):
    samples=[]
    with Calls(game,out/'emulator') as c:
        c.api.command('WRITE_MEM IO 95 0')
        for seed in range(32):
            colors=bytes((i*37+seed*71)&255 for i in range(16))
            c.write('SRAM',c.sym['hero_colors'],colors)
            for first,last in ((2,10),(10,18),(28,30)):
                c.api.commands([f'WRITE_REG R{r} {(r*73+seed)&255}' for r in range(first,last)])
            _,cycles=c.call('PairLut',[(24,c.sym['s240_pair_lut'],2),(22,c.sym['hero_colors'],2)])
            expected=bytearray()
            for i in range(16):
                expected.append(colors[i])
                for j in range(i+1,16):expected.extend((colors[i],colors[j]))
            expected.append(colors[0])
            assert c.api.memory('SRAM',c.sym['s240_pair_lut'],257)==expected
            assert c.api.memory('SRAM',c.sym['hero_colors'],16)==colors
            samples.append(dict(kind='palette',seed=seed,cycles=cycles))
        palette_guard=c.minimum_guard
        c.minimum_guard=4096
        for seed in range(64):
            cache=bytes((i*53+seed*71)&255 for i in range(1952))
            art=bytes((i*37+seed*53)&255 for i in range(194))
            slots=bytes(254 if seed&1 and i%3==1 else 255 if seed&1 and i%3==2 else 25 if i==8 else i for i in range(12))
            c.write('SRAM',c.sym['s240_cache'],cache)
            c.write('SRAM',c.sym['s240_pair_lut'],art)
            c.write('SRAM',c.sym['s240_pair_lut']+200,slots)
            for first,last in ((2,10),(10,18),(28,30)):
                c.api.commands([f'WRITE_REG R{r} {(r*73+seed)&255}' for r in range(first,last)])
            _,cycles=c.call('ComposeHeroRows',[(24,c.sym['s240_pair_lut']+1,2),
                 (22,c.sym['s240_pair_lut']+200,2),(20,seed%8,1),(18,seed//8,1),
                 (16,(0,128,133,255)[seed%4],1),(14,16,1)])
            actual=c.api.memory('SRAM',c.sym['s240_cache'],1952)
            assert c.api.memory('SRAM',c.sym['s240_pair_lut'],194)==art
            assert c.api.memory('SRAM',c.sym['s240_pair_lut']+200,12)==slots
            samples.append(dict(kind='hero',seed=seed,cycles=cycles,digest=hashlib.sha256(actual).hexdigest()))
        report=dict(binary_sha256=hashlib.sha256((game/'GAUNT128.UZE').read_bytes()).hexdigest(),
                    palette_stack_guard=palette_guard,hero_stack_guard=c.minimum_guard,samples=samples)
    (out/'result.json').write_text(json.dumps(report,indent=2)+'\n')
    return report


def main():
    p=argparse.ArgumentParser();p.add_argument('--baseline',required=True,type=Path)
    p.add_argument('--out',type=Path,default=ROOT/'build/128k-row-loop/native');args=p.parse_args()
    args.out.mkdir(parents=True,exist_ok=True)
    a=capture(args.baseline.resolve(),args.out/'baseline');b=capture(ROOT/'default',args.out/'candidate')
    savings={}
    for x,y in zip(a['samples'],b['samples']):
        assert {k:v for k,v in x.items() if k!='cycles'}=={k:v for k,v in y.items() if k!='cycles'}
        savings.setdefault(x['kind'],[]).append(x['cycles']-y['cycles'])
    assert savings['palette']==[64]*32,savings['palette']
    assert savings['hero']==[16]*64,savings['hero']
    report=dict(passed=True,cases=96,binary_sha256=b['binary_sha256'],cycles_saved=dict(palette=64,hero=16),
                palette_stack_guard=[a['palette_stack_guard'],b['palette_stack_guard']],
                hero_stack_guard=[a['hero_stack_guard'],b['hero_stack_guard']],
                scope='IRQ-off real-ROM components; independent palette oracle, source/cache equivalence, seeded saved registers, stack/ABI guards. No whole-frame timing claim.')
    (args.out/'comparison.json').write_text(json.dumps(report,indent=2)+'\n')
    print(json.dumps(report,indent=2))


if __name__=='__main__':main()
