"""Actual perimeter scan against an independent oracle, with ABI/stack checks."""
import argparse, hashlib, json, random
from pathlib import Path
from emulator_calls import Calls, ROOT

OFFSETS = (0x00,0x10,0x20,0x30,0x40,0x01,0x41,0x02,0x42,0x03,0x43,0x04,0x14,0x24,0x34,0x44)
BITS = (32,48,56,24,8,96,12,224,14,192,6,128,129,131,3,2)


def fixture(seed):
    rng = random.Random(seed)
    mem = bytearray(2048)
    actors = bytearray(1024)
    mem[0x100:0x120] = bytes([128])*32
    mem[0x380:0x400] = bytes([128])*128
    positions = []
    for slot in range(128):
        kind = (0,3,18,19,20,21,22,24,25,26,27,47,53)[slot%13]
        x, y = rng.randrange(64), rng.randrange(64)
        mem[0x400+slot] = kind
        mem[0x480+slot] = rng.randrange(256) if kind == 3 or 18 <= kind < 28 else x*4
        mem[0x500+slot] = y*4+rng.randrange(4)
        actors[slot*8] = x
        col = x//2
        mem[0x380+slot] = mem[0x100+col]
        mem[0x100+col] = slot
        positions.append((x,y))
    return mem, actors, positions


def oracle(mem, actors, x, y, skip):
    blocked = 0
    for offset, bits in zip(OFFSETS, BITS):
        xx, yy = (x+(offset>>4)-2)&63, (y+(offset&15)-2)&63
        hit = 0
        if not ((xx|yy)&1):
            hit = mem[0x300+(yy//2)*4+xx//16] & (1 << ((xx//2)&7))
        if not hit:
            slot = mem[0x100+xx//2]
            while slot < 128:
                if slot >= 2 and slot != skip and (mem[0x500+slot]&252) == yy*4:
                    kind = mem[0x400+slot]
                    ox = actors[slot*8] if kind == 3 or 18 <= kind < 28 else mem[0x480+slot]//4
                    if ox == xx:
                        hit = kind
                        break
                slot = mem[0x380+slot]
        if hit:
            blocked |= bits
    return blocked ^ 255


def capture(game, out, direction_filtered=False):
    samples = []
    with Calls(game, out/'emulator') as c:
        assert Path(c.api.command('GET_ROM_INFO')['path']).resolve() == c.rom.resolve()
        for address, value in ((95,0),(129,0),(76,80),(77,1)):
            c.api.command(f'WRITE_MEM IO {address} {value}')
        assert c.call('SpiRamInitGetSize')[0] == 2
        cache = c.sym['s240_cache']
        for seed in (719, 127):
            mem, actors, positions = fixture(seed)
            c.write('SPIRAM',96064,actors)
            for walls in ('clear','full','mixed'):
                rng = random.Random(seed)
                mem[0x300:0x380] = (bytes(128) if walls=='clear' else bytes([255])*128 if walls=='full'
                                           else bytes(rng.randrange(256) for _ in range(128)))
                c.write('SPIRAM',97088,mem)
                c.call('NesCache',[(24,1,1)])
                before = c.api.memory('SRAM',cache,1952)
                inputs = [(x,y,s) for x,y in ((0,0),(63,63),(0,63),(63,0),(31,31)) for s in (2,127)]
                inputs += [((x+2)&63,(y+2)&63,s) for s,(x,y) in enumerate(positions) if s%7==0]
                for x,y,skip in inputs:
                    # Seed the callee-saved registers, including the new mask register.
                    for first,last in ((2,10),(10,18),(28,30)):
                        c.api.commands([f'WRITE_REG R{r} {(r*73+seed)&255}' for r in range(first,last)])
                    arguments=[(24,x,1),(22,y,1),(20,skip,1)]
                    direction=(x+y+skip)&7
                    if direction_filtered:arguments.append((18,direction,1))
                    actual,cycles = c.call('MoveMaskForDirection' if direction_filtered else 'MoveMask',arguments)
                    expected = oracle(mem,actors,x,y,skip)
                    if direction_filtered:expected&=(1,7,4,28,16,112,64,193)[direction]
                    assert actual == expected, (seed,walls,x,y,skip,actual,expected)
                    samples.append(dict(seed=seed,walls=walls,x=x,y=y,skip=skip,result=actual,cycles=cycles))
                assert c.api.memory('SRAM',cache,1952) == before, 'cache mutation'
                assert c.api.memory('SPIRAM',97088,2048) == mem, 'NES memory mutation'
                assert c.api.memory('SPIRAM',96064,1024) == actors, 'actor mutation'
        report = dict(passed=True,binary_sha256=hashlib.sha256((game/'GAUNT128.UZE').read_bytes()).hexdigest(),
                      cases=len(samples),minimum_stack_guard=c.minimum_guard,samples=samples)
    (out/'result.json').write_text(json.dumps(report,indent=2)+'\n')
    return report


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--baseline',required=True,type=Path)
    parser.add_argument('--direction-filtered',action='store_true')
    parser.add_argument('--compare-only',action='store_true',help='Recheck previously captured baseline/candidate samples')
    parser.add_argument('--out',type=Path,default=ROOT/'build/128k-movement-mask/native')
    args = parser.parse_args()
    args.out.mkdir(parents=True,exist_ok=True)
    if args.compare_only:
        a = json.loads((args.out/'baseline/result.json').read_text())
        b = json.loads((args.out/'candidate/result.json').read_text())
        assert a['passed'] and b['passed']
        assert a['binary_sha256']==hashlib.sha256((args.baseline/'GAUNT128.UZE').read_bytes()).hexdigest()
        assert b['binary_sha256']==hashlib.sha256((ROOT/'default/GAUNT128.UZE').read_bytes()).hexdigest()
    else:
        a = capture(args.baseline.resolve(),args.out/'baseline',args.direction_filtered)
        b = capture(ROOT/'default',args.out/'candidate',args.direction_filtered)
    assert len(a['samples']) == len(b['samples'])
    deltas = []
    for x,y in zip(a['samples'],b['samples']):
        assert {k:v for k,v in x.items() if k!='cycles'} == {k:v for k,v in y.items() if k!='cycles'}
        deltas.append(y['cycles']-x['cycles'])
    assert max(deltas) <= 0 and min(deltas) < 0, deltas
    report = dict(passed=True,cases=len(deltas),direction_filtered=args.direction_filtered,binary_sha256=b['binary_sha256'],
                  min_cycle_delta=min(deltas),max_cycle_delta=max(deltas),
                  improved_cases=sum(delta<0 for delta in deltas),unchanged_cases=sum(delta==0 for delta in deltas),
                  before_stack_guard=a['minimum_stack_guard'],after_stack_guard=b['minimum_stack_guard'],
                  scope='Actual SPI-backed actor probes, clear/full/mixed terrain, seams, both cache bands, exclusions, independent oracle, ABI and unchanged state. IRQ-off component timing.')
    (args.out/'comparison.json').write_text(json.dumps(report,indent=2)+'\n')
    print(json.dumps(report,indent=2))


if __name__=='__main__':
    main()
