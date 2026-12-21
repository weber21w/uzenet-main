"""Check write-first SPI reads on the native AVR core before raster use."""
import hashlib,json,struct,subprocess,zlib
from emulator_calls import Calls,ROOT,OUT as FIRMWARE

OUT=ROOT/'build/full-color-256k/spi-pipeline-probe'


def main():
    OUT.mkdir(parents=True,exist_ok=True)
    symbols=(FIRMWARE/'Gauntlet.sym').read_text();sym={v[2]:int(v[0],16) for line in symbols.splitlines() if len(v:=line.split())==3}
    def avr(*args):return subprocess.check_output(['wsl','--exec',*args],cwd=ROOT,text=True)
    stem=OUT.relative_to(ROOT).as_posix()+'/'
    avr('avr-gcc','-mmcu=atmega644','-nostdlib','-nostartfiles','-Wl,-Ttext=0xa000','-Wl,-e,FullColorReadPipelined16',
        'experiments/full-color/spi-pipeline.S','-o',stem+'probe.elf')
    avr('avr-objcopy','-O','binary',stem+'probe.elf',stem+'probe.bin')
    original=(FIRMWARE/'GAUNT128.UZE').read_bytes();rom=bytearray(original);code=(OUT/'probe.bin').read_bytes()
    rom[512+0xa000:512+0xa000+len(code)]=code;size=struct.unpack_from('<I',rom,8)[0];struct.pack_into('<I',rom,334,zlib.crc32(rom[512:512+size]))
    (OUT/'GAUNT128.UZE').write_bytes(rom);(OUT/'Gauntlet.sym').write_text(symbols+'\n'+avr('avr-nm',stem+'probe.elf'))
    cases=[]
    with Calls(OUT,OUT/'emulator',spiram_pages_mode=4) as c:
        assert c.call('SpiRamInitGetSize')[0]==4
        for address in (0,65528,131064,196600,248000):
            expected=bytes((n*19+37)&255 for n in range(32));c.write('SPIRAM',address,expected)
            c.write('SRAM',0x520,bytes(16));_,cycles=c.call('FullColorReadPipelined16',[(24,address>>16,1),(22,address&65535,2),(20,0x520,2)])
            actual=c.api.memory('SRAM',0x520,16)
            assert actual==expected[:16],(address,actual.hex(),expected[:16].hex())
            assert not(c.api.memory('IO',0x2d,1)[0]&64),'SPI write collision'
            cases.append(dict(address=address,cycles=cycles))
    assert (FIRMWARE/'GAUNT128.UZE').read_bytes()==original
    result=dict(passed=True,cases=cases,transfer_spacing_cycles=16,code_bytes=len(code),
        scope='Native SPI pipeline probe; no pixel/frame timing claim')
    (OUT/'result.json').write_text(json.dumps(result,indent=2)+'\n');print(json.dumps(result,indent=2))


if __name__=='__main__':main()
