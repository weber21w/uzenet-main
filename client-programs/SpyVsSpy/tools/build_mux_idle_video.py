"""Link native retained-image updates, MUXR planning and continuous scanout."""
from pathlib import Path
import re
import shlex
import subprocess
from generate_mux_field_scanline import generate
from generate_packed_scanline import generate_mixer
from rom import ROOT, write_if_changed
from generate_mux_unique_row import generate as generate_unique_row


def build(args):
    name = 'mux-idle-video'
    directory = ROOT/'data/tests'/name
    obj = directory/'obj'
    obj.mkdir(parents=True, exist_ok=True)
    write_if_changed(ROOT/'data/sparse/mux-field-scanline.inc', generate())
    write_if_changed(ROOT/'data/sparse/packed-mixer.inc', generate_mixer())
    kernel = Path(args.kernel).resolve()
    link, n = re.subn(r'data\s+\(rw!x\)\s*:\s*ORIGIN = 0x800060, LENGTH = 0xffa0',
        'data (rw!x) : ORIGIN = 0x800100, LENGTH = 0x1000', (kernel/'uzebox_linkscript.x').read_text())
    assert n == 1
    script = directory/'link.ld'
    write_if_changed(script, link)
    sources = {'video': kernel/'uzeboxVideoEngineCore.s', 'mixer': ROOT/'src/packed_mixer.S',
        'platform': ROOT/'src/platform.S', 'palette': ROOT/'src/sparse_palette.S', 'audio': ROOT/'src/apu_inline.S',
        'fixture': ROOT/'tests/mux_idle_video_fixture.S', 'reset': ROOT/'src/mux_cache_reset.S',
        'begin': ROOT/'src/sparse_prefetch.S', 'spiram': kernel/'spiram.s'}
    sources['unique_row']=generate_unique_row()
    for stem in ('mux_unique_stream','mux_unique_init_core','mux_unique_field','mux_guard_plan', 'mux_append_retained', 'mux_indexed_retained', 'mux_idle_retained', 'mux_retained_field', 'sparse_retained_packet', 'mux_stream_init', 'mux_stream_row',
                 'mux_dictionary', 'mux_interleave', 'sparse_retained', 'sparse_decode', 'sparse_dirty_field',
                 'sparse_patch_row', 'sparse_oam_cell', 'sparse_row_admit', 'sparse_oam_line', 'direct_split', 'sparse_encode'):
        sources[stem] = ROOT/'src'/(stem+'.S')
    flags = ['-mmcu=atmega644', '-Os', '-g', '-ffunction-sections', '-fdata-sections', '-DF_CPU=28636360UL',
        '-Dspy_sparse_oam=mux_palette_bands', '-I..','-I../src', '-I'+str(kernel), '-include', '../src/mux_video_config.h',
        '-MMD', '-MP', '-x', 'assembler-with-cpp']
    objects, dependencies = [], {kernel/'uzebox_linkscript.x', script}
    for key, path in sources.items():
        target = obj/(key+'.o')
        subprocess.run([args.avr_prefix+'gcc', *flags, '-c', str(path), '-o', str(target)], cwd=ROOT/'default', check=True)
        objects.append(str(target))
        line = target.with_suffix('.d').read_text().replace('\\\n', ' ').splitlines()[0].split(':', 1)[1]
        dependencies.update((ROOT/'default'/p).resolve() for p in shlex.split(line))
    elf = directory/(name+'.elf')
    subprocess.run([args.avr_prefix+'gcc', '-mmcu=atmega644',
        '-Wl,--gc-sections,--undefined=__do_clear_bss,--section-start=.noinit=0x800400',
        '-T'+str(script), *objects, '-o', str(elf)], check=True)
    subprocess.run([args.avr_prefix+'objcopy', '-O', 'ihex', str(elf), str(elf.with_suffix('.hex'))], check=True)
    info = directory/'fixture.properties'
    write_if_changed(info, 'name=Spy retained MUX video test\nauthor=Uzebox port project\nyear=2026\nspiram=4\n'
                     +'dependency='+str(ROOT/'data/SpyVsSpy.dat')+'\n')
    dependencies.add(info)
    subprocess.run([str(Path(args.packrom).resolve()), str(elf.with_suffix('.hex')), str(elf.with_suffix('.uze')), str(info)],
                   cwd=ROOT/'default', check=True, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    syms = {p[2]: int(p[0], 16) for line in subprocess.check_output([args.avr_prefix+'nm', '-n', str(elf)], text=True).splitlines()
            if len(p := line.split()) == 3}
    assert syms['mux_fg_cache'] & 65535 == 0x400 and syms['mux_lut'] & 65535 == 0xb00
    assert syms['mux_palette_bands'] & 65535 == 0x100 and syms['spy_packed_audio'] & 65535 == 0x200
    assert syms['__bss_end'] & 65535 <= 0x400
    assert elf.with_suffix('.uze').read_bytes()[0x199] == 4
    return directory, elf, syms, dependencies
