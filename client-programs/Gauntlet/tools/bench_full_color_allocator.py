"""Native production SPI background allocation, all 64 slots and full guards."""
import hashlib,json,random,struct,subprocess,zlib
from emulator_calls import Calls,ROOT,OUT as FIRMWARE
from full_color_spi_layout import VALUES as LAYOUT,describe

OUT=ROOT/'build/full-color-256k/allocator-probe'


def main():
    OUT.mkdir(parents=True,exist_ok=True)
    symbols=(FIRMWARE/'Gauntlet.sym').read_text()
    sym={v[2]:int(v[0],16) for line in symbols.splitlines() if len(v:=line.split())==3}
    def avr(*args):return subprocess.check_output(['wsl','--exec',*args],cwd=ROOT,text=True)
    stem=OUT.relative_to(ROOT).as_posix()+'/'
    avr('avr-gcc','-mmcu=atmega644','-nostdlib','-nostartfiles',
        f'-Wl,-Ttext={sym["Dragon"]:#x}','-Wl,-e,FullColorWindowAllocate',
        '-DFC_PRODUCTION_SPI=1','-DFC_WORLD_MAP=1','-DFC_RAM_PATTERN_COUNT=64',
        '-DFC_BACKGROUND_GROUP_COUNT=64','-DFC_SHARED_STREAM_BEGIN=1',
        f'-DFC_LAST_ROW={sym["s240_last_map"]&65535}','-Wl,--defsym,s240_cache=0x600',
        'experiments/full-color/window-allocate.S','experiments/full-color/color-tile-load.S',
        'experiments/full-color/tile-stream.S','-o',stem+'probe.elf')
    avr('avr-objcopy','-O','binary',stem+'probe.elf',stem+'probe.bin')
    code=(OUT/'probe.bin').read_bytes()
    assert len(code)<=sym['Lobber']-sym['Dragon'],'Allocator probe overlaps active helpers'
    original=(FIRMWARE/'GAUNT128.UZE').read_bytes();rom=bytearray(original)
    rom[512+sym['Dragon']:512+sym['Dragon']+len(code)]=code
    size=struct.unpack_from('<I',rom,8)[0]
    struct.pack_into('<I',rom,334,zlib.crc32(rom[512:512+size]))
    (OUT/'GAUNT128.UZE').write_bytes(rom)
    (OUT/'Gauntlet.sym').write_text(symbols+'\n'+avr('avr-nm',stem+'probe.elf'))
    rng=random.Random(25664);order=list(range(64));rng.shuffle(order)
    cases=[('flash-only',[64+i%64 for i in range(775)]),
           ('all-64',list(range(64))+list(range(64))+[127]*647),
           ('permuted-64',order+order[::-1]+[64]*647),
           ('sparse',[63,0,63,17,0,17]+[95]*769)]
    initial_spi=bytearray((i*19+(i>>9)+71)&255 for i in range(LAYOUT['FC_SPI_BYTES']))
    base=LAYOUT['FC_BACKGROUNDS_BASE']
    bank=bytes((i*37+(i//32)*53)&255 for i in range(2048))
    initial_spi[base:base+len(bank)]=bank
    rows=[]
    with Calls(OUT,OUT/'emulator',spiram_pages_mode=4) as c:
        assert c.call('SpiRamInitGetSize')[0]==4
        c.put('s240_enabled',0);c.put('s240_busy',1)
        c.api.command('WRITE_MEM IO 95 0')
        c.write('SPIRAM',0,initial_spi)
        for name,ids in cases:
            before=bytearray(rng.randrange(256) for _ in range(3328));expected=before.copy()
            before[:744]=bytes(ids[:744]);expected[:744]=bytes(ids[:744])
            c.write('SRAM',0x100,before);c.write('SRAM',sym['s240_last_map'],bytes(ids[744:]))
            slots=[];mapped=[]
            expected[0x401:0x441]=bytes([255])*64
            expected[0x481:0x4c1]=bytes([255])*64
            for tile in ids:
                if tile>=64:mapped.append(tile);continue
                if tile not in slots:
                    slot=len(slots);slots.append(tile);expected[0x401+tile]=slot
                    for y in range(8):
                        at=0x500+y*256+slot*4
                        expected[at:at+4]=bank[tile*32+y*4:tile*32+y*4+4]
                mapped.append(slots.index(tile))
            expected[:744]=bytes(mapped[:744])
            count,cycles=c.call('FullColorWindowAllocate')
            assert count==len(slots),(name,'allocation count',count,len(slots))
            assert c.api.memory('SRAM',0x100,3328)==expected,(name,'video/cache/dictionary guards')
            assert c.api.memory('SRAM',sym['s240_last_map'],31)==bytes(mapped[744:])
            assert c.api.memory('SPIRAM',0,len(initial_spi))==initial_spi,(name,'SPI guards')
            rows.append(dict(case=name,slots=count,cycles=cycles))
        guard=c.minimum_guard
    assert (FIRMWARE/'GAUNT128.UZE').read_bytes()==original
    result=dict(passed=True,cases=rows,code_bytes=len(code),static_sram_added=0,
                production_spi_layout=describe(),full_spi_guards=True,minimum_stack_guard=guard,
                normal_uze_sha256=hashlib.sha256(original).hexdigest(),
                scope='Native background allocator capacity/layout; no actor simulation or complete game')
    (OUT/'result.json').write_text(json.dumps(result,indent=2)+'\n');print(json.dumps(result,indent=2))


if __name__=='__main__':main()
