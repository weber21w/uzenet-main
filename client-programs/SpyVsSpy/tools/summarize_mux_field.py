#!/usr/bin/env python3
"""Bind autonomous native mixed fields, cache resets, waveform cadence and image.

Host-reference plans are the input. Native field planning, dense-OAM admission,
source work/audio control, a complete game link, hardware and rollback remain
unfinished. No default gameplay or dynamic game rendering is claimed here.
"""
from hashlib import sha256
import json
from pathlib import Path
import struct
import subprocess
import zlib
from PIL import Image
from check_mux_field import field_input
from direct_frame_format import to_sparse
from generate_mux_field_scanline import generate as field_generate
from generate_mux_scanline import generate as row_generate
from mux_format import plan
from rom import ROOT,write_if_changed
from summarize_repeat_video import binary,symbols
from summarize_queue_video import raster_instructions


def h(path):
    return sha256(Path(path).read_bytes()).hexdigest()


def aliases(source,target,values):
    args = ['avr-objcopy']
    for name,value in values.items():
        args += ['--add-symbol',f'{name}=0x{value:x}']
    subprocess.run([*args,str(source),str(target)],check=True)
    assert binary(source,'.text') == binary(target,'.text')


def body_proofs(root):
    directory = root/'mux-field/proof'
    directory.mkdir(exist_ok=True)
    old = root/'mux-line/mux-line.elf'
    new = root/'mux-field/mux-field.elf'
    os,ns = symbols(old),symbols(new)
    old_alias,new_alias = directory/'row-symbols.elf',directory/'field-symbols.elf'
    aliases(old,old_alias,dict(spy_mux_draw_cells=os['spy_mux_draw_line']+2,
        spy_mux_audio_block=os['spy_mux_hsync']+14))
    aliases(new,new_alias,dict(spy_mux_draw_cells=ns['spy_mux_draw_line']+4,
        spy_mux_audio_block=ns['spy_mux_hsync']+16))
    row,field = row_generate(),field_generate()
    marker = '.section .text.spy_mux_draw_line'
    a = row[row.index(marker):]
    b = field[field.index(marker):]
    assert a.replace('rjmp .Lmux_cell_0\n','out _SFR_IO_ADDR(SPDR),r1\nnop\n',1) == b
    cells = b.replace('out _SFR_IO_ADDR(SPDR),r1\nnop\n.Lmux_cell_0:', '.Lmux_cell_0:',1)
    cells = cells.replace('.text.spy_mux_draw_line','.text.spy_mux_draw_cells').replace(
        '.global spy_mux_draw_line\nspy_mux_draw_line:', '.global spy_mux_draw_cells\nspy_mux_draw_cells:')
    macros = row[:row.index('.section .text.spy_mux_hsync')]
    audio = ('\n.section .text.spy_mux_audio_block,"ax",@progbits\n.global spy_mux_audio_block\nspy_mux_audio_block:\n'
        'lds r0,spy_packed_audio+SPY_INLINE_LAST_SAMPLE\nsts _SFR_MEM_ADDR(OCR2A),r0\n'
        'SPY_TONAL\nSPY_NOISE\nsts spy_packed_audio+SPY_INLINE_LAST_SAMPLE,r24\n')
    source = directory/'reused-body.S'
    write_if_changed(source,'#include <avr/io.h>\n#include "src/apu_inline.h"\n#define VIDEO _SFR_IO_ADDR(PORTC)\n'+macros+cells+audio)
    obj = directory/'reused-body.o'
    subprocess.run(['avr-gcc','-mmcu=atmega644','-Os','-g','-I..','-x','assembler-with-cpp','-c',
        str(source),'-o',str(obj)],cwd=ROOT/'default',check=True)
    proof = raster_instructions(old_alias,new_alias,obj,('spy_mux_draw_cells','spy_mux_audio_block'),False)
    return dict(instructions=proof,source=str(source.relative_to(ROOT)),source_sha256=h(source),object_sha256=h(obj),
        reference_text_unchanged=True)


