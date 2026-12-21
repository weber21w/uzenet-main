"""Actual full37-byte player-context swap: output, ABI, guard and cycles."""
import argparse,hashlib,json,re
from pathlib import Path
from emulator_calls import Calls,ROOT


def capture(game,out):
    image=(game/'GAUNT128.UZE').read_bytes();samples=[]
    source=(ROOT/'actor-probes.S').read_text().split('.Lswap_fields:',1)[1]
    entries=[entry.strip() for line in source.splitlines() if line.strip().startswith('.word') for entry in line.split('.word',1)[1].split(',')]
    with Calls(game,out/'emulator') as c:
        assert Path(c.api.command('GET_ROM_INFO')['path']).resolve()==c.rom.resolve()
        c.api.command('WRITE_MEM IO 95 0')
        addresses=[]
        for entry in entries:
            length=2 if '+0x8000' in entry else 1
            parts=entry.replace('+0x8000','').split('+');base=c.sym[parts[0]]+(int(parts[1]) if len(parts)>1 else 0)
            addresses.extend(base+i for i in range(length))
        assert len(addresses)==len(set(addresses))==37
        def primary():return bytes(c.api.memory('SRAM',address,1)[0] for address in addresses)
        for seed in range(16):
            a=bytes((seed*29+i*37)&255 for i in range(37));b=bytes((seed*17+i*53)&255 for i in range(37))
            for address,value in zip(addresses,a):c.write('SRAM',address,bytes([value]))
            c.write('SRAM',c.sym['other'],b)
            for start in (2,10,28):
                c.api.commands([f'WRITE_REG R{r} {(r*73+seed*19)&255}' for r in range(start,min(start+8,18) if start<28 else 30)])
            _,cycles=c.call('PlayerSwap')
            assert primary()==b and c.api.memory('SRAM',c.sym['other'],37)==a
            _,reverse_cycles=c.call('PlayerSwap')
            assert primary()==a and c.api.memory('SRAM',c.sym['other'],37)==b
            samples.append(dict(seed=seed,cycles=cycles,reverse_cycles=reverse_cycles))
        report=dict(passed=True,cartridge_sha256=hashlib.sha256(image).hexdigest(),cases=len(samples),minimum_stack_guard=c.minimum_guard,samples=samples)
    (out/'result.json').write_text(json.dumps(report,indent=2)+'\n');return report


def main():
    parser=argparse.ArgumentParser();parser.add_argument('--baseline',required=True,type=Path);args=parser.parse_args()
    out=ROOT/'build/128k-busy-stalls/swap-native';out.mkdir(parents=True,exist_ok=True)
    a=capture(args.baseline.resolve(),out/'baseline');b=capture(ROOT/'default',out/'candidate')
    deltas=[y[k]-x[k] for x,y in zip(a['samples'],b['samples']) for k in ('cycles','reverse_cycles')]
    assert deltas==[-39]*32,deltas
    report=dict(passed=True,cartridge_sha256=b['cartridge_sha256'],baseline_sha256=a['cartridge_sha256'],cases=32,cycles_saved_per_call=39,before_stack_guard=a['minimum_stack_guard'],after_stack_guard=b['minimum_stack_guard'],scope='Actual37-byte player context, both sides, double-swap identity and ordinary ABI; ISR-free cycles, no frame-rate claim.')
    (out/'comparison.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))


if __name__=='__main__':main()
