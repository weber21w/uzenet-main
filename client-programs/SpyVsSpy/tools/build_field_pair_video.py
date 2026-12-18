"""Build the published-field/common-pixel qualification cartridge."""
from pathlib import Path
import re
import shlex
import subprocess
from generate_pair_scanline import generate
from rom import ROOT,write_if_changed


def build(args):
    directory=ROOT/'data/tests/field-pair-video';obj=directory/'obj';obj.mkdir(parents=True,exist_ok=True)
    write_if_changed(ROOT/'data/sparse/pair-scanline.inc',generate());kernel=Path(args.kernel).resolve()
    link=(kernel/'uzebox_linkscript.x').read_text()
    link,n=re.subn(r'data\s+\(rw!x\)\s*:\s*ORIGIN = 0x800060, LENGTH = 0xffa0','data (rw!x) : ORIGIN = 0x800100, LENGTH = 0x1000',link);assert n==1
    link=link.replace('  .bss   : AT (ADDR (.bss))','  .bss 0x800d01 : AT (ADDR (.bss))')
    script=directory/'link.ld';write_if_changed(script,link)
    sources={'video':kernel/'uzeboxVideoEngineCore.s','mixer':kernel/'soundMixerNull.s','platform':ROOT/'src/platform.S',
        'palette':ROOT/'src/sparse_palette_cache.S','schedule':ROOT/'src/sparse_schedule.S','spiram':kernel/'spiram.s',
        'begin':ROOT/'src/sparse_prefetch.S','expand':ROOT/'src/sparse_pairs.S','fixture':ROOT/'tests/field_pair_video_fixture.S'}
    flags=['-mmcu=atmega644','-Os','-g','-ffunction-sections','-fdata-sections','-DF_CPU=28636360UL','-I..','-I'+str(kernel),
        '-include','../src/pair_video_config.h','-MMD','-MP','-x','assembler-with-cpp']
    objects=[];dependencies={kernel/'uzebox_linkscript.x',script}
    for name,path in sources.items():
        target=obj/(name+'.o');subprocess.run([args.avr_prefix+'gcc',*flags,'-c',str(path),'-o',str(target)],cwd=ROOT/'default',check=True);objects.append(str(target))
        first=target.with_suffix('.d').read_text().replace('\\\n',' ').splitlines()[0].split(':',1)[1]
        dependencies.update((ROOT/'default'/p).resolve() for p in shlex.split(first))
    elf=directory/'field-pair-video.elf'
    subprocess.run([args.avr_prefix+'gcc','-mmcu=atmega644','-Wl,--gc-sections,--undefined=__do_clear_bss,--section-start=.noinit=0x800100',
        '-T'+str(script),*objects,'-o',str(elf)],check=True)
    sections=subprocess.check_output([args.avr_prefix+'size','-A',str(elf)],text=True)
    sizes={p[0]:int(p[1]) for line in sections.splitlines() if len(p:=line.split())==3 and p[0].startswith('.')}
    assert sizes.get('.data',0)==0
    subprocess.run([args.avr_prefix+'objcopy','-O','ihex',str(elf),str(elf.with_suffix('.hex'))],check=True)
    subprocess.run([str(Path(args.packrom).resolve()),str(elf.with_suffix('.hex')),str(elf.with_suffix('.uze')),'../gameinfo.properties'],cwd=ROOT/'default',check=True,stdout=subprocess.DEVNULL)
    symbols={p[2]:int(p[0],16) for line in subprocess.check_output([args.avr_prefix+'nm','-n',str(elf)],text=True).splitlines() if len(p:=line.split())==3}
    return directory,elf,symbols,dependencies
