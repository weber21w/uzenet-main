"""Build the write-first prepared native SPI-field/repeat raster's isolated native qualification UZE."""
from pathlib import Path
import re
import shlex
import subprocess
from generate_repeat_scanline import generate
from generate_packed_scanline import generate_mixer
from rom import ROOT,write_if_changed


def build(args):
    fixture_name=getattr(args,'fixture_name','pipeline-field-video')
    directory=ROOT/'data/tests'/fixture_name;obj=directory/'obj';obj.mkdir(parents=True,exist_ok=True)
    write_if_changed(ROOT/'data/sparse/repeat-scanline.inc',generate())
    write_if_changed(ROOT/'data/sparse/packed-mixer.inc',generate_mixer());kernel=Path(args.kernel).resolve()
    link=(kernel/'uzebox_linkscript.x').read_text()
    link,n=re.subn(r'data\s+\(rw!x\)\s*:\s*ORIGIN = 0x800060, LENGTH = 0xffa0','data (rw!x) : ORIGIN = 0x800100, LENGTH = 0x1000',link);assert n==1
    link=link.replace('  .bss   : AT (ADDR (.bss))','  .bss 0x800d01 : AT (ADDR (.bss))')
    script=directory/'link.ld';write_if_changed(script,link)
    original=ROOT/'tests/repeat_field_video_fixture.S'
    fixture=directory/'fixture.S'
    write_if_changed(fixture,original.read_text().replace('"../src/','"src/').replace('spy_repeat_packet_read','spy_spi_pipeline_packet'))
    sources={'video':kernel/'uzeboxVideoEngineCore.s','mixer':ROOT/'src/packed_mixer.S','platform':ROOT/'src/platform.S',
             'palette':ROOT/'src/sparse_palette_cache.S','view':ROOT/'src/sparse_view.S',
             'audio':ROOT/'src/apu_inline.S','fixture':fixture,
             'repeat_view':ROOT/'src/repeat_view.S','begin':ROOT/'src/sparse_prefetch.S','packet':ROOT/'src/spi_pipeline.S','spiram':kernel/'spiram.s'}
    flags=['-mmcu=atmega644','-Os','-g','-ffunction-sections','-fdata-sections','-DF_CPU=28636360UL','-I..','-I'+str(kernel),
           '-include','../src/repeat_video_config.h','-MMD','-MP','-x','assembler-with-cpp']
    objects=[];dependencies={kernel/'uzebox_linkscript.x',script,original}
    for name,path in sources.items():
        target=obj/(name+'.o');subprocess.run([args.avr_prefix+'gcc',*flags,'-c',str(path),'-o',str(target)],cwd=ROOT/'default',check=True);objects.append(str(target))
        first=target.with_suffix('.d').read_text().replace('\\\n',' ').splitlines()[0].split(':',1)[1]
        dependencies.update((ROOT/'default'/p).resolve() for p in shlex.split(first))
    elf=directory/(fixture_name+'.elf')
    subprocess.run([args.avr_prefix+'gcc','-mmcu=atmega644','-Wl,--gc-sections,--undefined=__do_clear_bss,--section-start=.noinit=0x800100',
                    '-T'+str(script),*objects,'-o',str(elf)],check=True)
    subprocess.run([args.avr_prefix+'objcopy','-O','ihex',str(elf),str(elf.with_suffix('.hex'))],check=True)
    subprocess.run([str(Path(args.packrom).resolve()),str(elf.with_suffix('.hex')),str(elf.with_suffix('.uze')),'../gameinfo.properties'],cwd=ROOT/'default',check=True,stdout=subprocess.DEVNULL)
    symbols={p[2]:int(p[0],16) for line in subprocess.check_output([args.avr_prefix+'nm','-n',str(elf)],text=True).splitlines() if len(p:=line.split())==3}
    return directory,elf,symbols,dependencies
