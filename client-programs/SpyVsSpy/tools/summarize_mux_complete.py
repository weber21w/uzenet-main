#!/usr/bin/env python3
"""Bind native streaming fallback, complete source plans and continuous raster.

All 24 current source cases have native plans; emphasis remains a DAC rejection.
This corpus is not a universal source-scene admission or game memory-fit bound.
Cold preparation, incremental updates, source timing/gameplay, hardware and
Uzenet rollback remain separate unfinished work. The default build is unchanged.
"""
from hashlib import sha256
import json
from pathlib import Path
import struct
import subprocess
import zlib
from audit_mux_plan import package
from mux_format import plan as streaming_plan
from mux_shared_format import plan
from rom import ROOT,source_rom,write_if_changed
from summarize_queue_video import raster_instructions
from summarize_repeat_video import binary,symbols


def h(path):
    return sha256(Path(path).read_bytes()).hexdigest()


def main():
    root=ROOT/'data/tests'
    reports={};programs={}
    for name in ('mux-stream-plan','mux-stream-errors','mux-complete-plan','mux-complete-video'):
        r=json.loads((root/name/'report.json').read_text())
        assert r['passed'] and all(h(ROOT/p)==v for p,v in r['sources'].items())
        assert all(h(p)==v for p,v in r.get('dependencies',{}).items())
        assert all(h(p)==v for p,v in r.get('bindings',{}).items())
        if 'rom_sha256' in r:assert h(source_rom())==r['rom_sha256']
        elf=root/name/(name+'.elf');assert h(elf)==r['fixture_elf_sha256']
        raw,code=elf.with_suffix('.uze').read_bytes(),binary(elf)
        assert len(code)==struct.unpack_from('<I',raw,8)[0]<=61440
        assert raw[512:512+len(code)]==code and zlib.crc32(code)==struct.unpack_from('<I',raw,334)[0]
        assert raw[512+len(code):0xf200]==b'\xff'*(0xf200-512-len(code))
        assert raw[0xf200:]==(ROOT/'data/SpyVsSpy.dat').read_bytes()
        assert struct.unpack_from('<I',raw,405)[0]==len(raw)-0xf200
        assert h(elf.with_suffix('.uze'))==h(root/name/'run/fixture.uze')==r['fixture_uze_sha256']
        programs[name]=len(code);reports[name]=r
    stream,errors,cold,video=reports.values()
    assert stream['cases']==len(stream['results'])==24 and stream['native_calls']==48
    assert stream['rows_checked']==5561 and stream['refill_bytes_checked']==114387
    dense,=[r for r in stream['results'] if r['name']=='original-chr-oam-challenge']
    assert dense['status']==2 and dense['first_missing_row']==dense['rows']==41
    for row in stream['results']:
        assert h(ROOT/row['source'])==row['source_sha256'] and h(ROOT/row['snapshot'])==row['snapshot_sha256']
        candidate=streaming_plan((ROOT/row['source']).read_bytes(),1536)
        assert row['admitted']==candidate['admitted'] and row['rows']==len(candidate['rows'])
        assert row['initial_cache_sha256']==sha256(candidate['initial']).hexdigest()
        cache=bytearray(candidate['initial'])
        for record in candidate['rows']:
            at=record['write_offset'];cache[at:at+len(record['refill'])]=record['refill']
        assert row['simulated_cache_sha256']==sha256(cache).hexdigest()
    assert errors['cases']==len(errors['results'])==36
    assert errors['malformed_snapshots']==19 and errors['invalid_row_calls']==17
    assert errors['original_dictionary_report_sha256']==h(root/'mux-dictionary/report.json')
    for row in errors['results']:
        assert row['status']==1
        if row['kind']=='snapshot':assert h(ROOT/row['input_file'])==row['input_sha256']
    assert cold['cases']==len(cold['results'])==video['cases']==len(video['results'])==24
    assert cold['native_calls']==48 and (cold['shared_cases'],cold['streaming_cases'])==(17,7)
    assert video['native_fields']==46 and video['native_pixel_checks']==2826240
    assert video['cache_checkpoints']==1380 and video['emphasis_rejections']==1
    seen={r['name']:r for r in video['results']}
    for row in cold['results']:
        other=seen[row['name']]
        assert h(ROOT/row['source'])==row['source_sha256']==other['source_sha256']
        assert h(ROOT/row['snapshot'])==row['snapshot_sha256']
        chosen=plan((ROOT/row['source']).read_bytes());assert chosen['admitted']
        gold=bytearray(package((ROOT/row['source']).read_bytes(),chosen));gold[4]=2;gold[54]=int(chosen['refill_bytes']!=0)
        assert (ROOT/row['plan_file']).read_bytes()==(ROOT/other['plan_file']).read_bytes()==gold
        assert h(ROOT/row['plan_file'])==row['plan_sha256']==other['plan_sha256']
        assert row['immutable_foreground_cache']==other['immutable_foreground_cache']==chosen['immutable_foreground_cache']
        assert row['initial_foreground_bytes']==other['initial_foreground_bytes']==chosen['initial_foreground_bytes']
        assert row['new_foreground_bytes']==other['new_foreground_bytes']==chosen['refill_bytes']
        assert other['cache_resets_per_field']==gold[54]
        assert other['native_fields']==(0 if other['unsupported_emphasis'] else 2)
        if other['native_fields']:assert other['line_clocks']==1820 and other['field_clocks']==476840
    proof_dir=root/'mux-complete-video/proof';proof_dir.mkdir(exist_ok=True)
    cold_elf=root/'mux-complete-plan/mux-complete-plan.elf'
    video_elf=root/'mux-complete-video/mux-complete-video.elf'
    proofs={}
    for stem,names in (('mux_complete_field',('spy_mux_complete_field',)),
                       ('mux_stream_init',('spy_mux_stream_init',)),
                       ('mux_stream_row',('spy_mux_stream_row','spy_mux_stream_overlaps'))):
        obj=proof_dir/(stem+'.o')
        subprocess.run(['avr-gcc','-mmcu=atmega644','-Os','-g','-x','assembler-with-cpp','-c',str(ROOT/'src'/(stem+'.S')),'-o',str(obj)],
            cwd=ROOT/'default',check=True)
        proofs.update(raster_instructions(cold_elf,video_elf,obj,names,False))
    regions=(('mux_palette_bands',240),('spy_packed_palrow',16),('spy_packed_audio',24),
        ('mux_stream_pointer',2),('mux_reload_required',1),('mux_reload_due',1),('sync_pulse',1),
        ('sync_flags',1),('render_lines_count',1))
    inherited=raster_instructions(root/'mux-native-video/mux-native-video.elf',video_elf,
        root/'mux-complete-video/obj/video.o',('spy_mux_hsync','spy_mux_prefix','spy_mux_draw_line'),True,regions,'spy_video_mux')
    vs,cs=symbols(video_elf),symbols(cold_elf)
    assert vs['mux_palette_bands']==0x800100 and vs['spy_packed_audio']==0x800200
    assert vs['mux_fg_cache']==cs['mux_prepare_workspace']==0x800400
    assert vs['mux_lut']==cs['mux_prepare_lut']==0x800b00
    assert cs['_end']==0x801000 and vs['__bss_end']<=0x800400
    previous_path=root/'mux-native-summary.json';previous=json.loads(previous_path.read_text())
    assert previous['passed'] and previous['qualification_makefile_sha256']==h(ROOT/'default/Makefile.packed')
    current_path=root/'stream-runtime/current-binding.json';current=json.loads(current_path.read_text())
    assert current['passed'] and h(ROOT/'default/SpyVsSpy.uze')==current['uze_sha256']
    result=dict(passed=True,scope=__doc__,tool_sha256=h(Path(__file__)),
        reports={name:h(root/name/'report.json') for name in reports},program_bytes=programs,
        preceding_summary_sha256=h(previous_path),qualification_makefile_sha256=h(ROOT/'default/Makefile.packed'),
        source_cases=24,shared_cases=17,streaming_cases=7,native_complete_plan_calls=48,
        standalone_stream_rows=5561,standalone_stream_refill_bytes=114387,stream_rejections=36,
        complete_native_fields=46,native_pixel_checks=2826240,cache_checkpoints=1380,
        emphasis_rejections=1,stream_scratch_base=0x1dd00,stream_scratch_end=0x1e623,
        cold_and_raster_linked_planner_instructions=proofs,inherited_raster_and_inline_audio_instructions=inherited,
        native_shared_and_streaming_planner_implemented=True,host_plans_supplied=False,
        all_source_inputs_qualified=False,incremental_preparation_implemented=False,production_deadline_qualified=False,
        full_game_fit_qualified=False,source_audio_controls_qualified=False,physical_board_qualified=False,
        gameplay_integrated=False,uzenet_implemented=False,current_build_binding_sha256=h(current_path),normal_uze_sha256=current['uze_sha256'])
    write_if_changed(root/'mux-complete-summary.json',json.dumps(result,indent=2)+'\n')
    print('PASS: all 24 native shared/streaming plans and 46 continuous fields; incremental rendering/gameplay remain open')


if __name__=='__main__':main()
