"""Compare every exported enemy CHR tile and direction table with the ROM."""
from level_pack import read_level_pack
import json
from pathlib import Path

ROOT=Path(__file__).resolve().parents[1]

def main():
    chr_rom=(ROOT/'assets/Gauntlet (USA).nes').read_bytes()[16+131072:]
    checked=0
    entries=[(level,ROOT/f'build/levels/{level:03d}',ROOT/'default') for level in range(101)]
    entries.extend((row['level'],ROOT/f"build/level-variants/{row['level']:03d}-{row['variant']:02d}",ROOT/f"build/exit-packs/{row['level']:03d}-{row['variant']:02d}") for row in (json.loads(line) for line in (ROOT/'build/level-variants/metadata.jsonl').read_text().splitlines()))
    for level,source,output in entries:
        cpu=source.with_suffix('.cpu').read_bytes()
        pack=read_level_pack(output/f'LVL{level:03d}.DAT')
        meta=json.loads((output/f'level{level+1}.json').read_text())
        ppu=source.with_suffix('.ppu').read_bytes()
        live=set(cpu[0x402:0x480])
        live.update(18+(kind-28)//3 for kind in live.copy() if (28<=kind<=36 or 43<=kind<=45))
        for kind in (18,19,20,22,23):
            if kind not in live:continue
            base=cpu[0xbf92+(kind-18)*6+cpu[11]//2]
            if not base:
                base=cpu[0xbf92+(kind-18)*6+cpu[12]//2]
                if base:base+=16
            if not base:continue
            for direction in range(8):
                index=base+direction
                art=bytes([cpu[a+index] for a in (0xb54e,0xb62b,0xb708,0xb7e5)]+[cpu[0xb942+index]&3])
                start=(meta['regions']['LEVEL_SORCERER_ART'] if kind==22 else 16192+(1 if kind==23 else kind-18)*40)+direction*5
                assert pack[start:start+5]==art,(level,kind,direction)
                for tile in art[:4]:
                    assert tile!=meta['marker_tile'],(level,kind,direction,'marker',tile)
                    address=cpu[11 if tile<192 else 12]*1024+(tile%64)*16
                    expected=bytearray()
                    for y in range(8):
                        pixels=[((chr_rom[address+y]>>(7-x))&1)|(((chr_rom[address+y+8]>>(7-x))&1)<<1) for x in range(8)]
                        expected.extend(sum(pixels[h+j]<<(6-2*j) for j in range(4)) for h in (0,4))
                    assert pack[32+tile*16:32+(tile+1)*16]==expected,(level,kind,direction,tile)
                    checked+=1
        # Covered generator families: reachable damage stages and every dragon-tail frame
        # must survive sprite baking, including currently off-screen artwork.
        stages={28+(k-28)//3*3+d for k in live if (28<=k<=36 or 43<=k<=45) for d in range((k-28)%3+1)}
        entries_bg=[(k,cpu[0xbb90+k],107424+k*5) for k in sorted(stages)]
        if 72 in live:entries_bg.extend((72,cpu[0xbbd8]+f,97408+f*5) for f in range(8))
        for kind,index,start in entries_bg:
            art=bytes([cpu[a+index] for a in (0xb54e,0xb62b,0xb708,0xb7e5)]+[cpu[0xb942+index]&3])
            assert pack[start:start+5]==art,(level,kind,index,'descriptor')
            for tile in art[:4]:
                raw=ppu[0x1000+tile*16:0x1010+tile*16] if tile<128 else chr_rom[cpu[11 if tile<192 else 12]*1024+(tile%64)*16:cpu[11 if tile<192 else 12]*1024+(tile%64)*16+16]
                expected=bytes(sum((((raw[y]>>(7-x))&1)|(((raw[y+8]>>(7-x))&1)<<1))<<(6-2*(x%4)) for x in range(h,h+4)) for y in range(8) for h in (0,4))
                assert pack[32+tile*16:32+(tile+1)*16]==expected,(level,kind,index,tile,'background frame overwritten')
                checked+=1
    report=dict(passed=True,levels=101,exit_variants=len(entries)-101,enemy_tiles_checked=checked,directions_checked=checked//4)
    (ROOT/'build/level-art-checks.json').write_text(json.dumps(report,indent=2))
    print(json.dumps(report,indent=2))

if __name__=='__main__':main()
