"""Real-game DAC expansion: all nibble values/positions and byte guards.

Compare against the room asset palette, poisoning obsolete palette scratch
in the new build. Old builds can initialize RAM with --ram-palette.
"""
import argparse,hashlib,json,random,struct
from pathlib import Path
from emulator_calls import Calls,ROOT
from full_color_word_assets import OUT as ASSETS,INDEX


def main():
    parser=argparse.ArgumentParser()
    parser.add_argument('--game',type=Path,default=ROOT/'build/full-color-256k/game')
    parser.add_argument('--out',type=Path,default=ROOT/'build/full-color-256k/word-colors-check')
    parser.add_argument('--ram-palette',action='store_true')
    options=parser.parse_args();options.out.mkdir(parents=True,exist_ok=True)
    cartridge=(options.game/'GAUNT256.UZE').read_bytes()
    catalog=(ASSETS/'FCLEVEL.DAT').read_bytes();_,_,_,at,_=INDEX.unpack_from(catalog,16)
    palette=catalog[at+12+3840:at+12+3856]
    keys=[n<<shift for shift in (12,8,4,0) for n in range(16)]
    keys += [n*0x1111 for n in range(16)]
    rng=random.Random(1617);keys += [rng.randrange(65536) for _ in range(32)]
    samples=[]
    with Calls(options.game,options.out/'emulator',spiram_pages_mode=4,rom_name='GAUNT256.UZE') as c:
        c.api.commands(['WRITE_MEM IO 95 0','WRITE_MEM IO 129 0'])
        at=512+c.sym['fc_word_room_palette'];assert cartridge[at:at+16]==palette
        assert c.sym['fc_word_room_palette']%16==0,'Nibble OR addressing requires16-byte alignment'
        for page in (1,13):
            for code in (0,252):
                for index,key in enumerate(keys):
                    scratch=palette if options.ram_palette else bytes((n*71+index*19)&255 for n in range(16))
                    c.write('SRAM',page*256,b'\xa5'*256);c.write('SRAM',0x580,scratch)
                    c.write('SRAM',0x59b,b'\xa5'*6)
                    for start in (2,8,14,28):
                        c.api.commands([f'WRITE_REG R{r} {(r*73+index*23)&255}' for r in range(start,min(start+6,18) if start<28 else 30)])
                    _,cycles=c.call('FullColorWordColors',[(24,key,2),(22,page,1),(20,code,1)])
                    colors=bytes(palette[(key>>shift)&15] for shift in (12,8,4,0))
                    expected=bytearray(b'\xa5'*256);expected[code:code+4]=colors
                    assert c.api.memory('SRAM',page*256,256)==expected,('DAC colors/page bounds',page,code,key)
                    assert c.api.memory('SRAM',0x59b,6)==b'\xa5'+colors+b'\xa5',('Shadow staging/bounds',key)
                    assert c.api.memory('SRAM',0x580,16)==scratch,'Encoder changed palette scratch'
                    samples.append(dict(page=page,code=code,key=key,cycles=cycles))
        guard=c.minimum_guard
    report=dict(passed=True,cartridge_sha256=hashlib.sha256(cartridge).hexdigest(),cases=len(samples),minimum_stack_guard=guard,ram_palette=options.ram_palette,samples=samples)
    (options.out/'result.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items() if k!='samples'},indent=2))

if __name__=='__main__':main()
