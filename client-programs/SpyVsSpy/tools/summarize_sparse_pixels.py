#!/usr/bin/env python3
"""Bind the isolated SRAM pixel kernel's native beam and cartridge evidence."""
from hashlib import sha256
import json
from pathlib import Path
import subprocess
import tempfile
from generate_sparse_scanline import generate,WIDTHS
from rom import ROOT,write_if_changed


def h(path):return sha256(Path(path).read_bytes()).hexdigest()


def main():
    directory=ROOT/'data/tests/sparse-pixels';path=directory/'report.json';r=json.loads(path.read_text());assert r['passed']
    assert all(h(ROOT/p)==v for p,v in r['sources'].items())
    assert all(h(p)==v for p,v in r['dependencies'].items())
    assert (ROOT/'data/sparse/scanline.inc').read_text()==generate()
    assert r['selected_draw_function_cycles']==[1510] and tuple(r['pixel_intervals'])==WIDTHS
    assert r['active_cycles']==1472 and r['line_cycles']==1820 and r['bss_end']==0xd96
    assert len(r['results'])==15 and all(v['rows']==240 and v['repeated_field_pixels']==61440 for v in r['results'])
    elf=directory/'sparse-pixels.elf';uze=elf.with_suffix('.uze');assert h(elf)==r['fixture_elf_sha256']
    with tempfile.TemporaryDirectory(prefix='spy-sparse-pixels-') as temporary:
        binary=Path(temporary)/'program.bin';subprocess.run(['avr-objcopy','-O','binary',str(elf),str(binary)],check=True)
        program=binary.read_bytes()
    cartridge=uze.read_bytes();assert cartridge[512:512+len(program)]==program
    assert cartridge[0xf200:]==(ROOT/'data/SpyVsSpy.dat').read_bytes()
    native_inputs={}
    for row in r['results']:
        assert h(directory/row['name']/'fixture.uze')==h(uze),('Changed tested cartridge',row['name'])
        if row['source']:native_inputs[row['source']]=h(ROOT/row['source'])
    parent_path=ROOT/'data/tests/sparse-summary.json';parent=json.loads(parent_path.read_text());assert parent['passed']
    for name,digest in parent['reports'].items():assert h(ROOT/'data/tests'/name)==digest
    for name,digest in native_inputs.items():assert parent['native_field_archives'][name]==digest
    current_path=ROOT/'data/tests/stream-runtime/current-binding.json';current=json.loads(current_path.read_text())
    assert current['passed'] and h(ROOT/'default/SpyVsSpy.uze')==current['uze_sha256']
    assert h(ROOT/'default/SpyVsSpy.elf')==current['current_elf_sha256']
    report=dict(passed=True,scope='Isolated generated AVR SRAM pixel kernel. Each fixture repeats one packed row over 240 lines; no SPI field streaming or game integration.',
        cases=15,first_field_pixels=15*61440,repeated_field_pixels=15*61440,total_beam_pixels=15*122880,
        active_cycles=1472,line_cycles=1820,pixel_intervals=WIDTHS,draw_function_cycles=1510,
        source_ram_bytes_preserved=2048,lut_bytes=1025,fixture_program_bytes=len(program),fixture_sram_bytes=0xd96-0x100,
        stack_headroom_before_other_services=0x1100-0xd96,report_sha256=h(path),fixture_elf_sha256=h(elf),fixture_uze_sha256=h(uze),
        native_input_fields=native_inputs,sparse_producer_summary_sha256=h(parent_path),current_build_binding_sha256=h(current_path),
        normal_uze_sha256=current['uze_sha256'],tool_sha256=h(Path(__file__)),
        full_field_streaming_implemented=False,spi_prefetch_implemented=False,audio_uart_integrated=False,
        physical_nes_geometry_qualified=False,production_mainloop_integrated=False)
    write_if_changed(ROOT/'data/tests/sparse-pixel-summary.json',json.dumps(report,indent=2)+'\n')
    print('PASS: 1,843,200 uncropped pixel-kernel beam samples, repeated fields, 1510-clock draw calls and preserved source RAM')


if __name__=='__main__':main()
