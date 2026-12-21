"""Real-ROM contact and obstruction equivalence with SPI/cache/ABI guards."""
import argparse,hashlib,json
from pathlib import Path
from emulator_calls import Calls,ROOT
from bench_move_mask_native import fixture


def contact_oracle(mem,actors,x,y,skip):
    for n in range(2):
        slot=mem[0x100+(((x>>3)-n)&31)]
        while slot<128:
            if slot>=2 and slot+1!=skip and ((y-mem[0x500+slot])&255)<9:
                kind=mem[0x400+slot]
                anchor=(actors[slot*8]*4)&255 if kind==3 or 18<=kind<28 else mem[0x480+slot]
                if x>=anchor and x-anchor<(5 if kind==53 else 9):return slot+1
            slot=mem[0x380+slot]
    return 0


def capture(game,out):
    samples=[]
    with Calls(game,out/'emulator') as c:
        for a,v in ((95,0),(129,0),(76,80),(77,1)):
            c.api.command(f'WRITE_MEM IO {a} {v}')
        assert c.call('SpiRamInitGetSize')[0]==2
        mem,actors,positions=fixture(719)
        c.write('SPIRAM',96064,actors)
        c.write('SPIRAM',97088,mem)
        c.write('SPIRAM',88384,bytes(3840))
        c.write('SPIRAM',11840,bytes(3840))
        c.call('NesCache',[(24,1,1)])
        cache=c.api.memory('SRAM',c.sym['s240_cache'],1952)
        for index,(x,y) in enumerate(positions[::4]):
            for dy in (0,8,9):
                xx=(x*4+4)&255;yy=(y*4+dy)&255;skip=index*4+1 if dy==8 else 0
                for first,last in ((2,10),(10,18),(28,30)):
                    c.api.commands([f'WRITE_REG R{r} {(r*73+index)&255}' for r in range(first,last)])
                result,cycles=c.call('ContactAt',[(24,xx,1),(22,yy,1),(20,skip,1)])
                assert result==contact_oracle(mem,actors,xx,yy,skip),(index,dy,result)
                samples.append(dict(kind='contact',index=index,dy=dy,result=result,cycles=cycles))
            for fine in (0,7):
                c.put('player_px',(x*8+24)&511,2);c.put('player_py',min(464,y*8+24),2)
                for first,last in ((2,10),(10,18),(28,30)):
                    c.api.commands([f'WRITE_REG R{r} {(r*73+index)&255}' for r in range(first,last)])
                _,cycles=c.call('PlayerObstruction',[(24,(x*8+fine)&511,2),(22,min(464,y*8+fine),2)])
                regs=c.api.command('READ_REGS')['regs']
                result=regs[24]+256*regs[25]
                samples.append(dict(kind='obstruction',index=index,fine=fine,result=result,cycles=cycles))
        for slot in (2,63,64,127):
            for kind in (0,3,18,21,27,28,53,255):
                # MoveMask/ContactAt retain private state across this leaf chain.
                c.api.commands([f'WRITE_REG R{r} {value}' for r,value in ((19,173),(20,91),(21,67),(26,143),(27,29))])
                result,cycles=c.call('MovingX',[(24,slot,1),(22,kind,1),(18,9,1)])
                regs=c.api.command('READ_REGS')['regs']
                assert all(regs[r]==value for r,value in ((19,173),(20,91),(21,67),(26,143),(27,29))), 'MovingX private register contract'
                expected=(actors[slot*8]*4)&255 if kind==3 or 18<=kind<28 else mem[0x480+slot]
                assert result==expected,(slot,kind,result,expected)
                samples.append(dict(kind='moving-x',slot=slot,actor_kind=kind,result=result,cycles=cycles))
        assert c.api.memory('SRAM',c.sym['s240_cache'],1952)==cache
        assert c.api.memory('SPIRAM',97088,2048)==mem
        assert c.api.memory('SPIRAM',96064,1024)==actors
        report=dict(binary_sha256=hashlib.sha256((game/'GAUNT128.UZE').read_bytes()).hexdigest(),
                    minimum_stack_guard=c.minimum_guard,samples=samples)
    (out/'result.json').write_text(json.dumps(report,indent=2)+'\n')
    return report


def main():
    p=argparse.ArgumentParser();p.add_argument('--baseline',required=True,type=Path)
    p.add_argument('--out',type=Path,default=ROOT/'build/128k-collision-pass/native');args=p.parse_args()
    args.out.mkdir(parents=True,exist_ok=True)
    a=capture(args.baseline.resolve(),args.out/'baseline')
    b=capture(ROOT/'default',args.out/'candidate')
    savings={}
    for x,y in zip(a['samples'],b['samples']):
        assert {k:v for k,v in x.items() if k!='cycles'}=={k:v for k,v in y.items() if k!='cycles'}
        assert x['cycles']>=y['cycles'],(x,y)
        savings.setdefault(x['kind'],[]).append(x['cycles']-y['cycles'])
    r=dict(passed=True,binary_sha256=b['binary_sha256'],cases=len(b['samples']),
           savings={k:dict(cases=len(v),min=min(v),max=max(v),improved=sum(n>0 for n in v)) for k,v in savings.items()},
           stack_guards=[a['minimum_stack_guard'],b['minimum_stack_guard']],
           scope='IRQ-off actual contact/obstruction calls: contact oracle, exact before/after word results, read-only cache/SPI and seeded saved-register ABI. Full collision rules covered by retained-C units.')
    (args.out/'comparison.json').write_text(json.dumps(r,indent=2)+'\n');print(json.dumps(r,indent=2))


if __name__=='__main__':main()
