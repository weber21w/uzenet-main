"""Compile an isolated tile-upload probe; patch only a disposable test UZE.

The inactive dragon routine supplies probe space. LoadWorld is the call gate,
so no game simulation runs in this fixture. The release UZE is untouched.
"""
import argparse,hashlib,json,re,shutil,struct,subprocess,zlib
from emulator_calls import Calls,ROOT,OUT as FIRMWARE
from full_color_assets import OUT

def unix(path):
    return '/mnt/'+path.drive[0].lower()+str(path)[2:].replace('\\','/')

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--slots',type=int,choices=(40,64),default=40)
    parser.add_argument('--shared-stream',action='store_true')
    options=parser.parse_args();slots=options.slots
    file_suffix='-shared-stream' if options.shared_stream else ''
    folder=OUT/(('tile-probe' if slots==40 else 'tile-probe-64')+file_suffix);folder.mkdir(parents=True,exist_ok=True)
    symbols={v[2]:int(v[0],16) for line in (FIRMWARE/'Gauntlet.sym').read_text().splitlines() if len(v:=line.split())==3}
    address=symbols['Dragon']
    layout=(ROOT/'experiments/full-color/cache-layout.h').read_text()
    cache_base=(symbols['s240_cache']&65535) if slots==40 else int(re.search(r'#define FC_CACHE_BASE\s+(\w+)',layout)[1],0)
    cache_bytes=7*256+slots*4
    image=folder/'probe.elf'
    shared=['-DFC_SHARED_STREAM_BEGIN=1',unix(ROOT/'experiments/full-color/tile-stream.S')] if options.shared_stream else []
    subprocess.run(['wsl.exe','--exec','avr-gcc','-mmcu=atmega644','-nostdlib','-nostartfiles',
        '-Wl,-Ttext='+hex(address),'-Wl,-e,FullColorTileLoad',
        '-Wl,--defsym,s240_cache='+hex(cache_base),
        unix(ROOT/'experiments/full-color/color-tile-load.S'),*shared,'-o',unix(image)],check=True)
    binary=folder/'probe.bin'
    subprocess.run(['wsl.exe','--exec','avr-objcopy','-O','binary',unix(image),unix(binary)],check=True)
    code=binary.read_bytes();assert len(code)<=468,('Probe would overwrite next routine',len(code))
    original=(FIRMWARE/'GAUNT128.UZE').read_bytes();rom=bytearray(original)
    rom[512+address:512+address+len(code)]=code
    size=struct.unpack_from('<I',rom,8)[0]
    struct.pack_into('<I',rom,334,zlib.crc32(rom[512:512+size]))
    (folder/'GAUNT128.UZE').write_bytes(rom)
    (folder/'Gauntlet.sym').write_text((FIRMWARE/'Gauntlet.sym').read_text()+f'\n{address:08x} T FullColorTileLoad\n{0x800000+cache_base:08x} B s240_cache\n')
    rows=[]
    with Calls(folder,folder/'emulator',spiram_pages_mode=4) as c:
        assert c.call('SpiRamInitGetSize')[0]==4
        c.api.command('WRITE_MEM IO 95 0');c.put('s240_enabled',0);c.put('s240_busy',1)
        for bank,at in ((2,0),(2,65520),(3,21000)):
            for slot in range(slots):
                data=bytes((i*53+slot*11)&255 for i in range(32))
                c.write('SPIRAM',bank*65536+at,data)
                # Guard the proposed descriptor/pair-palette/HUD area too.
                prefix=bytes((i*19+7)&255 for i in range(cache_base-0x100))
                c.write('SRAM',0x100,prefix)
                suffix=c.api.memory('SRAM',cache_base+cache_bytes,32)
                initial=bytes([165])*cache_bytes;c.write('SRAM',c.sym['s240_cache'],initial)
                _,cycles=c.call('FullColorTileLoad',[(24,bank,1),(22,at,2),(20,slot,1)])
                expected=bytearray(initial)
                for y in range(8):expected[y*256+slot*4:y*256+slot*4+4]=data[y*4:y*4+4]
                assert c.api.memory('SRAM',c.sym['s240_cache'],cache_bytes)==expected,(bank,at,slot)
                assert c.api.memory('SRAM',0x100,len(prefix))==prefix
                assert c.api.memory('SRAM',cache_base+cache_bytes,32)==suffix
                rows.append(dict(bank=bank,address=at,slot=slot,cycles=cycles))
        report=dict(passed=True,cases=len(rows),slots=slots,shared_stream=options.shared_stream,cache_base=cache_base,cache_bytes=cache_bytes,code_bytes=len(code),
            cycles_min=min(r['cycles'] for r in rows),cycles_max=max(r['cycles'] for r in rows),
            stack_guard=c.minimum_guard,static_sram_added=0,cross_64k_boundary=True,
            default_uze_unchanged=hashlib.sha256((FIRMWARE/'GAUNT128.UZE').read_bytes()).digest()==hashlib.sha256(original).digest(),
            samples=rows,scope='Isolated tile upload, not whole-frame performance')
    (OUT/(('tile-upload' if slots==40 else 'tile-upload-64')+file_suffix+'.json')).write_text(json.dumps(report,indent=2)+'\n')
    print(json.dumps({k:v for k,v in report.items() if k!='samples'},indent=2))

if __name__=='__main__':main()
