"""Build the published-field/raw-packet qualification cartridge."""
from pathlib import Path
import re
import shlex
import subprocess
from generate_packed_scanline import generate,generate_mixer
from rom import ROOT,write_if_changed


def build(args):
    directory=ROOT/'data/tests/packed-field-video';obj=directory/'obj';obj.mkdir(parents=True,exist_ok=True)
    write_if_changed(ROOT/'data/sparse/packed-scanline.inc',generate());kernel=Path(args.kernel).resolve()
    write_if_changed(ROOT/'data/sparse/packed-mixer.inc',generate_mixer())
    link=(kernel/'uzebox_linkscript.x').read_text()
    link,n=re.subn(r'data\s+\(rw!x\)\s*:\s*ORIGIN = 0x800060, LENGTH = 0xffa0','data (rw!x) : ORIGIN = 0x800100, LENGTH = 0x1000',link);assert n==1
    link=link.replace('  .bss   : AT (ADDR (.bss))','  .bss 0x800d01 : AT (ADDR (.bss))')
    script=directory/'link.ld';write_if_changed(script,link)
    # Keep the common pair/cache fixture unchanged. This generated AVR-only
    # wrapper adds reset and a standalone output-stage reference entry.
    original_fixture=ROOT/'tests/field_pair_video_fixture.S'
    fixture=original_fixture.read_text().replace('"../src/','"src/')
    fixture='#include "src/sparse_view.h"\n'+fixture
    replacements={
        'field_video_cache: .skip SPY_SCHEDULE_BYTES':'field_video_cache: .skip SPY_VIEW_BYTES',
        '    lds r22,field_video_frame\n    call spy_sparse_schedule_load':
            '    ldi r22,lo8(spy_packed_rows)\n    ldi r23,hi8(spy_packed_rows)\n    lds r20,field_video_frame\n    call spy_sparse_view_load',
        'call spy_sparse_palette_cache':'call spy_sparse_view_palette',
        'call spy_sparse_pairs_read':'call spy_sparse_pairs_read\n    tst r24\n    SPARSE_FAR_NE .Lfield_done',
        'field_video_cache+SPY_SCHEDULE_PALETTES':'field_video_cache+SPY_VIEW_PALETTES',
    }
    for old,new in replacements.items():
        assert old in fixture,old
        fixture=fixture.replace(old,new)
    start=fixture.index('    ldi r24,lo8(field_video_cache)\n    ldi r25,hi8(field_video_cache)\n    mov r22,r16\n    call spy_sparse_schedule_length')
    end=fixture.index('    inc r16\n',start)
    fixture=fixture[:start]+fixture[end:]
    assert fixture.count('field_video_ready:\n')==1 and fixture.count('field_video_run:\n')==1
    fixture=fixture.replace('field_video_ready:\n',
        '    ldi r24,lo8(spy_packed_audio)\n    ldi r25,hi8(spy_packed_audio)\n    call spy_inline_reset\nfield_video_ready:\n')
    fixture=fixture.replace('field_video_run:\n','''field_video_run:
    lds r18,field_video_kind
    cpi r18,3
    brne .Lpacked_fixture_reference
    lds r30,field_video_frame
    call update_sound
    clr r24
    rjmp .Lfield_done
.Lpacked_fixture_reference:
    cpi r18,2
    brne .Lpacked_fixture_normal
    ldi r24,lo8(spy_packed_audio)
    ldi r25,hi8(spy_packed_audio)
    call spy_inline_output
    rjmp .Lfield_done
.Lpacked_fixture_normal:
''')
    fixture_path=directory/'fixture.S';write_if_changed(fixture_path,fixture)
    sources={'video':kernel/'uzeboxVideoEngineCore.s','mixer':ROOT/'src/packed_mixer.S','platform':ROOT/'src/platform.S',
        'palette':ROOT/'src/sparse_palette_cache.S','view':ROOT/'src/sparse_view.S','schedule':ROOT/'src/sparse_schedule.S','spiram':kernel/'spiram.s',
        'begin':ROOT/'src/sparse_prefetch.S','packet':ROOT/'src/sparse_packet.S','expand':ROOT/'tests/packed_row_adapter.S','audio':ROOT/'src/apu_inline.S','fixture':fixture_path}
    flags=['-mmcu=atmega644','-Os','-g','-ffunction-sections','-fdata-sections','-DF_CPU=28636360UL','-I..','-I'+str(kernel),
        '-include','../src/packed_video_config.h','-MMD','-MP','-x','assembler-with-cpp']
    objects=[];dependencies={kernel/'uzebox_linkscript.x',script,original_fixture,ROOT/'src/apu_inline.S'}
    for name,path in sources.items():
        target=obj/(name+'.o');subprocess.run([args.avr_prefix+'gcc',*flags,'-c',str(path),'-o',str(target)],cwd=ROOT/'default',check=True);objects.append(str(target))
        first=target.with_suffix('.d').read_text().replace('\\\n',' ').splitlines()[0].split(':',1)[1]
        dependencies.update((ROOT/'default'/p).resolve() for p in shlex.split(first))
    elf=directory/'packed-field-video.elf'
    subprocess.run([args.avr_prefix+'gcc','-mmcu=atmega644','-Wl,--gc-sections,--undefined=__do_clear_bss,--section-start=.noinit=0x800100',
        '-T'+str(script),*objects,'-o',str(elf)],check=True)
    sections=subprocess.check_output([args.avr_prefix+'size','-A',str(elf)],text=True)
    sizes={p[0]:int(p[1]) for line in sections.splitlines() if len(p:=line.split())==3 and p[0].startswith('.')}
    assert sizes.get('.data',0)==0
    subprocess.run([args.avr_prefix+'objcopy','-O','ihex',str(elf),str(elf.with_suffix('.hex'))],check=True)
    subprocess.run([str(Path(args.packrom).resolve()),str(elf.with_suffix('.hex')),str(elf.with_suffix('.uze')),'../gameinfo.properties'],cwd=ROOT/'default',check=True,stdout=subprocess.DEVNULL)
    symbols={p[2]:int(p[0],16) for line in subprocess.check_output([args.avr_prefix+'nm','-n',str(elf)],text=True).splitlines() if len(p:=line.split())==3}
    return directory,elf,symbols,dependencies
