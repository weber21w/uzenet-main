"""Check cartridge direction helpers against every bit index and nine directions."""
import argparse, hashlib, json
from pathlib import Path
from emulator_calls import Calls, ROOT


def capture(game, out):
    samples = []
    with Calls(game, out/'emulator') as c:
        c.api.command('WRITE_MEM IO 95 0')
        for bit in range(256):
            value, cycles = c.call('GameBit', [(24, bit, 1)])
            assert value == ((1 << bit) & 255), (bit, value)
            samples.append(dict(helper='GameBit', input=bit, value=value, cycles=cycles))
        faces = (5, 4, 3, 6, 4, 2, 7, 0, 1)
        for y in range(-1, 2):
            for x in range(-1, 2):
                value, cycles = c.call('Facing', [(24, x & 255, 1), (22, y & 255, 1)])
                assert value == faces[(y+1)*3+x+1], (x, y, value)
                samples.append(dict(helper='Facing', input=[x, y], value=value, cycles=cycles))
        report = dict(samples=samples, minimum_stack_guard=c.minimum_guard,
                      binary_sha256=hashlib.sha256((game/'GAUNT128.UZE').read_bytes()).hexdigest())
    (out/'result.json').write_text(json.dumps(report, indent=2)+'\n')
    return report


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--baseline', required=True, type=Path)
    parser.add_argument('--out', required=True, type=Path)
    args = parser.parse_args()
    args.out.mkdir(parents=True, exist_ok=True)
    a = capture(args.baseline.resolve(), args.out/'baseline')
    b = capture(ROOT/'default', args.out/'candidate')
    deltas = [v['cycles']-u['cycles'] for u, v in zip(a['samples'], b['samples'])]
    assert deltas == [-1]+[-3]*7+[0]*248+[-1]*9, deltas
    report = dict(passed=True, cases=265, binary_sha256=b['binary_sha256'],
                  before_stack_guard=a['minimum_stack_guard'], after_stack_guard=b['minimum_stack_guard'],
                  cycles_saved=dict(GameBit_zero=1, GameBit_one_through_seven=3,
                                    GameBit_out_of_range=0, Facing=1),
                  scope='All 256 bit inputs, all nine valid facing vectors, C ABI and stack guards; IRQ-off component timing.')
    (args.out/'comparison.json').write_text(json.dumps(report, indent=2)+'\n')
    print(json.dumps(report, indent=2))


if __name__ == '__main__':
    main()
