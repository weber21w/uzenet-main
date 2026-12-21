"""Check every transparency pattern and alpha index against independent pixels."""
import argparse,hashlib,json
from pathlib import Path
from emulator_calls import Calls,ROOT


def main():
    parser=argparse.ArgumentParser()
    parser.add_argument('--game',type=Path,default=ROOT/'build/full-color-256k/game')
    parser.add_argument('--out',type=Path,default=ROOT/'build/full-color-256k/merge-check')
    args=parser.parse_args();args.out.mkdir(parents=True,exist_ok=True)
    image=(args.game/'GAUNT256.UZE').read_bytes();samples=[]
    with Calls(args.game,args.out/'emulator',spiram_pages_mode=4,rom_name='GAUNT256.UZE') as c:
        c.api.commands(['WRITE_MEM IO 95 0','WRITE_MEM IO 129 0'])
        def table(name):return image[512+c.sym[name]:512+c.sym[name]+16]
        palette=table('fc_word_room_palette');source_palette=table('fc_word_actor_palette')
        inverse={value:n for n,value in enumerate(palette)}
        for mask in range(16):
            for color in range(16):
                # Rotate colors/backgrounds so every nibble position sees every
                # index, including opaque black and both LUT page/code edges.
                alpha=[((color+n*5)%15)+1 if mask>>n&1 else 0 for n in range(4)]
                background=[(color+n*7+mask)%16 for n in range(4)]
                page=13 if color&1 else 1;code=252 if mask&1 else 0
                data=bytearray(b'\xa5'*256);data[code:code+4]=bytes(palette[n] for n in background)
                c.write('SRAM',page*256,data)
                for start in (2,8,14,28):
                    c.api.commands([f'WRITE_REG R{r} {(r*71+mask*19+color*13)&255}' for r in range(start,min(start+6,18) if start<28 else 30)])
                key=sum(v<<shift for v,shift in zip(alpha,(12,8,4,0)))
                _,cycles=c.call('FullColorWordMerge',[(24,key,2),(22,page,1),(20,code,1)])
                regs=c.api.command('READ_REGS')['regs'];actual=regs[24]|regs[25]<<8
                expected=sum((inverse[source_palette[a]] if a else b)<<shift for a,b,shift in zip(alpha,background,(12,8,4,0)))
                assert actual==expected,('Merged alpha pixels',mask,color,actual,expected)
                assert c.api.memory('SRAM',page*256,256)==data,'Merge changed LUT bytes'
                samples.append(dict(mask=mask,color=color,opaque=mask.bit_count(),cycles=cycles))
        report=dict(passed=True,cartridge_sha256=hashlib.sha256(image).hexdigest(),cases=len(samples),
                    minimum_stack_guard=c.minimum_guard,samples=samples)
    (args.out/'result.json').write_text(json.dumps(report,indent=2)+'\n')
    print(json.dumps({k:v for k,v in report.items() if k!='samples'},indent=2))


if __name__=='__main__':main()
