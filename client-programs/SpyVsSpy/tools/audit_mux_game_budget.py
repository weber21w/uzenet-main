#!/usr/bin/env python3
"""Link the current native game/NMI/audio roots with MUX for integration sizing.

All preceding game/audio roots survive. Superseded direct-raster/producer and
test-wrapper roots are explicitly replaced. Missing source clock/input/work
bindings trap; this analysis ELF is never packaged or described as playable.
The SDK script permits a size measurement beyond the actual60 KiB limit.
Upper LUT alignment padding is a proposed hot-page allocation, not yet a
qualified raster/runtime overlap. Stack, scheduler and network work remain.
"""
import argparse
from hashlib import sha256
import json
from pathlib import Path
import re
import subprocess
from check_mainloop import SOURCES as GAME
from check_audio import SOURCES as AUDIO
from generate_banked_devices import generate as devices
from generate_mux_unique_row import generate as unique_row
from generate_compact_native import generate as compact_native
from rom import ROOT,source_rom,write_if_changed


def h(path):return sha256(Path(path).read_bytes()).hexdigest()


def main(args):
    directory=ROOT/'data/tests/mux-game-budget';objdir=directory/'obj';objdir.mkdir(parents=True,exist_ok=True)
    kernel=Path(args.kernel).resolve()
    baseline_path=ROOT/'data/tests/direct-frame-resident-budget/report.json'
    baseline=json.loads(baseline_path.read_text());assert baseline['passed']
    removed={'direct_lut','spy_video_direct','spy_direct_hsync','spy_direct_prefix','spy_direct_draw_line',
        'spy_direct_palette_finish','spy_direct_frame','spy_packed_source','spy_sparse_line',
        'test_device_call','test_nmi_call'}
    added={'spy_video_mux','spy_mux_hsync','spy_mux_prefix','spy_mux_draw_line',
        'spy_sparse_retained_init','spy_sparse_retained_update','spy_mux_warm_service_retained_field',
        'spy_mux_build_guard_retained_field','spy_mux_cache_reset','spy_storage_start'}
    roots=(set(baseline['roots'])-removed)|added
    allocation=directory/'allocation.S'
    text='''#include "source_abi.h"
.section .bss
.global spy_device_context,spy_banked_dma_buffer,spy_nmi_status
spy_device_context: .skip 81
spy_banked_dma_buffer: .skip 16
spy_nmi_status: .skip 1
.global spy_sparse_previous,spy_sparse_dirty_target,spy_sparse_dirty_mask,spy_sparse_admit
spy_sparse_previous: .skip 8
spy_sparse_dirty_target: .skip 3
spy_sparse_dirty_mask: .skip 4
spy_sparse_admit: .skip 12
.global source_control_descriptor,source_wave_state,spy_oam
source_control_descriptor: .skip 14
source_wave_state: .skip 25
spy_oam: .skip 256
.global spy_line_admission
.set spy_line_admission,SPY_STATE_PAGE4
.section .text.main,"ax",@progbits
.global main
main: rjmp main
.section .text.unbound_source_services,"ax",@progbits
'''
    missing=('spy_gfx_wait','spy_gfx_sample','spy_palette_delay','spy_work_instruction','spy_source_io_time')
    text+=''.join('.global '+name+'\n'+name+':\n' for name in missing)+'    rjmp .\n'
    write_if_changed(allocation,text)
    script=directory/'link.ld'
    link=(kernel/'uzebox_linkscript.x').read_text()
    link,n=re.subn(r'data\s+\(rw!x\)\s*:\s*ORIGIN = 0x800060, LENGTH = 0xffa0',
        'data (rw!x) : ORIGIN = 0x800100, LENGTH = 0x1000',link);assert n==1
    write_if_changed(script,link)
    render=('mux_unique_stream','mux_unique_init_core','mux_unique_field','mux_guard_plan','mux_append_retained',
        'mux_indexed_retained','mux_warm_retained','mux_retained_field','sparse_retained_packet','mux_dictionary',
        'mux_stream_init','mux_stream_row','mux_interleave','sparse_retained','sparse_decode','sparse_dirty_field',
        'sparse_patch_row','sparse_oam_cell','sparse_row_admit','sparse_oam_line','direct_split','sparse_encode',
        'sparse_palette','packed_mixer','platform','apu_inline','mux_cache_reset','sparse_prefetch')
    audio=('apu_model','apu_tone_bus','apu_tone_controls','apu_wave','apu_envelope','apu_sweep','apu_triangle')
    sources=tuple(dict.fromkeys([*(ROOT/p for p in (*GAME,*AUDIO) if not p.startswith('tests/')),
        *(ROOT/'src'/(s+'.S') for s in (*render,*audio,'nmi_banked','banked_dma','banked_ppu','inventory_all')),
        devices(),unique_row(),kernel/'spiram.s',kernel/'uzeboxVideoEngineCore.s',allocation]))
    flags=['-DSPY_BANKED_STATE=1','-DSPY_WRAP_GFX=1','-DSPY_SD_CONTEXT=spy_oam','-DSPY_SD_BUFFER=mux_fg_cache',
        '-Dspy_sparse_oam=mux_palette_bands','-DF_CPU=28636360UL','-I..','-I../src','-I'+str(kernel),
        '-include','../src/mux_video_config.h','-include','../src/mux_source_state.h',
        *(f'-Dspy_apu_bus_{n}=spy_tone_bus_{n}' for n in ('reset','sync','read','write'))]
    protected={'spiram.s','uzeboxVideoEngineCore.s','packed_mixer.S','platform.S','apu_inline.S','sparse_prefetch.S'}
    records=[];objects=[]
    for i,path in enumerate(sources):
        target=objdir/(str(i)+'-'+path.stem+'.o');fixed=path.name in protected
        subprocess.run([args.avr_prefix+'gcc','-mmcu=atmega644','-Os','-g',*flags,
            *(['-Wa,-mno-link-relax'] if fixed else []),'-x','assembler-with-cpp','-c',str(path),'-o',str(target)],
            cwd=ROOT/'default',check=True)
        records.append(dict(source=str(path),source_sha256=h(path),object=str(target),object_sha256=h(target),
            relaxation_disabled=fixed));objects.append(str(target))
    crt=Path(subprocess.check_output([args.avr_prefix+'gcc','-mmcu=atmega644','-print-file-name=crtatmega644.o'],text=True).strip())
    raw=bytearray(crt.read_bytes());value=int.from_bytes(raw[36:40],'little')
    raw[36:40]=(value&~0x80).to_bytes(4,'little');fixed_crt=objdir/'crt-fixed.o';write_if_changed(fixed_crt,bytes(raw))
    # A separate optional source ABI factors identical save/restore sequences.
    # Timed raster/kernel/SPI objects retain their tested instruction bodies.
    compact=[]
    for i,path in enumerate(sources):
        if path.name in protected:
            compact.append(objects[i]);continue
        target=objdir/(str(i)+'-'+path.stem+'-compact.o')
        subprocess.run([args.avr_prefix+'gcc','-mmcu=atmega644','-Os','-g',*flags,
            '-include','../src/compact_source_abi.h','-x','assembler-with-cpp','-c',str(path),'-o',str(target)],
            cwd=ROOT/'default',check=True)
        compact.append(str(target))
    common=objdir/'compact-source-abi.o'
    subprocess.run([args.avr_prefix+'gcc','-mmcu=atmega644','-Os','-g','-x','assembler-with-cpp','-c',
        str(ROOT/'src/compact_source_abi.S'),'-o',str(common)],cwd=ROOT/'default',check=True)
    compact.append(str(common))
    factored=[];factored_records=[];pointer_source=None
    for i,path in enumerate(sources):
        if path.name in protected:
            factored.append(objects[i]);continue
        generated,pointer_source,record=compact_native(path,args,
            [*flags,'-include','../src/compact_source_abi.h'],directory/'native')
        target=objdir/(str(i)+'-'+path.stem+'-factored.o')
        subprocess.run([args.avr_prefix+'gcc','-mmcu=atmega644','-Os','-g',
            '-x','assembler-with-cpp','-c',str(generated),'-o',str(target)],
            cwd=ROOT/'default',check=True)
        record['generated_path']=str(generated)
        factored.append(str(target));factored_records.append(record)
    factored.append(str(common))
    for path in (pointer_source,ROOT/'src/compact_native_helpers.S'):
        target=objdir/(path.stem+'-factored.o')
        subprocess.run([args.avr_prefix+'gcc','-mmcu=atmega644','-Os','-g',
            '-x','assembler-with-cpp','-c',str(path),'-o',str(target)],
            cwd=ROOT/'default',check=True)
        factored.append(str(target))
    candidates=[];candidate_objects={}
    for name,relaxed,selected in (('fixed',False,objects),('relaxed',True,objects),('compact-source',True,compact),
                                ('factored-source',True,factored)):
        elf=directory/(name+'.elf')
        subprocess.run([args.avr_prefix+'gcc','-mmcu=atmega644','-nostartfiles',
            '-Wl,--gc-sections,--undefined=__do_clear_bss,--section-start=.noinit=0x800400',
            '-Wl,--wrap=spy_gfx_service_8f37,--wrap=SpiRamReadU8',
            *(['-Wl,--relax'] if relaxed else []),'-Wl,-Map='+str(elf.with_suffix('.map')),
            '-Wl,'+','.join('--undefined='+r for r in sorted(roots)),'-T'+str(script),str(fixed_crt),*selected,'-o',str(elf)],
            cwd=ROOT/'default',check=True)
        syms={p[2]:int(p[0],16) for line in subprocess.check_output([args.avr_prefix+'nm','-n',str(elf)],text=True).splitlines()
            if len(p:=line.split())==3}
        assert roots<=set(syms)
        sections={p[0]:(int(p[1]),int(p[2])) for line in subprocess.check_output([args.avr_prefix+'size','-A',str(elf)],text=True).splitlines()
            if len(p:=line.split())==3 and p[0].startswith('.')}
        program=sum(sections.get(n,(0,0))[0] for n in ('.text','.data'))
        bss_end=syms['__bss_end']&65535
        assert syms['mux_fg_cache']&65535==0x400 and syms['mux_lut']&65535==0xb00
        assert syms['spy_line_admission']==0xf01
        candidate_objects[name]={p:h(p) for p in selected}
        candidates.append(dict(name=name,elf_sha256=h(elf),program_bytes=program,program_limit=61440,
            program_fits=program<=61440,bytes_over_limit=max(0,program-61440),
            bss_end=bss_end,bss_fits_below_cache=bss_end<=0x400,
            source_zp=syms['spy_oam']&65535,source_page4=0xf01,source_page7=0xf81,
            source_hot_bytes=416,device_context_bytes=81,dma_scratch_bytes=16,
            stack_reserved_below_ramend=256,compact_source_abi=name in ('compact-source','factored-source'),
            relaxed_execution_qualified=False,packaged=False))
        print(f'{name}: {program}/61440 bytes; BSS end ${bss_end:04X}; no package',flush=True)
    report=dict(passed=True,scope=__doc__,sources={str(p):h(p) for p in (*sources,
        ROOT/'src/compact_source_abi.S',ROOT/'src/compact_source_abi.h',ROOT/'src/compact_native_helpers.S',
        ROOT/'tools/generate_compact_native.py',ROOT/'src/mux_source_state.h')},rom_sha256=h(source_rom()),
        tool_sha256=h(Path(__file__)),baseline_report_sha256=h(baseline_path),roots=sorted(roots),removed_roots=sorted(removed),
        added_roots=sorted(added),missing_bindings=missing,candidates=candidates,objects=records,
        candidate_objects=candidate_objects,
        compile_flags=flags,factored_sources=factored_records,linkscript_sha256=h(script),upper_padding_hot_pages_proposed=True,
        upper_padding_overlap_qualified=False,source_clock_integrated=False,gameplay_integrated=False,
        missing_production_scope=['source-clock providers and interrupt placement',
            'reset/title/menu-to-game integration glue','live source-to-raster publication',
            'audio output frontend/control scheduling','local input scheduling','Uzenet rollback transport/history',
            'full-game stack and timing qualification'],
        full_game_fit_qualified=False,bootlib_overlays_used=False,packaged=False)
    write_if_changed(directory/'report.json',json.dumps(report,indent=2)+'\n')


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--kernel',required=True)
    p.add_argument('--avr-prefix',default='avr-');main(p.parse_args())
