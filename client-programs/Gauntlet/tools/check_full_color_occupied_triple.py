"""Real-cartridge three-cell occupancy, circular seams, bitmap guards and ABI."""
import argparse,hashlib,json
from pathlib import Path
from emulator_calls import Calls,ROOT
from full_color_word_assets import LAYOUT


def main():
    parser=argparse.ArgumentParser()
    parser.add_argument('--game',type=Path,default=ROOT/'build/full-color-256k/game')
    parser.add_argument('--out',type=Path,default=ROOT/'build/full-color-256k/occupied-triple-check')
    parser.add_argument('--baseline',action='store_true',help='Original pair then single-cell check')
    args=parser.parse_args();args.out.mkdir(parents=True,exist_ok=True)
    image=(args.game/'GAUNT256.UZE').read_bytes();base=LAYOUT['FC_WORD_DIRTY_BASE'];samples=[]
    fixtures=[(x,y,pattern) for y in (0,24,25,59) for x in range(64) for pattern in range(8)]
    fixtures.extend((x,y,(x*3+y)&7) for y in (49,50,255) for x in range(64))
    with Calls(args.game,args.out/'emulator',spiram_pages_mode=4,rom_name='GAUNT256.UZE') as c:
        c.api.commands(['WRITE_MEM IO 95 0','WRITE_MEM IO 129 0'])
        assert c.call('SpiRamInitGetSize')[0]==4
        expected=bytearray(b'\xa5'+bytes(100)+b'\x5a');c.write('SPIRAM',base-1,expected)
        for index,(x,y,pattern) in enumerate(fixtures):
            # Set every unrelated bit, so a widened mask produces false hits.
            bits=(1<<32)-1
            for dx in range(3):
                bit=1<<((x+dx)&31);bits&=~bit
                if pattern>>dx&1:bits|=bit
            offset=(y%25)*4;data=bits.to_bytes(4,'little')
            expected[offset+1:offset+5]=data;c.write('SPIRAM',base+offset,data)
            for start in (2,10,28):
                c.api.commands([f'WRITE_REG R{r} {(r*71+index*19)&255}' for r in range(start,min(start+8,18) if start<28 else 30)])
            if args.baseline:
                result,cycles=c.call('FullColorWordOccupiedPair',[(24,x,1),(22,y,1)])
                if not result:
                    result,extra=c.call('FullColorWordOccupied',[(24,(x+2)&63,1),(22,y,1)]);cycles+=extra
            else:result,cycles=c.call('FullColorWordOccupiedTriple',[(24,x,1),(22,y,1)])
            assert bool(result)==bool(pattern),('Three-cell occupancy',x,y,pattern,result)
            assert c.api.memory('SPIRAM',base-1,102)==expected,('Bitmap/neighbor guards changed',x,y,pattern)
            samples.append(dict(x=x,y=y,pattern=pattern,cycles=cycles))
        guard=c.minimum_guard
    report=dict(passed=True,cartridge_sha256=hashlib.sha256(image).hexdigest(),cases=len(samples),baseline=args.baseline,minimum_stack_guard=guard,samples=samples)
    (args.out/'result.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items() if k!='samples'},indent=2))

if __name__=='__main__':main()
