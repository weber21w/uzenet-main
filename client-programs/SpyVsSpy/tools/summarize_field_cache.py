#!/usr/bin/env python3
"""Bind native published-field metadata, cached colors, pixels and partial sizing.

Two selected rows repeat after preparation. This does not qualify complete
field streaming, source cadence, physical geometry, audio/UART or gameplay.
"""
from hashlib import sha256
import json
from pathlib import Path
import subprocess
import tempfile
from rom import ROOT,write_if_changed


def h(p):return sha256(Path(p).read_bytes()).hexdigest()


def main():
    directory=ROOT/'data/tests';reports={}
    for name in ('sparse-schedule/report.json','field-pair-video/report.json','schedule-resident-budget/report.json'):
        r=json.loads((directory/name).read_text());assert r['passed']
        assert all(h(ROOT/p)==v for p,v in r['sources'].items()),('Stale sources',name)
        assert all(h(p)==v for p,v in r.get('dependencies',{}).items()),('Stale dependencies',name)
        reports[name]=r
    metadata,video,budget=reports.values()
    assert metadata['native_fields']==23 and metadata['generated_metadata_layouts']==1
    assert metadata['valid_load_calls']==96 and metadata['validated_row_lookups']==23040
    assert metadata['malformed_or_invalid_loads']==280 and metadata['direct_length_lookups']==258
    assert metadata['cache_bytes']==246 and metadata['packed_length_bytes']==150
    assert metadata['bad_load_destination_unchanged'] and metadata['field_immutability_required']
    assert metadata['source_ram_bytes_preserved']==2048 and metadata['lut_bytes_preserved']==1025
    assert metadata['external_memory_unchanged']
    assert video['source_native_fields']==23 and video['palette_cases']==136
    assert len(video['results'])==24 and video['beam_pixels']==2826240
    rejected=[r for r in video['results'] if r['unsupported_emphasis']]
    assert len(rejected)==1 and rejected[0]['beam_pixels']==0
    assert all(r['beam_pixels']==122880 for r in video['results'] if not r['unsupported_emphasis'])
    assert video['live_ppu_palette_deliberately_stale'] and video['cache_and_source_preserved'] and video['external_fields_unchanged']
    assert all(r['function_cycles']==15276 and r['status']==0 for r in video['palette_results'] if not r['mask']&224)
    assert all(r['status']==1 for r in video['palette_results'] if r['mask']&224)
    assert metadata['selected_load_function_cycle_range']==[24579,24582]
    assert budget['metadata_cache_bytes']==246 and budget['metadata_header_stack_bytes']==64 and budget['palette_scratch_stack_bytes']==48
    assert budget['sram_sections_disjoint'];intervals=sorted(budget['sram_sections'].values())
    assert all(0x100<=s<e<=0x1100 for s,e in intervals)
    assert all(l[1]<=r[0] for l,r in zip(intervals,intervals[1:]))
    allocated=sum(e-s for s,e in intervals)+sum(budget['excluded_caller_buffers'].values())
    assert allocated==budget['diagnostic_and_caller_sram_bytes']
    assert h(directory/'pair-resident-budget/report.json')==budget['baseline_report_sha256']
    cartridges={}
    for name,r in (('sparse-schedule',metadata),('field-pair-video',video),('schedule-resident-budget',budget)):
        elf=directory/name/(name+'.elf');assert h(elf)==r['fixture_elf_sha256']
        with tempfile.TemporaryDirectory(prefix='spy-field-cache-') as temporary:
            binary=Path(temporary)/'program.bin';subprocess.run(['avr-objcopy','-O','binary',str(elf),str(binary)],check=True)
            program=binary.read_bytes()
        uze=elf.with_suffix('.uze');raw=uze.read_bytes()
        assert raw[512:512+len(program)]==program and raw[0xf200:]==(ROOT/'data/SpyVsSpy.dat').read_bytes()
        if 'fixture_uze_sha256' in r:assert h(uze)==r['fixture_uze_sha256']
        cartridges[name]=h(uze)
    for r in video['results']:assert h(directory/'field-pair-video'/r['name']/'fixture.uze')==video['fixture_uze_sha256']
    parent_path=directory/'sparse-summary.json';parent=json.loads(parent_path.read_text());assert parent['passed']
    for row in video['results']:assert parent['native_field_archives'][row['source']]==h(ROOT/row['source'])
    current_path=directory/'stream-runtime/current-binding.json';current=json.loads(current_path.read_text())
    assert current['passed'] and parent['current_build_binding_sha256']==h(current_path)
    assert h(ROOT/'default/SpyVsSpy.uze')==current['uze_sha256'] and h(ROOT/'default/SpyVsSpy.elf')==current['current_elf_sha256']
    result=dict(passed=True,scope=__doc__,cache_bytes=246,native_fields=23,valid_load_calls=96,
        row_length_lookups=23040,malformed_or_invalid_loads=280,direct_lookup_cases=258,
        cached_palette_cases=136,beam_pixels=2826240,unsupported_emphasis_field_cases=1,
        metadata_function_cycle_range=[24579,24582],palette_function_cycles=15276,
        sum_of_selected_function_cycles_before_other_work=[39855,39858],
        partial_program_bytes=budget['fixture_program_bytes'],counted_sram_bytes=allocated,
        remaining_before_final_services_and_stack=4096-allocated,
        reports={p:h(directory/p) for p in reports},cartridge_sha256=cartridges,
        sparse_producer_summary_sha256=h(parent_path),current_build_binding_sha256=h(current_path),
        normal_uze_sha256=current['uze_sha256'],qualification_makefile_sha256=h(ROOT/'default/Makefile.field-cache'),tool_sha256=h(Path(__file__)),
        full_field_streaming_implemented=False,source_cadence_qualified=False,publication_deadline_qualified=False,
        physical_nes_geometry_qualified=False,audio_uart_integrated=False,gameplay_integrated=False,
        full_game_sram_allocation_qualified=False)
    write_if_changed(directory/'field-cache-summary.json',json.dumps(result,indent=2)+'\n')
    print('PASS: published-field cache, atomic errors, native cached colors/pixels, partial allocation and current build')


if __name__=='__main__':main()
