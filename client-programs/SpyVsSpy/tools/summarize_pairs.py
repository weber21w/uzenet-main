#!/usr/bin/env python3
"""Bind native SPI-to-pair decoding and two-row common pixel-path qualification.

The two rows are received before scanout. Active SPI overlap, complete field
streaming, final physical geometry, audio/UART and gameplay remain unqualified.
"""
from hashlib import sha256
import json
from pathlib import Path
import subprocess
import tempfile
from generate_pair_scanline import generate,WIDTHS
from rom import ROOT,write_if_changed


def h(path):return sha256(Path(path).read_bytes()).hexdigest()


def main():
    directory=ROOT/'data/tests';reports={}
    for name in ('pair-receiver/report.json','pair-video/report.json','pair-resident-budget/report.json'):
        r=json.loads((directory/name).read_text());assert r['passed']
        assert all(h(ROOT/p)==v for p,v in r['sources'].items()),('Stale source',name)
        assert all(h(p)==v for p,v in r.get('dependencies',{}).items()),('Stale dependency',name)
        reports[name]=r
    receiver,video,budget=reports.values()
    assert receiver['cases']==169 and receiver['calls']==1014 and receiver['chain_replays']==3
    assert receiver['spi_spacing_clocks']==18 and receiver['bytes_per_output_row']==128
    assert all(v['function_cycles']==18*v['raw_bytes']+31 for v in receiver['results'])
    assert receiver['source_bytes_preserved']==2048 and receiver['lut_bytes_preserved']==1025
    assert receiver['external_memory_unchanged']
    assert video['draw_function_cycles']==[1510] and tuple(video['pixel_intervals'])==WIDTHS
    assert video['active_cycles']==1472 and video['line_cycles']==1820
    assert len(video['results'])==16 and video['beam_pixels']==1966080
    assert all(v['rows']==v['repeated_rows']==240 for v in video['results'])
    assert video['shared_workspace_bytes']==278 and video['pair_row_buffers']==2 and video['pair_row_bytes']==128
    assert video['source_ram_preserved'] and video['expanded_rows_preserved'] and video['spi_stream_unchanged']
    assert (ROOT/'data/sparse/pair-scanline.inc').read_text()==generate()
    assert budget['workspace_and_active_rows_share_storage'] and budget['exclusive_phase_ownership_required']
    assert budget['sram_sections_disjoint'] and budget['shared_workspace_bytes']==278
    intervals=sorted(budget['sram_sections'].values())
    assert all(0x100<=s<e<=0x1100 for s,e in intervals)
    assert all(l[1]<=r[0] for l,r in zip(intervals,intervals[1:]))
    allocated=sum(e-s for s,e in intervals)+sum(budget['excluded_caller_buffers'].values())
    assert allocated==budget['diagnostic_and_caller_sram_bytes']
    assert 'sparse_line_workspace' not in budget['excluded_caller_buffers']
    cartridges={}
    for name,r in (('pair-receiver',receiver),('pair-video',video),('pair-resident-budget',budget)):
        elf=directory/name/(name+'.elf');assert h(elf)==r['fixture_elf_sha256']
        with tempfile.TemporaryDirectory(prefix='spy-pair-proof-') as temporary:
            binary=Path(temporary)/'program.bin';subprocess.run(['avr-objcopy','-O','binary',str(elf),str(binary)],check=True)
            program=binary.read_bytes()
        cartridge=elf.with_suffix('.uze');raw=cartridge.read_bytes()
        assert raw[512:512+len(program)]==program and raw[0xf200:]==(ROOT/'data/SpyVsSpy.dat').read_bytes()
        if 'fixture_uze_sha256' in r:assert h(cartridge)==r['fixture_uze_sha256']
        cartridges[name]=h(cartridge)
    for row in video['results']:assert h(directory/'pair-video'/row['name']/'fixture.uze')==video['fixture_uze_sha256']
    parent_path=directory/'sparse-summary.json';parent=json.loads(parent_path.read_text());assert parent['passed']
    assert h(directory/'sparse-resident-budget/report.json')==budget['baseline_report_sha256']
    for row in video['results']:
        if row['source']:assert parent['native_field_archives'][row['source']]==h(ROOT/row['source'])
    current_path=directory/'stream-runtime/current-binding.json';current=json.loads(current_path.read_text())
    assert current['passed'] and h(ROOT/'default/SpyVsSpy.uze')==current['uze_sha256']
    assert h(ROOT/'default/SpyVsSpy.elf')==current['current_elf_sha256']
    assert parent['current_build_binding_sha256']==h(current_path)
    largest_native=max(v['function_cycles'] for v in receiver['results'] if v['raw_bytes']<=100)
    assert largest_native==1831
    nops=generate().splitlines().count('nop');assert nops==440
    result=dict(passed=True,scope=__doc__,receiver_cases=169,receiver_calls=1014,chain_replays=3,
        spi_spacing_clocks=18,maximum_native_field_block_call_cycles=largest_native,
        video_cases=16,video_beam_pixels=1966080,draw_function_cycles=1510,draw_nop_cycles=nops,
        draw_cycles_excluding_nops=1510-nops,pixel_intervals=WIDTHS,
        shared_workspace_bytes=278,pair_row_bytes=128,pair_row_buffers=2,source_ram_preserved=2048,
        partial_program_bytes=budget['fixture_program_bytes'],counted_sram_bytes=allocated,
        remaining_before_final_services_and_stack=4096-allocated,
        reports={p:h(directory/p) for p in reports},cartridge_sha256=cartridges,
        sparse_producer_summary_sha256=h(parent_path),current_build_binding_sha256=h(current_path),
        normal_uze_sha256=current['uze_sha256'],qualification_makefile_sha256=h(ROOT/'default/Makefile.pairs'),tool_sha256=h(Path(__file__)),
        active_spi_overlap_implemented=False,complete_field_streaming_implemented=False,
        physical_nes_geometry_qualified=False,uart_audio_integrated=False,gameplay_integrated=False,
        full_game_sram_allocation_qualified=False,production_deadline_qualified=False)
    write_if_changed(directory/'pair-summary.json',json.dumps(result,indent=2)+'\n')
    print('PASS: native pair receiver, alternating-row beam, shared storage, partial sizing and current build binding')


if __name__=='__main__':main()
