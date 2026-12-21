"""Native 64x60 map selection, wrapping, clamping and full video guards."""
import hashlib,json,random,struct,subprocess,zlib
from emulator_calls import Calls,ROOT,OUT as FIRMWARE

OUT=ROOT/'build/full-color-256k/world-map-probe'
def main():
    OUT.mkdir(parents=True,exist_ok=True)
    symbols=(FIRMWARE/'Gauntlet.sym').read_text()
    sym={v[2]:int(v[0],16) for line in symbols.splitlines() if len(v:=line.split())==3}
    def avr(*args):return subprocess.check_output(['wsl','--exec',*args],cwd=ROOT,text=True)
    stem='build/full-color-256k/world-map-probe/'
    aliases={'fc_camera_x':'s240_x','fc_camera_y':'s240_y','fc_xfine':'s240_fine','fc_yfine':'s240_yfine',
             'SpiRamReadInto':'SpiRamReadInto'}
    avr('avr-gcc','-mmcu=atmega644','-nostdlib','-nostartfiles',f'-Wl,-Ttext={sym["Dragon"]:#x}',
        '-Wl,-e,FullColorMapWindow',f'-DFC_LAST_ROW={sym["s240_last_map"]&65535}',
        *(f'-Wl,--defsym,{a}={sym[b]}' for a,b in aliases.items()),
        'experiments/full-color/world-map-load.S','-o',stem+'probe.elf')
    avr('avr-objcopy','-O','binary',stem+'probe.elf',stem+'probe.bin')
    linked=avr('avr-nm',stem+'probe.elf')
    code=(OUT/'probe.bin').read_bytes();assert len(code)<=468
    original=(FIRMWARE/'GAUNT128.UZE').read_bytes();rom=bytearray(original)
    rom[512+sym['Dragon']:512+sym['Dragon']+len(code)]=code
    size=struct.unpack_from('<I',rom,8)[0];struct.pack_into('<I',rom,334,zlib.crc32(rom[512:512+size]))
    (OUT/'GAUNT128.UZE').write_bytes(rom);(OUT/'Gauntlet.sym').write_text(symbols+'\n'+linked)
    grid=bytes((x*37+y*19)&255 for y in range(60) for x in range(64))
    xs=(0,1,7,8,255,256,263,264,271,272,503,504,511,512,519,65535)
    ys=(0,1,7,8,279,280,287,288,471,472,479,480,511,65535)
    rng=random.Random(6431);rows=[]
    with Calls(OUT,OUT/'emulator',spiram_pages_mode=4) as c:
        assert c.call('SpiRamInitGetSize')[0]==4
        c.api.command('WRITE_MEM IO 95 0');c.put('s240_enabled',0);c.put('s240_busy',1)
        c.write('SPIRAM',220000,grid)
        for y in ys:
            for x in xs:
                initial=bytearray(rng.randrange(256) for _ in range(3328));expected=initial.copy()
                data=bytes(grid[min(59,(y>>3)+r)*64+(((x>>3)+col)&63)] for r in range(25) for col in range(31))
                expected[:744]=data[:744]
                c.write('SRAM',0x100,initial);c.write('SRAM',sym['s240_last_map'],bytes([165])*31)
                c.put('s240_x',x,2);c.put('s240_y',y,2)
                _,cycles=c.call('FullColorMapWindow')
                actual=c.api.memory('SRAM',0x100,3328)
                assert actual==expected,(x,y,'map/guards',[(hex(0x100+i),a,b) for i,(a,b) in enumerate(zip(actual,expected)) if a!=b][:12])
                assert c.api.memory('SRAM',sym['s240_last_map'],31)==data[744:],(x,y,'guard row')
                assert c.api.memory('SRAM',sym['s240_fine'],1)==bytes([x&7])
                assert c.api.memory('SRAM',sym['s240_yfine'],1)==bytes([y&7])
                rows.append(dict(x=x,y=y,cycles=cycles,wrap=((x>>3)&63)>33))
        guard=c.minimum_guard
    assert (FIRMWARE/'GAUNT128.UZE').read_bytes()==original
    result=dict(passed=True,cases=len(rows),code_bytes=len(code),static_sram_added=0,minimum_stack_guard=guard,
        bytes_per_window=775,grid_bytes=3840,horizontal_wrap=True,vertical_clamp=True,
        cycles_by_wrap={str(w):dict(min=min(r['cycles'] for r in rows if r['wrap']==w),max=max(r['cycles'] for r in rows if r['wrap']==w)) for w in (False,True)},
        normal_uze_sha256=hashlib.sha256(original).hexdigest(),scope='Native map selector with all byte IDs and guards, no actor composition or whole-game loop')
    (OUT/'result.json').write_text(json.dumps(result,indent=2)+'\n');print(json.dumps(result,indent=2))

if __name__=='__main__':main()
