"""Check actual cartridge timer saturation, untouched cache, ABI and cycles."""
import argparse, hashlib, json
from pathlib import Path
from emulator_calls import Calls, ROOT


def capture(game, out):
    samples = []
    with Calls(game, out/'emulator') as c:
        assert Path(c.api.command('GET_ROM_INFO')['path']).resolve() == c.rom.resolve()
        c.api.command('WRITE_MEM IO 95 0')
        cache = c.sym['s240_cache']
        for seed in range(258):
            # Every timer lane sees all 256 byte values, followed by the
            # all-zero and all-255 cases. Guard the entire remaining cache.
            initial = bytes((i*37+seed)&255 for i in range(1952))
            if seed >= 256:
                initial = bytes([0 if seed==256 else 255])*1952
            expected = bytearray(initial)
            for band in (1536+40,1792+40):
                for i in range(band,band+64):
                    expected[i] = max(0,expected[i]-1)
            c.write('SRAM',cache,initial)
            for first,last in ((2,10),(10,18),(28,30)):
                c.api.commands([f'WRITE_REG R{r} {(r*73+seed)&255}' for r in range(first,last)])
            _,cycles = c.call('ActorTimers')
            actual = c.api.memory('SRAM',cache,1952)
            assert actual == expected, (seed,next(i for i,(a,b) in enumerate(zip(actual,expected)) if a!=b))
            samples.append(dict(seed=seed,cycles=cycles))
        report = dict(passed=True,cases=len(samples),timer_values_checked=len(samples)*128,
                      binary_sha256=hashlib.sha256((game/'GAUNT128.UZE').read_bytes()).hexdigest(),
                      minimum_stack_guard=c.minimum_guard,samples=samples)
    (out/'result.json').write_text(json.dumps(report,indent=2)+'\n')
    return report


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--baseline',required=True,type=Path)
    parser.add_argument('--out',type=Path,default=ROOT/'build/128k-timer-pairs/native')
    parser.add_argument('--expected-saving',type=int,default=192)
    args = parser.parse_args()
    args.out.mkdir(parents=True,exist_ok=True)
    a = capture(args.baseline.resolve(),args.out/'baseline')
    b = capture(ROOT/'default',args.out/'candidate')
    deltas = [y['cycles']-x['cycles'] for x,y in zip(a['samples'],b['samples'])]
    assert len(deltas)==258 and deltas==[-args.expected_saving]*258, deltas
    report = dict(passed=True,cases=258,timer_values_checked=b['timer_values_checked'],
                  binary_sha256=b['binary_sha256'],cycles_saved_per_call=args.expected_saving,
                  before_stack_guard=a['minimum_stack_guard'],after_stack_guard=b['minimum_stack_guard'],
                  scope='All 256 byte values at each of 128 timer positions, all-zero/all-255, full cache guards and C ABI. IRQ-off component timing.')
    (args.out/'comparison.json').write_text(json.dumps(report,indent=2)+'\n')
    print(json.dumps(report,indent=2))


if __name__=='__main__':
    main()
