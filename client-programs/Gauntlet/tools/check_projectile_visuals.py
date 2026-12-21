"""Current ten-slot shot ordering and real AVR two-plane projectile artwork."""
import hashlib,json
from emulator_calls import Calls,ROOT
from check_projectile_cull_units import run_suite
from level_pack import read_level_pack


def main():
    out=ROOT/'build/projectile-visuals';out.mkdir(parents=True,exist_ok=True)
    pack=read_level_pack(ROOT/'default/LVL000.DAT')
    offsets=json.loads((ROOT/'default/level1.json').read_text())['regions']
    at=offsets['LEVEL_NES_CHR']+0x5b0;raw=pack[at:at+16]
    assert len(raw)==16
    expected=bytearray()
    for y in range(8):
        colors=[14 if raw[y]&(128>>x) else 15 if raw[y+8]&(128>>x) else 0 for x in range(8)]
        expected.extend(colors[x]*16+colors[x+1] for x in range(0,8,2))
    assert 14 in [n for v in expected for n in (v>>4,v&15)]
    assert 15 in [n for v in expected for n in (v>>4,v&15)]
    with Calls(ROOT/'default',out/'art-emulator') as c:
        c.api.commands(['WRITE_MEM IO 95 0','WRITE_MEM IO 129 0'])
        assert c.call('SpiRamInitGetSize')[0]==2
        c.write('SPIRAM',106836,raw)
        c.write('SRAM',c.sym['s240_pair_lut'],bytes([0xa5])*154)
        c.call('FireballArt')
        assert c.api.memory('SRAM',c.sym['s240_pair_lut'],32)==expected
        assert c.api.memory('SRAM',c.sym['s240_pair_lut']+153,1)==b'\0'
        guard=c.minimum_guard
    ordering=run_suite('shot-draw')
    report=dict(passed=True,binary_sha256=hashlib.sha256((ROOT/'default/GAUNT128.UZE').read_bytes()).hexdigest(),
        ordering_cases=ordering['cases'],art_bytes_verified=32,core_index=14,edge_index=15,minimum_stack_guard=guard,
        scope='Actual AVR FireballArt versus independent NES bitplane decode; ten-slot rotation/parity/budget reference fixture with mock leaves')
    (ROOT/'build/projectile-visuals.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))


if __name__=='__main__':main()
