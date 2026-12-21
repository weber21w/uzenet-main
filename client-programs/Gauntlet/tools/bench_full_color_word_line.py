"""Sample every native streamed pixel and its CPU-cycle timestamp."""
import argparse,hashlib,json,re,struct,subprocess,zlib
from emulator_calls import Calls,ROOT,OUT as FIRMWARE

OUT=ROOT/'build/full-color-256k/word-line-probe'


def main():
    parser=argparse.ArgumentParser();parser.add_argument('--scroll',action='store_true');options=parser.parse_args()
    OUT.mkdir(parents=True,exist_ok=True)
    symbols=(FIRMWARE/'Gauntlet.sym').read_text();sym={v[2]:int(v[0],16) for line in symbols.splitlines() if len(v:=line.split())==3}
    def avr(*args):return subprocess.check_output(['wsl','--exec',*args],cwd=ROOT,text=True)
    stem=OUT.relative_to(ROOT).as_posix()+'/'
    avr('avr-gcc','-mmcu=atmega644','-nostdlib','-nostartfiles','-Wl,-Ttext=0xa000','-Wl,-e,FullColorWordStreamLine',
        '-Wa,-L',f'-DFC_WORD_SCROLL={int(options.scroll)}',f'-Wl,--defsym,fc_word_fine={sym["s240_fine"]}',
        'experiments/full-color/word-stream-line.S','-o',stem+'probe.elf')
    avr('avr-objcopy','-O','binary',stem+'probe.elf',stem+'probe.bin');linked=avr('avr-nm',stem+'probe.elf')
    ps={v[2]:int(v[0],16) for line in linked.splitlines() if len(v:=line.split())==3}
    ports=[int(match[0],16) for match in re.findall(r'^\s*([0-9a-f]+):.*\bout\s+0x08,\s*r(\d+)',
        avr('avr-objdump','-d',stem+'probe.elf'),re.M)]
    original=(FIRMWARE/'GAUNT128.UZE').read_bytes();rom=bytearray(original);code=(OUT/'probe.bin').read_bytes()
    rom[512+0xa000:512+0xa000+len(code)]=code;size=struct.unpack_from('<I',rom,8)[0];struct.pack_into('<I',rom,334,zlib.crc32(rom[512:512+size]))
    (OUT/'GAUNT128.UZE').write_bytes(rom);(OUT/'Gauntlet.sym').write_text(symbols+'\n'+linked)
    pages=(1,2,3,4,6,7,8,9,10,11,12,13);cases=[]
    with Calls(OUT,OUT/'emulator',spiram_pages_mode=4) as c:
        assert c.call('SpiRamInitGetSize')[0]==4
        tables={page:bytes((page*23+i*7)&255 for i in range(256)) for page in pages}
        for page,table in tables.items():c.write('SRAM',page*256,table)
        for address,offset,fine in [(a,o,f) for a,o in ((16000,0),(65520,252),(196600,121))
                                  for f in (range(8) if options.scroll else (0,))]:
            stream=bytearray();wanted=[]
            for group in range(31):
                a=pages[group%12];b=pages[(group*5+7)%12];left=(group*19+offset)%253;right=(group*31+offset)%253
                stream.extend((a<<4|b,left,right));wanted.extend(tables[a][left:left+4]+tables[b][right:right+4])
            c.write('SPIRAM',address,stream)
            c.put('s240_fine',fine)
            c.api.command('WRITE_MEM IO 95 0')
            c.api.command(f'WRITE_MEM IO 93 {c.sp&255} {c.sp>>8}')
            c.write('SRAM',c.sp+1,(ps['FullColorWordStreamLine']//2).to_bytes(2,'big')+(c.gate//2).to_bytes(2,'big'))
            c.api.commands([f'WRITE_REG R24 {address>>16}',f'WRITE_REG R22 {address&255}',f'WRITE_REG R23 {(address>>8)&255}'])
            c.api.command('STEP_INTO');times=[]
            if options.scroll:
                head=ps[f'.Lword_head{fine}'];head_end=ps[f'.Lword_head{fine+1}'] if fine<7 else ps['.Lword_tail1']
                tail=ps[f'.Lword_tail{fine}'] if fine else 0
                sequence=[p for p in ports if head<=p<head_end]
                sequence += [ps['fc_word_pixel'+str(p)] for _ in range(29) for p in range(8)]
                sequence += [p for p in ports if tail<=p<(ps[f'.Lword_tail{fine+1}'] if fine<7 else 65536)][:fine] if fine else []
                assert len(sequence)==240,(fine,len(sequence))
            else:sequence=[ps['fc_word_pixel'+str(p%8)] for p in range(240)]
            for pixel,pc in enumerate(sequence):
                c.api.command(f'RUN_TO {pc//2}');c.api.wait()
                state=c.api.command('READ_REGS');times.append(state['cycle'])
                c.api.command('STEP_INTO');actual=c.api.memory('IO',0x28,1)[0]
                assert actual==wanted[pixel+fine],(address,fine,pixel,actual,wanted[pixel+fine])
            assert all(b-a==6 for a,b in zip(times,times[1:])),(address,'pixel cadence',times)
            c.api.command(f'RUN_TO {c.gate//2}');c.api.wait()
            assert c.api.memory('IO',0x28,1)==b'\0'
            assert not(c.api.memory('IO',0x2d,1)[0]&64),'SPI collision'
            cases.append(dict(address=address,fine=fine,pixels=240,pixel_cycles=6,first_cycle=times[0],last_cycle=times[-1]))
    assert (FIRMWARE/'GAUNT128.UZE').read_bytes()==original
    report=dict(passed=True,cases=cases,code_bytes=len(code),width=240,pixel_cycles=6,
        scope='Actual native pixel values and spacing; sync, scrolling and full frames not integrated')
    (OUT/('result-scroll.json' if options.scroll else 'result.json')).write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))


if __name__=='__main__':main()
