"""Native palette construction/load, all pair offsets and exact RAM guards."""
import hashlib,json,random,re,struct,subprocess,zlib
from pathlib import Path
from emulator_calls import Calls,ROOT,OUT as FIRMWARE

OUT=ROOT/'build/full-color-256k/palette-probe'
def main():
    OUT.mkdir(parents=True,exist_ok=True)
    symbols=(FIRMWARE/'Gauntlet.sym').read_text()
    sym={v[2]:int(v[0],16) for line in symbols.splitlines() if len(v:=line.split())==3}
    def avr(*args):return subprocess.check_output(['wsl','--exec',*args],cwd=ROOT,text=True)
    stem='build/full-color-256k/palette-probe/'
    avr('avr-gcc','-mmcu=atmega644','-nostdlib','-nostartfiles',f'-Wl,-Ttext={sym["Dragon"]:#x}',
        '-Wl,-e,FullColorPaletteBuild',f'-DFC_PAIR_DECODE={sym["pair_decode"]}',
        f'-Wl,--defsym,SpiRamReadInto={sym["SpiRamReadInto"]}',
        'experiments/full-color/palette-build.S','-o',stem+'probe.elf')
    avr('avr-objcopy','-O','binary',stem+'probe.elf',stem+'probe.bin')
    linked=avr('avr-nm',stem+'probe.elf')
    code=(OUT/'probe.bin').read_bytes();assert len(code)<=468
    original=(FIRMWARE/'GAUNT128.UZE').read_bytes();rom=bytearray(original)
    rom[512+sym['Dragon']:512+sym['Dragon']+len(code)]=code
    size=struct.unpack_from('<I',rom,8)[0];struct.pack_into('<I',rom,334,zlib.crc32(rom[512:512+size]))
    (OUT/'GAUNT128.UZE').write_bytes(rom);(OUT/'Gauntlet.sym').write_text(symbols+'\n'+linked)
    codec=(ROOT/'player_codec.h').read_text()
    seq=list(map(int,re.search(r'pair_sequence\[257\].*?=\{([^}]+)',codec)[1].split(',')))
    encode=list(map(int,re.search(r'pair_encode\[256\].*?=\{([^}]+)',codec)[1].split(',')))
    rng=random.Random(257)
    palettes=[bytes(16),bytes([255])*16,bytes(range(16)),bytes(range(240,256))]
    palettes+=[bytes(rng.randrange(256) for _ in range(16)) for _ in range(60)]
    timings={};cases=0
    with Calls(OUT,OUT/'emulator',spiram_pages_mode=4) as c:
        assert c.call('SpiRamInitGetSize')[0]==4
        c.api.command('WRITE_MEM IO 95 0');c.put('s240_enabled',0);c.put('s240_busy',1)
        for entry in ('FullColorPaletteBuild','FullColorPaletteLoad'):
            elapsed=[]
            for palette in palettes:
                source=0x5f8 if entry.endswith('Build') and cases&1 else 0x5f0
                start=source-0x100
                initial=bytearray(rng.randrange(256) for _ in range(3328))
                initial[start:start+16]=palette if entry.endswith('Build') else bytes(v^255 for v in palette)
                expected=initial.copy();expected[0x300:0x401]=bytes(palette[i] for i in seq)
                if entry.endswith('Load'):expected[0x4f0:0x500]=palette
                c.write('SRAM',0x100,initial);c.write('SPIRAM',223840,palette)
                _,cycles=c.call(entry,[(24,source,2)])
                actual=c.api.memory('SRAM',0x100,3328)
                assert actual==expected,(entry,cases,[(hex(0x100+i),a,b) for i,(a,b) in enumerate(zip(actual,expected)) if a!=b][:8])
                lut=actual[0x300:0x401]
                for a in range(16):
                    for b in range(16):
                        at=encode[a*16+b];assert lut[at:at+2]==bytes([palette[a],palette[b]])
                elapsed.append(cycles);cases+=1
            timings[entry]=dict(min=min(elapsed),max=max(elapsed))
        guard=c.minimum_guard
    assert (FIRMWARE/'GAUNT128.UZE').read_bytes()==original
    result=dict(passed=True,palettes=len(palettes),cases=cases,pairs_checked=cases*256,
                code_bytes=len(code),cycles=timings,minimum_stack_guard=guard,static_sram_added=0,source_page_crossing=True,
                normal_uze_sha256=hashlib.sha256(original).hexdigest(),
                scope='Native direct/SPI palette helpers and full 3328-byte video guards; scene admission tested separately')
    (OUT/'result.json').write_text(json.dumps(result,indent=2)+'\n');print(json.dumps(result,indent=2))

if __name__=='__main__':main()
