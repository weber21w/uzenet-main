#!/usr/bin/env python3
"""Bind indexed native foreground searches, collision checks and exact plan equivalence.

Unused historical spans are reused while live unchanged aliases stay protected.
All changed rows are staged before commit; rejected candidates preserve the
published image. Exhausted/streaming cases use the complete native fallback.
There is no live timing guarantee.
The deployable game still stops at room setup; gameplay/audio/network work stays
unfinished. Candidate data is SPI RAM, never executable overlays or SD files.
"""
from hashlib import sha256
import json
from pathlib import Path
import struct
import subprocess
import zlib
from check_mux_append_retained import verify
from rom import ROOT,source_rom,write_if_changed
from summarize_queue_video import raster_instructions
from summarize_repeat_video import binary,symbols
from summarize_sparse_cell import compiled_section
from summarize_mux_append import prefill_instructions


def h(path):return sha256(Path(path).read_bytes()).hexdigest()


def instruction_bindings(root):
    cold=root/'mux-indexed-retained/mux-indexed-retained.elf'
    video=root/'mux-indexed-video/mux-indexed-video.elf'
    old_cold=root/'mux-append-retained/mux-append-retained.elf'
    directory=root/'mux-indexed-video/proof';directory.mkdir(exist_ok=True)
    proofs={}
    for stem,names,reference,target in (
        ('mux_indexed_retained',('spy_mux_indexed_retained_field','spy_mux_indexed_increment_retained_field'),cold,video),
        ('mux_guard_plan',('spy_mux_guard_plan',),old_cold,cold),
        ('mux_append_retained',('spy_mux_build_guard_retained_field',),old_cold,cold),
        ('mux_retained_field',('spy_mux_retained_foreground','spy_mux_retained_shared','spy_mux_retained_field'),old_cold,cold),
        ('mux_unique_stream',('spy_mux_unique_aliases','spy_mux_unique_init','spy_mux_unique_target_length','spy_mux_unique_pointer','spy_mux_unique_overlaps'),old_cold,cold),
        ('mux_unique_field',('spy_mux_unique_fallback','spy_mux_unique_retained_field'),old_cold,cold),
        ('mux_unique_init_core',('spy_mux_unique_init_core',),old_cold,cold),
    ):
        obj=directory/(stem+'.o')
        subprocess.run(['avr-gcc','-mmcu=atmega644','-Os','-g','-x','assembler-with-cpp','-c',
            str(ROOT/'src'/(stem+'.S')),'-o',str(obj)],cwd=ROOT/'default',check=True)
        p=raster_instructions(reference,target,obj,names,False)
        for name in names:compiled_section(obj,name,p[name])
        proofs.update(p)
        if stem=='mux_unique_stream':proofs['spy_mux_unique_prefill_read']=prefill_instructions(old_cold,cold,obj)
    regions=(('mux_palette_bands',240),('spy_packed_palrow',16),('spy_packed_audio',24),
        ('mux_stream_pointer',2),('mux_reload_required',1),('mux_reload_due',1),('sync_pulse',1),('sync_flags',1),('render_lines_count',1))
    raster=raster_instructions(root/'mux-append-video/mux-append-video.elf',video,
        root/'mux-indexed-video/obj/video.o',('spy_mux_hsync','spy_mux_prefix','spy_mux_draw_line'),True,regions,'spy_video_mux')
    return dict(native_reclamation_and_inherited_preparation=proofs,inherited_raster_and_inline_audio=raster)

