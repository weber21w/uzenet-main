"""Build the live-input native producer with the existing direct field raster."""
from pathlib import Path
import re
import shlex
import subprocess
from generate_direct_field_scanline import generate
from generate_packed_scanline import generate_mixer
from rom import ROOT,write_if_changed


def build(args):
    directory = ROOT/'data/tests/direct-live-video'
    obj = directory/'obj'
    obj.mkdir(parents=True,exist_ok=True)
    write_if_changed(ROOT/'data/sparse/direct-field-scanline.inc',generate())
    write_if_changed(ROOT/'data/sparse/packed-mixer.inc',generate_mixer())
    kernel = Path(args.kernel).resolve()
    link = (kernel/'uzebox_linkscript.x').read_text()
    link,n = re.subn(r'data\s+\(rw!x\)\s*:\s*ORIGIN = 0x800060, LENGTH = 0xffa0',
        'data (rw!x) : ORIGIN = 0x800100, LENGTH = 0x1000',link)
    assert n == 1
    link = link.replace('  .bss   : AT (ADDR (.bss))','  .bss 0x800d01 : AT (ADDR (.bss))')
    script = directory/'link.ld'
    write_if_changed(script,link)
    sources = {'video':kernel/'uzeboxVideoEngineCore.s','mixer':ROOT/'src/packed_mixer.S',
        'platform':ROOT/'src/platform.S','palette':ROOT/'src/sparse_palette.S','audio':ROOT/'src/apu_inline.S',
        'fixture':ROOT/'tests/direct_live_field_fixture.S','adapter':ROOT/'tests/direct_live_adapter.S',
        'frame':ROOT/'src/direct_frame.S','line':ROOT/'src/sparse_line.S','encode':ROOT/'src/sparse_encode.S',
        'split':ROOT/'src/direct_split.S','begin':ROOT/'src/sparse_prefetch.S','spiram':kernel/'spiram.s'}
    flags = ['-mmcu=atmega644','-Os','-g','-ffunction-sections','-fdata-sections','-DF_CPU=28636360UL',
        '-I..','-I'+str(kernel),'-include','../src/direct_video_config.h','-MMD','-MP','-x','assembler-with-cpp']
    objects = []
    dependencies = {kernel/'uzebox_linkscript.x',script}
    for key,path in sources.items():
        target = obj/(key+'.o')
        subprocess.run([args.avr_prefix+'gcc',*flags,'-c',str(path),'-o',str(target)],cwd=ROOT/'default',check=True)
        objects.append(str(target))
        line = target.with_suffix('.d').read_text().replace('\\\n',' ').splitlines()[0].split(':',1)[1]
        dependencies.update((ROOT/'default'/p).resolve() for p in shlex.split(line))
    elf = directory/'direct-live-video.elf'
    subprocess.run([args.avr_prefix+'gcc','-mmcu=atmega644',
        '-Wl,--gc-sections,--undefined=__do_clear_bss,--section-start=.noinit=0x800100',
        '-T'+str(script),*objects,'-o',str(elf)],check=True)
    subprocess.run([args.avr_prefix+'objcopy','-O','ihex',str(elf),str(elf.with_suffix('.hex'))],check=True)
    subprocess.run([str(Path(args.packrom).resolve()),str(elf.with_suffix('.hex')),str(elf.with_suffix('.uze')),
        '../gameinfo.properties'],cwd=ROOT/'default',check=True,stdout=subprocess.DEVNULL)
    symbols = {p[2]:int(p[0],16) for line in subprocess.check_output([args.avr_prefix+'nm','-n',str(elf)],text=True).splitlines()
        if len(p:=line.split()) == 3}
    return directory,elf,symbols,dependencies
