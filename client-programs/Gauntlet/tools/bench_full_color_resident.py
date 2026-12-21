"""Native BL5 catalog selection -> SPI -> shared-flash/RAM viewport.

Uses the existing CUzeBox executable; no debugger writes supply scene pixels.
This exercises cold loading and the assembler pager, not game simulation.
"""
import hashlib,json,re,struct,subprocess,zlib
from pathlib import Path
from emulator_calls import Calls,ROOT,OUT as FIRMWARE
from full_color_scene_asset import append_scene
from full_color_resident import OUT as ASSETS,read_catalogs
from full_color_spi_layout import VALUES as S

OUT=ROOT/'build/full-color-256k/resident-probe'


def main():
    OUT.mkdir(parents=True,exist_ok=True)
    original=(FIRMWARE/'GAUNT128.UZE').read_bytes();symbols=(FIRMWARE/'Gauntlet.sym').read_text()
    sym={v[2]:int(v[0],16) for line in symbols.splitlines() if len(v:=line.split())==3}
    tag=(ASSETS/'bank-tag.bin').read_bytes();bank=(ASSETS/'terrain.bin').read_bytes()
    source=(ROOT/'bootfs.c').read_text();opener=source[source.index('FRESULT BootFsOpen('):source.index('FRESULT pf_open(')]
    (OUT/'open.c').write_text('''#include "bootfs.h"
#include <avr/pgmspace.h>
#include <string.h>
extern FATFS *FatFs;
extern uint8_t Advance(void),BootFsInvoke(uint8_t);
#define Invoke(address) BootFsInvoke(((address)&255)/2)
'''+opener)
    (OUT/'tag.S').write_text('.section .progmem.data,"a",@progbits\n.global fc_resident_tag\nfc_resident_tag:\n.byte '+','.join(map(str,tag))+'\n')
    def avr(*args):return subprocess.check_output(['wsl','--exec',*args],cwd=ROOT,text=True)
    stem=OUT.relative_to(ROOT).as_posix()+'/'
    imports={k:sym[k] for k in ('pf_mount','ReadExact','StreamAsset','s240_workspace','FatFs','Advance','BootFsInvoke',
        'pf_lseek','memcmp_P','memcpy','SpiRamReadInto','gauntlet_spi_banks')}
    imports.update({a:sym[b] for a,b in {'fc_busy':'s240_busy','fc_camera_x':'s240_x','fc_camera_y':'s240_y',
        'fc_xfine':'s240_fine','fc_yfine':'s240_yfine'}.items()});imports['s240_cache']=0x600
    avr('avr-gcc','-mmcu=atmega644','-nostdlib','-nostartfiles','-Os','-ffunction-sections','-fdata-sections',
        '-I.','-Ikernel','-Iexperiments/full-color','-DGAUNTLET_FULL_COLOR=1','-DFC_PRODUCTION_SPI=1',
        f'-DFC_LAST_ROW={sym["s240_last_map"]}',f'-DFC_PAIR_DECODE={sym["pair_decode"]}',
        '-Wl,-Ttext=0xa000','-Wl,--gc-sections','-Wl,--no-undefined','-Wl,-e,FullColorCatalogLoad',
        '-Wl,-u,FullColorCatalogWindow','-Wl,-u,FullColorMapWindow','-Wl,-u,FullColorPaletteLoad',
        *(f'-Wl,--defsym,{key}={value}' for key,value in imports.items()),
        'experiments/full-color/catalog-load.c','experiments/full-color/catalog-window.S',
        'experiments/full-color/color-tile-load.S','experiments/full-color/world-map-load.S',
        'experiments/full-color/palette-build.S',stem+'open.c',stem+'tag.S','-o',stem+'probe.elf')
    avr('avr-objcopy','-O','binary',stem+'probe.elf',stem+'probe.bin')
    code=(OUT/'probe.bin').read_bytes();assert 0xa000+len(code)<sym['ReadButtons']
    assert all(not 0xa000<=value<0xa000+len(code) for value in imports.values())
    linked=avr('avr-nm',stem+'probe.elf');sizes={v[3]:int(v[1],16) for line in avr('avr-nm','-S',stem+'probe.elf').splitlines() if len(v:=line.split())==4}
    base=bytearray(original);base[512+0xa000:512+0xa000+len(code)]=code
    program_size=struct.unpack_from('<I',base,8)[0];struct.pack_into('<I',base,334,zlib.crc32(base[512:512+program_size]))
    catalog=(ASSETS/'FCLEVEL.DAT').read_bytes()
    (OUT/'GAUNT128.UZE').write_bytes(append_scene(base,catalog));(OUT/'Gauntlet.sym').write_text(symbols+'\n'+linked)
    scenes={(s['level'],s['variant']):s for s in read_catalogs()}
    entries={}
    for n in range(354):
        level,variant,at,length=struct.unpack_from('<BBIH',catalog,16+n*8);entries[level,variant]=catalog[at:at+length]
    cases=[];windows=[]
    with Calls(OUT,OUT/'emulator',spiram_pages_mode=4) as c:
        assert c.call('SpiRamInitGetSize')[0]==4
        c.put('gauntlet_spi_banks',4);c.put('s240_enabled',0)
        expected=bytearray((i*19+(i>>8)+83)&255 for i in range(262144));c.write('SPIRAM',0,expected)
        for level,variant in ((0,0),(8,0),(10,0),(34,0),(81,0),(98,0),(100,0),(96,23)):
            scene=scenes[level,variant];blob=entries[level,variant];count=struct.unpack_from('<H',blob,6)[0]
            payload=blob[12:];status,cycles=c.call('FullColorCatalogLoad',[(24,level,1),(22,variant,1)])
            assert status==0,(level,variant,status)
            assert c.api.memory('SRAM',sym['s240_busy'],1)==b'\1'
            cursor=0
            for address,size in ((S['FC_WORLD_GRID_BASE'],3856),(S['FC_TERRAIN_LOOKUP_BASE'],2048),
                                 (S['FC_RESIDENT_TABLE_BASE'],128),(S['FC_CATALOG_TILES_BASE'],count*32)):
                expected[address:address+size]=payload[cursor:cursor+size];cursor+=size
            assert cursor==len(payload)
            assert c.api.memory('SPIRAM',0,262144)==expected,('SPI guards/payload',level,variant)
            c.call('FullColorPaletteLoad')
            for x,y in ((0,0),(511,479),(151,223)):
                c.put('s240_x',x,2);c.put('s240_y',y,2);c.call('FullColorMapWindow')
                native=bytes(scene['grid'][min(59,y//8+r)*64+((x//8+col)&63)] for r in range(25) for col in range(31))
                assert c.api.memory('SRAM',0x100,744)+c.api.memory('SRAM',sym['s240_last_map'],31)==native
                before=c.api.command('READ_REGS');used,pager_cycles=c.call('FullColorCatalogWindow')
                after=c.api.command('READ_REGS');assert after['regs'][25]==0
                descriptors=c.api.memory('SRAM',0x100,744)+c.api.memory('SRAM',sym['s240_last_map'],31)
                cache=c.api.memory('SRAM',0x600,2048);lut=c.api.memory('SRAM',0x400,257)
                assert used<=64
                for original_id,descriptor in zip(native,descriptors):
                    if descriptor>=64:
                        tile=bytes(bank[row*512+(256 if col>=4 else 0)+(descriptor-64)*4+col%4] for row in range(8) for col in range(8))
                    else:
                        tile=bytes(color for row in range(8) for byte in cache[row*256+descriptor*4:row*256+descriptor*4+4] for color in (lut[byte],lut[byte+1]))
                    assert tile==scene['tiles'][original_id],('display pixels',level,variant,x,y,original_id)
                windows.append(dict(level=level+1,variant=variant,x=x,y=y,ram_tiles=used,cycles=pager_cycles))
            assert c.api.memory('SPIRAM',0,262144)==expected,'Pager wrote source data'
            cases.append(dict(level=level+1,variant=variant,cycles=cycles))
            print('Native level',level+1,'variant',variant,'passed',flush=True)
        # Reject absent records and 128K hardware without touching SPI.
        assert c.call('FullColorCatalogLoad',[(24,255,1),(22,0,1)])[0]==2
        assert c.api.memory('SPIRAM',0,262144)==expected
        c.put('gauntlet_spi_banks',2)
        assert c.call('FullColorCatalogLoad',[(24,0,1),(22,0,1)])[0]==6
        assert c.api.memory('SPIRAM',0,262144)==expected
    assert (FIRMWARE/'GAUNT128.UZE').read_bytes()==original
    report=dict(passed=True,code_bytes=len(code),loader_bytes=sizes['FullColorCatalogLoad'],pager_bytes=sizes['FullColorCatalogWindow'],
        cases=cases,windows=windows,full_spi_guards=True,debugger_scene_staging=False,
        minimum_stack_guard=c.minimum_guard,normal_uze_sha256=hashlib.sha256(original).hexdigest(),
        scope='Actual BL5 catalog loading and background residency, no actor composition or gameplay timing')
    (OUT/'result.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))


if __name__=='__main__':main()
