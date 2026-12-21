"""Validate real-game HUD transposition, byte bounds, ABI and call timing."""
import argparse,hashlib,json,random
from pathlib import Path
from emulator_calls import Calls,ROOT


def main():
    parser=argparse.ArgumentParser()
    parser.add_argument('--game',type=Path,default=ROOT/'build/full-color-256k/game')
    parser.add_argument('--out',type=Path,default=ROOT/'build/full-color-256k/hud-build-check')
    args=parser.parse_args();args.out.mkdir(parents=True,exist_ok=True)
    cartridge=(args.game/'GAUNT256.UZE').read_bytes()
    samples=[];rng=random.Random(281)
    patterns=[bytes([glyph])*30 for glyph in range(47)]
    patterns += [bytes((n+shift)%47 for n in range(30)) for shift in range(8)]
    patterns += [bytes(rng.randrange(47) for _ in range(30)) for _ in range(16)]
    with Calls(args.game,args.out/'emulator',spiram_pages_mode=4,rom_name='GAUNT256.UZE') as c:
        c.api.commands(['WRITE_MEM IO 95 0','WRITE_MEM IO 129 0'])
        start=512+c.sym['fc_word_hud_font'];font=cartridge[start:start+47*8]
        assert len(font)==47*8
        source=c.sym['s240_hud_map']&4095
        assert not 0x500<=source<0x5f2,'Input must not overlap output/guards'
        for index,glyphs in enumerate(patterns):
            c.write('SRAM',source,glyphs);c.write('SRAM',0x500,b'\xa5'*242)
            for first in (2,10,16,28):
                c.api.commands([f'WRITE_REG R{r} {(r*71+index*29)&255}' for r in range(first,min(first+6,18) if first<28 else 30)])
            _,cycles=c.call('fc_hud_build',[(24,source,2)])
            expected=bytes(font[glyph*8+row] for row in range(8) for glyph in glyphs)
            assert c.api.memory('SRAM',0x500,242)==b'\xa5'+expected+b'\xa5',('HUD pixels/bounds',index)
            assert c.api.memory('SRAM',source,30)==glyphs,'HUD changed input glyphs'
            samples.append(dict(pattern=index,cycles=cycles))
        guard=c.minimum_guard
    report=dict(passed=True,cartridge_sha256=hashlib.sha256(cartridge).hexdigest(),cases=len(samples),
                minimum_stack_guard=guard,samples=samples)
    (args.out/'result.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))

if __name__=='__main__':main()
