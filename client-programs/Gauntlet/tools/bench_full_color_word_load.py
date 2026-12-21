"""BL5 selection by native game CRC and bounded 256K word-scene loading.

Checks all payload bytes, SPI guards, lookup-page placement, and rejection
paths. Uses the existing emulator executable and preserves normal firmware.
"""
import hashlib,json,struct,subprocess,zlib
from emulator_calls import Calls,ROOT,OUT as FIRMWARE
from full_color_scene_asset import append_scene
from full_color_word_assets import OUT as ASSETS,LAYOUT as L,INDEX

OUT=ROOT/'build/full-color-256k/word-load-probe'


def main():
    OUT.mkdir(parents=True,exist_ok=True)
    original=(FIRMWARE/'GAUNT128.UZE').read_bytes();symbols=(FIRMWARE/'Gauntlet.sym').read_text()
    sym={v[2]:int(v[0],16) for line in symbols.splitlines() if len(v:=line.split())==3}
    source=(ROOT/'bootfs.c').read_text();opener=source[source.index('FRESULT BootFsOpen('):source.index('FRESULT pf_open(')]
    (OUT/'open.c').write_text('''#include "bootfs.h"
#include <avr/pgmspace.h>
#include <string.h>
extern FATFS *FatFs;
extern uint8_t Advance(void),BootFsInvoke(uint8_t);
#define Invoke(address) BootFsInvoke(((address)&255)/2)
'''+opener)
    tag=(ASSETS/'atlas-tag.bin').read_bytes()
    (OUT/'tag.S').write_text('.section .progmem.data,"a",@progbits\n.global fc_word_atlas_tag\nfc_word_atlas_tag:\n.byte '+','.join(map(str,tag))+'\n')
    def avr(*args):return subprocess.check_output(['wsl','--exec',*args],cwd=ROOT,text=True)
    stem=OUT.relative_to(ROOT).as_posix()+'/'
    imports={k:sym[k] for k in ('pf_mount','ReadExact','StreamAsset','s240_workspace','FatFs','Advance','BootFsInvoke',
        'pf_lseek','memcmp_P','memcpy','SpiRamReadInto','SpiRamWriteFrom','SpiRamReadU8','gauntlet_spi_banks')}
    imports['fc_busy']=sym['s240_busy']
    imports.update({a:sym[b] for a,b in {'fc_word_address':'s240_address','fc_word_row':'s240_stride_lo','fc_word_fine':'s240_fine'}.items()})
    avr('avr-gcc','-mmcu=atmega644','-nostdlib','-nostartfiles','-Os','-ffunction-sections','-fdata-sections',
        '-I.','-Ikernel','-Iexperiments/full-color','-DGAUNTLET_FULL_COLOR=1',
        '-Wl,-Ttext=0xa000','-Wl,--gc-sections','-Wl,--no-undefined','-Wl,-e,FullColorWordLoad',
        '-Wl,-u,FullColorWordLutLoad','-Wl,-u,FullColorWordViewBuild',*(f'-Wl,--defsym,{key}={value}' for key,value in imports.items()),
        'experiments/full-color/word-load.c','experiments/full-color/word-lut-load.S',
        'experiments/full-color/word-tile-write.S','experiments/full-color/word-view.c',
        stem+'open.c',stem+'tag.S','-lgcc','-o',stem+'probe.elf')
    avr('avr-objcopy','-O','binary',stem+'probe.elf',stem+'probe.bin')
    code=(OUT/'probe.bin').read_bytes();assert 0xa000+len(code)<sym['ReadButtons']
    assert all(not 0xa000<=value<0xa000+len(code) for value in imports.values())
    linked=avr('avr-nm',stem+'probe.elf');base=bytearray(original);base[512+0xa000:512+0xa000+len(code)]=code
    size=struct.unpack_from('<I',base,8)[0];struct.pack_into('<I',base,334,zlib.crc32(base[512:512+size]))
    catalog=(ASSETS/'FCLEVEL.DAT').read_bytes()
    (OUT/'GAUNT128.UZE').write_bytes(append_scene(base,catalog));(OUT/'Gauntlet.sym').write_text(symbols+'\n'+linked)
    entries={}
    for n in range(354):
        level,variant,crc,at,length=INDEX.unpack_from(catalog,16+n*INDEX.size)
        entries[level,variant]=(crc,catalog[at+12:at+length])
    cases=[];windows=[]
    with Calls(OUT,OUT/'emulator',spiram_pages_mode=4) as c:
        assert c.call('SpiRamInitGetSize')[0]==4
        c.put('gauntlet_spi_banks',4);c.put('s240_enabled',0)
        expected=bytearray((i*19+(i>>8)+83)&255 for i in range(262144));c.write('SPIRAM',0,expected)
        for level,variant in ((0,0),(8,0),(10,0),(37,0),(81,0),(98,0),(100,0),(96,23)):
            crc,payload=entries[level,variant]
            status,cycles=c.call('FullColorWordLoad',[(24,level,1),(22,crc,2)])
            assert status==0,(level,variant,status)
            assert c.api.memory('SRAM',sym['s240_busy'],1)==b'\1'
            at=L['FC_WORD_SCENE_BASE'];expected[at:at+len(payload)]=payload
            assert c.api.memory('SPIRAM',0,262144)==expected,('SPI bounds/payload',level,variant)
            c.write('SRAM',0x100,bytes([165])*3328)
            _,lut_cycles=c.call('FullColorWordLutLoad')
            lut=payload[L['FC_WORD_LUT_OFFSET']:L['FC_WORD_LUT_OFFSET']+3072]
            for n,page in enumerate((1,2,3,4,6,7,8,9,10,11,12,13)):
                assert c.api.memory('SRAM',page*256,256)==lut[n*256:(n+1)*256],('LUT page',level,variant,page)
            assert c.api.memory('SRAM',0x500,256)==bytes([165])*256,'Scratch/HUD page clobbered'
            assert c.api.memory('SPIRAM',0,262144)==expected,'LUT loader changed source'
            if level in (8,37,98):
                for x,y in ((0,0),(511,479),(151,223)):
                    _,view_cycles=c.call('FullColorWordViewBuild',[(24,x,2),(22,y,2)])
                    for row in range(25):
                        wy=min(59,(y>>3)+row);py=((y>>3)+row)%25
                        for col in range(32):
                            wx=((x>>3)+col)&63;px=wx&31;tile=payload[wy*64+wx]
                            for line in range(8):
                                source=L['FC_WORD_TILES_OFFSET']+tile*24+line*3
                                packet=payload[source:source+3]
                                destination=L['FC_WORD_VIEW_BASE']+(py*8+line)*189+px*3
                                expected[destination:destination+3]=packet
                                if px<31:expected[destination+96:destination+99]=packet
                    assert c.api.memory('SPIRAM',0,262144)==expected,('Viewport and SPI guards',level,x,y)
                    top=((y>>3)%25)*8+(y&7);address=16384+top*189+((x>>3)&31)*3
                    assert c.api.memory('SRAM',sym['s240_address'],3)==address.to_bytes(3,'big')
                    assert c.api.memory('SRAM',sym['s240_stride_lo'],1)==bytes([top])
                    assert c.api.memory('SRAM',sym['s240_fine'],1)==bytes([x&7])
                    for n,page in enumerate((1,2,3,4,6,7,8,9,10,11,12,13)):
                        assert c.api.memory('SRAM',page*256,256)==lut[n*256:(n+1)*256],'View builder clobbered lookup'
                    windows.append(dict(level=level+1,x=x,y=y,cycles=view_cycles))
            cases.append(dict(level=level+1,variant=variant,crc=crc,load_cycles=cycles,lut_cycles=lut_cycles,
                static_pages=payload[L['FC_WORD_INFO_OFFSET']]))
            print('Native word load',level+1,variant,'passed',flush=True)
        assert c.call('FullColorWordLoad',[(24,255,1),(22,0,2)])[0]==2
        assert c.api.memory('SPIRAM',0,262144)==expected
        c.put('gauntlet_spi_banks',2)
        assert c.call('FullColorWordLoad',[(24,0,1),(22,entries[0,0][0],2)])[0]==6
        assert c.api.memory('SPIRAM',0,262144)==expected
    assert (FIRMWARE/'GAUNT128.UZE').read_bytes()==original
    result=dict(passed=True,code_bytes=len(code),cases=cases,windows=windows,all_spi_guards=True,lookup_bytes=3072,
        minimum_stack_guard=c.minimum_guard,normal_sha256=hashlib.sha256(original).hexdigest(),
        scope='Native BL5 room selection and LUT loading; game loop not integrated')
    (OUT/'result.json').write_text(json.dumps(result,indent=2)+'\n');print(json.dumps(result,indent=2))


if __name__=='__main__':main()