def main():
    root = ROOT/'data/tests'
    reports = {}
    for name in ('mux-field','mux-cadence','mux-header','mux-room-preview'):
        path = root/name/'report.json'
        report = json.loads(path.read_text())
        assert report['passed'] and all(h(ROOT/p) == v for p,v in report['sources'].items())
        assert all(h(p) == v for p,v in report['dependencies'].items())
        elf = root/name/(name+'.elf')
        assert h(elf) == report['fixture_elf_sha256']
        raw,code = elf.with_suffix('.uze').read_bytes(),binary(elf)
        assert len(code) == struct.unpack_from('<I',raw,8)[0] == 7814
        assert raw[512:512+len(code)] == code and zlib.crc32(code) == struct.unpack_from('<I',raw,334)[0]
        assert raw[512+len(code):0xf200] == b'\xff'*(0xf200-512-len(code))
        assert raw[0xf200:] == (ROOT/'data/SpyVsSpy.dat').read_bytes()
        assert struct.unpack_from('<I',raw,405)[0] == len(raw)-0xf200
        assert h(elf.with_suffix('.uze')) == h(root/name/'run/fixture.uze') == report['fixture_uze_sha256']
        reports[name] = report
    field,cadence,header,preview = reports.values()
    assert len({r['fixture_uze_sha256'] for r in reports.values()}) == 1
    assert field['cases'] == len(field['results']) == 23 and field['pixel_checks'] == 1374208
    assert field['cache_checkpoints'] == 660 and sum(r['unsupported_emphasis'] for r in field['results']) == 1
    audit_path = root/'mux-plan/report.json'
    audit = json.loads(audit_path.read_text())
    assert audit['passed'] and all(h(ROOT/p) == v for p,v in audit['sources'].items())
    assert all(r['host_plan_report_sha256'] == h(audit_path) for r in reports.values())
    original = {r['name']:r for r in audit['results']}
    for row in field['results']:
        source = original[row['name']]
        data = field_input(source)
        path = root/'mux-field/inputs'/(row['name']+'.mux')
        assert path.read_bytes() == data
        if row['unsupported_emphasis']:
            assert row['rows'] == 0 and data[6] & 224
            continue
        assert h(path) == row['input_sha256'] and not data[6] & 224
        assert row['rows'] == 240 and row['second_field_probes'] == [0,15,16,239]
        assert h(ROOT/row['source']) == row['source_sha256'] == source['source_sha256']
        planned = plan((ROOT/row['source']).read_bytes(),1536)
        assert planned['admitted'] and row['cache_resets_per_field'] == int(planned['refill_bytes'] != 0)
        assert sha256(planned['initial']).hexdigest() == row['initial_cache_sha256']
        assert sha256(planned['final_cache']).hexdigest() == row['final_cache_sha256']
    assert cadence['kernel_phase_cases'] == len(cadence['phases']) == 192
    assert cadence['complete_fields'] == 8 and cadence['samples_checked'] == 2096
    assert [r['rendering_enabled'] for r in cadence['fields']] == [True,True,False,False]
    for row in cadence['fields']:
        assert row['fields'] == 2 and row['samples'] == 524 and row['field_clocks'] == 476840
        assert row['sample_interval'] == 1820 and row['low_widths'] == [68,142,774]
        assert h(root/'mux-cadence'/f"capture-{row['case']}.json") == row['capture_sha256']
        assert h(root/'direct-cadence'/f"capture-{row['case']}.json") == row['reference_capture_sha256']
    old_cadence = root/'direct-cadence/report.json'
    assert h(old_cadence) == cadence['preceding_cadence_report_sha256']
    assert header['cases'] == len(header['results']) == 22
    assert sum(r['status'] == 2 for r in header['results']) == 21
    assert sum(r['status'] == 1 for r in header['results']) == 1
    image = ROOT/preview['image']
    assert h(image) == preview['image_sha256'] and preview['pixels'] == 61440
    captured, = [r for r in field['results'] if r['name'] == 'captured-after-a']
    assert preview['native_dac_sha256'] == captured['rgb_sha256']
    with Image.open(image) as picture:
        assert picture.size == (256,240) and picture.mode == 'RGB'
        inverse = {((n & 7)*255//7,((n >> 3) & 7)*255//7,(n >> 6)*255//3):n for n in range(256)}
        pixels = bytes(inverse[p] for p in picture.getdata())
        assert sha256(pixels).hexdigest() == preview['native_dac_sha256']
    names = ('spy_mux_hsync','spy_mux_prefix','spy_mux_draw_line')
    regions = (('mux_palette_bands',240),('spy_packed_palrow',16),('spy_packed_audio',24),
        ('mux_stream_pointer',2),('mux_reload_required',1),('mux_reload_due',1),
        ('sync_pulse',1),('sync_flags',1),('render_lines_count',1))
    field_elf = root/'mux-field/mux-field.elf'
    controller = raster_instructions(field_elf,root/'mux-cadence/mux-cadence.elf',
        root/'mux-field/obj/video.o',names,True,regions,'spy_video_mux')
    reused = body_proofs(root)
    preceding_path = root/'mux-summary.json'
    preceding = json.loads(preceding_path.read_text())
    assert preceding['passed'] and preceding['qualification_makefile_sha256'] == h(ROOT/'default/Makefile.packed')
    assert not audit['original_chr_challenge']['capacities']['1536']['admitted']
    current_path = root/'stream-runtime/current-binding.json'
    current = json.loads(current_path.read_text())
    assert current['passed'] and h(ROOT/'default/SpyVsSpy.uze') == current['uze_sha256']
    result = dict(passed=True,scope=__doc__,tool_sha256=h(Path(__file__)),reports={n:h(root/n/'report.json') for n in reports},
        preceding_summary_sha256=h(preceding_path),qualification_makefile_sha256=h(ROOT/'default/Makefile.packed'),
        original_fields_considered=23,full_mixed_fields=22,emphasis_rejections=1,pixel_checks=1374208,
        cache_checkpoints=660,second_field_probes_per_image=4,continuous_mixer_fields=8,pwm_samples=2096,
        kernel_phase_cases=192,structural_header_rejections=21,unsupported_header_emphasis_rejections=1,
        field_clocks=476840,scanline_clocks=1820,first_pixel_clock=299,active_pixel_clocks=1472,
        field_record_bytes=92,cache_bytes=1536,cache_guard_bytes=35,prefix_clocks=132,draw_clocks=1481,
        tested_field_and_cadence_instructions=controller,reused_row_and_audio_bodies=reused,
        native_room_image=preview['image'],native_room_image_sha256=preview['image_sha256'],
        current_build_binding_sha256=h(current_path),normal_uze_sha256=current['uze_sha256'],
        autonomous_mixed_field_scanout_implemented=True,native_pixel_time_refill_implemented=True,
        native_row_header_fetch_implemented=True,native_palette_updates_implemented=True,
        interruptible_blanking_cache_reset_qualified=True,native_field_planner_implemented=False,
        valid_dense_oam_challenge_rejected=True,all_source_inputs_qualified=False,full_game_fit_qualified=False,
        source_audio_controls_qualified=False,physical_board_qualified=False,gameplay_integrated=False,uzenet_implemented=False)
    write_if_changed(root/'mux-field-summary.json',json.dumps(result,indent=2)+'\n')
    print('PASS: 22 autonomous native mixed images, cache refills/resets, 8 audio fields and original row/mixer bodies; native planning/gameplay remain open')


if __name__ == '__main__':
    main()
