#!/usr/bin/env python3
"""Bind exact native plan reuse, BG/metadata patches and foreground fallback.

Cache allocation is reused only after exact foreground equality. Foreground
changes still rebuild a complete plan. Preparation owns blanked SPI/scratch;
live update deadlines and full gameplay/audio/network integration remain open.
"""
from hashlib import sha256
import json
from pathlib import Path
import subprocess
import struct
import zlib
from rom import ROOT, source_rom, write_if_changed
from summarize_queue_video import raster_instructions
from summarize_repeat_video import binary, symbols
from summarize_sparse_cell import compiled_section
from summarize_mux_retained import relay_instructions


def h(path):
    return sha256(Path(path).read_bytes()).hexdigest()


def instruction_bindings(root):
    elf = root/'mux-patch-retained/mux-patch-retained.elf'
    previous = root/'mux-retained-plan/mux-retained-plan.elf'
    directory = root/'mux-patch-retained/proof'
    directory.mkdir(exist_ok=True)
    proofs = {}
    for stem, names, reference in (
        ('mux_patch_retained', ('spy_mux_try_patch_retained','spy_mux_update_retained_field'), elf),
        ('mux_retained_field', ('spy_mux_retained_foreground','spy_mux_retained_shared','spy_mux_retained_field'), previous),
        ('sparse_retained_packet', ('spy_sparse_retained_packet',), previous),
        ('sparse_retained', ('spy_sparse_retained_init','spy_sparse_retained_update'), previous),
        ('mux_interleave', ('spy_mux_interleave',), previous),
    ):
        obj = directory/(stem+'.o')
        subprocess.run(['avr-gcc','-mmcu=atmega644','-Os','-g','-x','assembler-with-cpp',
                        '-c',str(ROOT/'src'/(stem+'.S')),'-o',str(obj)],cwd=ROOT/'default',check=True)
        proof = raster_instructions(reference,elf,obj,names,False)
        for name in names:
            compiled_section(obj,name,proof[name])
        proofs.update(proof)
        if stem == 'sparse_retained_packet':
            proofs['spy_mux_retained_background_row'] = relay_instructions(previous,elf,obj)
    return proofs


def main():
    root = ROOT/'data/tests'
    directory = root/'mux-patch-retained'
    report_path = directory/'report.json'
    r = json.loads(report_path.read_text())
    assert r['passed'] and r['rom_sha256'] == h(source_rom())
    assert all(h(ROOT/p)==v for p,v in r['sources'].items())
    assert all(h(p)==v for p,v in r['bindings'].items())
    assert r['source_cases'] == 24 and r['cases'] == len(r['results']) == 144
    assert len(r['errors']) == 12 and all(e['status']==1 for e in r['errors'])
    assert not r['host_plans_supplied'] and not r['host_dirty_masks_supplied']
    modes = {i:[x for x in r['results'] if x['mode']==i] for i in range(4)}
    assert len(modes[0]) >= 48 and len(modes[1]) >= 24 and len(modes[2]) >= 48 and modes[3]
    for row in r['results']:
        path = ROOT/row['plan_file']
        assert h(path)==row['plan_sha256'] and path.stat().st_size==23775
        assert row['foreground_unchanged'] == (row['mode'] != 3)
        if row['mode']==3:
            assert row['patched_rows']==240
        elif row['mode'] in (0,1):
            assert row['patched_rows']==0
        else:
            assert 0<row['patched_rows']<=240
    assert len(r['foreground_rejections']) == len(modes[3])
    elf = directory/'mux-patch-retained.elf'
    assert h(elf)==r['fixture_elf_sha256'] and h(directory/'fixture.properties')==r['properties_sha256']
    code,raw = binary(elf),elf.with_suffix('.uze').read_bytes()
    assert raw[0x199]==4 and len(code)==struct.unpack_from('<I',raw,8)[0]<=61440
    assert raw[512:512+len(code)]==code and zlib.crc32(code)==struct.unpack_from('<I',raw,334)[0]
    assert raw[512+len(code):0xf200]==b'\xff'*(0xf200-512-len(code))
    assert raw[0xf200:]==(ROOT/'data/SpyVsSpy.dat').read_bytes()
    assert struct.unpack_from('<I',raw,405)[0]==len(raw)-0xf200
    assert h(elf.with_suffix('.uze'))==h(directory/'run/fixture.uze')==r['fixture_uze_sha256']
    syms = symbols(elf)
    assert syms['spy_sparse_oam']==0x8002a0 and syms['mux_prepare_workspace']==0x800400
    assert syms['__bss_end']<=0x800400 and syms['_end']==0x801000
    proofs = instruction_bindings(root)
    previous = root/'mux-retained-summary.json'
    preceding = json.loads(previous.read_text())
    assert preceding['passed'] and preceding['qualification_makefile_sha256']==h(ROOT/'default/Makefile.packed')
    binding = root/'stream-runtime/current-binding.json'
    current = json.loads(binding.read_text())
    assert current['passed'] and h(ROOT/'default/SpyVsSpy.uze')==current['uze_sha256']
    result = dict(passed=True,scope=__doc__,tool_sha256=h(Path(__file__)),report_sha256=h(report_path),
        preceding_summary_sha256=h(previous),qualification_makefile_sha256=h(ROOT/'default/Makefile.packed'),
        native_instruction_bindings=proofs,source_cases=24,native_plan_updates=144,
        modes={str(k):dict(cases=len(rows),clocks=[min(x['cycles'] for x in rows),max(x['cycles'] for x in rows)]) for k,rows in modes.items()},
        malformed_preflights=12,foreground_change_preflights=len(r['foreground_rejections']),
        program_bytes=len(code),workspace_bytes=278,extra_static_sram_bytes=0,extra_spi_bytes=0,
        native_bg_plan_patching_implemented=True,native_fg_plan_reallocation_incremental=False,
        live_update_deadline_qualified=False,full_game_fit_qualified=False,gameplay_integrated=False,
        physical_board_qualified=False,source_audio_controls_qualified=False,uzenet_implemented=False,
        current_build_binding_sha256=h(binding),normal_uze_sha256=current['uze_sha256'])
    write_if_changed(root/'mux-patch-retained-summary.json',json.dumps(result,indent=2)+'\n')
    print('PASS: 144 exact native plan updates, allocation reuse and full foreground fallback; live timing/gameplay remain open')


if __name__=='__main__':
    main()