def main():
    root=ROOT/'data/tests';reports={};programs={}
    for name in ('mux-indexed-retained','mux-indexed-video'):
        r=json.loads((root/name/'report.json').read_text())
        assert r['passed'] and r['rom_sha256']==h(source_rom())
        assert all(h(ROOT/p)==v for p,v in r['sources'].items())
        assert all(h(p)==v for p,v in r.get('dependencies',{}).items())
        assert all(h(p)==v for p,v in r['bindings'].items())
        elf=root/name/(name+'.elf');assert h(elf)==r['fixture_elf_sha256']
        code,raw=binary(elf),elf.with_suffix('.uze').read_bytes()
        assert raw[0x199]==4 and len(code)==struct.unpack_from('<I',raw,8)[0]<=61440
        assert raw[512:512+len(code)]==code and zlib.crc32(code)==struct.unpack_from('<I',raw,334)[0]
        assert raw[512+len(code):0xf200]==b'\xff'*(0xf200-512-len(code))
        assert raw[0xf200:]==(ROOT/'data/SpyVsSpy.dat').read_bytes()
        assert struct.unpack_from('<I',raw,405)[0]==len(raw)-0xf200
        assert h(elf.with_suffix('.uze'))==h(root/name/'run/fixture.uze')==r['fixture_uze_sha256']
        reports[name],programs[name]=r,len(code)
    cold,video=reports.values()
    assert cold['source_cases']==24 and cold['cases']==len(cold['results'])==192
    assert cold['candidate_base']==0x28200 and cold['candidate_end']==0x2de7c
    baseline_path=root/'mux-reclaim-retained/report.json'
    baseline=json.loads(baseline_path.read_text())
    assert cold['baseline_report_sha256']==h(baseline_path)
    previous_rows={(r['name'],r['step']):r for r in baseline['results']}
    assert cold['native_signature_index_implemented'] and cold['index_base']==0x2e240 and cold['index_end']==0x2ec63
    assert cold['cache_reclamation_implemented'] and cold['new_row_deduplication_implemented']
    assert cold['bitmap_base']==0x2e200 and cold['bitmap_end']==0x2e230
    assert any(r['mode']==0 and r['allocated_after']<r['allocated_before'] for r in cold['results'])
    assert any(r['mode']==0 and r['overwritten_cache_bytes']>0 for r in cold['results'])
    churn=[r for r in cold['results'] if r['step'].startswith('churn-')]
    assert len(churn)==24 and all(r['mode']==0 for r in churn)
    assert len({r['allocated_after'] for r in churn})<=2
    assert any(r['mode']==1 for r in cold['results'])
    for row in cold['results']:
        p=ROOT/row['plan_file'];assert h(p)==row['plan_sha256'] and p.stat().st_size==23775
        previous_row=previous_rows[row['name'],row['step']]
        assert row['baseline_plan_sha256']==previous_row['plan_sha256']==row['plan_sha256']
        assert row['baseline_cycles']==previous_row['cycles']
        if row['mode']==0:assert row['guarded'] and 0<=row['allocated_before']<=1536 and 0<=row['allocated_after']<=1536
    assert video['cases']==len(video['results'])==26 and video['native_fields']==50
    assert video['native_pixel_checks']==3072000 and video['cache_checkpoints']==1500 and video['emphasis_rejections']==1
    for row in video['results']:
        assert h(ROOT/row['source'])==row['source_sha256'] and h(ROOT/row['plan_file'])==row['plan_sha256']
        verify((ROOT/row['plan_file']).read_bytes(),(ROOT/row['source']).read_bytes())
        assert row['native_fields']==(0 if row['unsupported_emphasis'] else 2)
        if row['native_fields']:assert row['line_clocks']==1820 and row['field_clocks']==476840
    edited=next(r for r in video['results'] if r['name']=='captured-room-sprite-tile')
    assert edited['append_mode']==0 and edited['guard_protocol']==1
    dense=next(r for r in video['results'] if r['name']=='dense-original-chr-sprite-tile')
    assert dense['guard_protocol']==2 and dense['initial_foreground_bytes']==1524 and dense['new_foreground_bytes']==448
    edge_path=root/'mux-indexed-retained/edges-report.json';edges=json.loads(edge_path.read_text())
    assert edges['passed'] and edges['cases']==14 and edges['successful_commit_after_rejections']
    assert edges['historical_full_high_water_reclaimed']
    assert edges['host_collision_fault_injection'] and edges['signature_collision_probe']['differing_payloads']>0
    assert edges['parent_report_sha256']==h(root/'mux-indexed-retained/report.json')
    assert all(h(ROOT/p)==v for p,v in edges['sources'].items())
    assert edges['fixture_elf_sha256']==cold['fixture_elf_sha256'] and edges['fixture_uze_sha256']==cold['fixture_uze_sha256']
    proofs=instruction_bindings(root)
    previous=root/'mux-reclaim-summary.json';preceding=json.loads(previous.read_text())
    assert preceding['passed'] and preceding['qualification_makefile_sha256']==h(ROOT/'default/Makefile.packed')
    binding=root/'stream-runtime/current-binding.json';current=json.loads(binding.read_text())
    assert current['passed'] and h(ROOT/'default/SpyVsSpy.uze')==current['uze_sha256']
    reused=[r for r in cold['results'] if r['mode']==0];rebuilt=[r for r in cold['results'] if r['mode']==1]
    result=dict(passed=True,scope=__doc__,tool_sha256=h(Path(__file__)),
        reports={name:h(root/name/'report.json') for name in reports},edges_report_sha256=h(edge_path),program_bytes=programs,
        baseline_report_sha256=h(baseline_path),preceding_summary_sha256=h(previous),qualification_makefile_sha256=h(ROOT/'default/Makefile.packed'),
        signature_collision_probe=edges['signature_collision_probe'],native_instruction_bindings=proofs,source_cases=24,native_updates=192,reclaim_updates=len(reused),cold_fallbacks=len(rebuilt),
        reclaim_update_clocks=[min(r['cycles'] for r in reused),max(r['cycles'] for r in reused)],
        cold_fallback_clocks=[min(r['cycles'] for r in rebuilt),max(r['cycles'] for r in rebuilt)],
        updates_reusing_old_cache_bytes=sum(r['overwritten_cache_bytes']>0 for r in reused),
        updates_reducing_live_bound=sum(r['allocated_after']<r['allocated_before'] for r in reused),
        faster_incremental_updates=sum(r['cycles']<r['baseline_cycles'] for r in reused),
        slower_incremental_updates=sum(r['cycles']>r['baseline_cycles'] for r in reused),
        captured_room_comparisons=[{k:r[k] for k in ('step','cycles','baseline_cycles')} for r in reused
            if r['name']=='captured-after-a' and not r['step'].startswith('churn-')],
        native_video_cases=26,native_fields=50,native_pixel_checks=3072000,cache_checkpoints=1500,emphasis_rejections=1,
        admission_failures=14,repeat_sprite_updates=24,candidate_base=0x28200,candidate_end=0x2de7c,candidate_bytes=23676,
        unique_row_metadata_end=0x2e1e2,native_shared_row_lifetime_streaming_implemented=True,
        tested_spi_banks=4,native_fg_append_implemented=True,cache_reclamation_implemented=True,
        native_signature_index_implemented=True,all_native_plan_bytes_match_reference=True,
        index_base=0x2e240,index_end=0x2ec63,index_bytes=2595,
        new_row_deduplication_implemented=True,bitmap_base=0x2e200,bitmap_end=0x2e230,live_update_deadline_qualified=False,
        full_game_fit_qualified=False,source_audio_controls_qualified=False,gameplay_integrated=False,
        physical_board_qualified=False,uzenet_implemented=False,current_build_binding_sha256=h(binding),normal_uze_sha256=current['uze_sha256'])
    write_if_changed(root/'mux-indexed-summary.json',json.dumps(result,indent=2)+'\n')
    print('PASS: indexed native search, 192 byte-identical plans, forced collisions and 50 fields; live timing/gameplay remain open')


if __name__=='__main__':main()
