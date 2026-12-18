#!/usr/bin/env python3
"""Bind raw-row beam, native instruction profiles, partial link and normal build.

Two prepared packets repeat with continuous kernel/visible-line mixer output.
Full streaming, source sound control, UART, physical geometry and gameplay are open.
"""
from hashlib import sha256
import json
from pathlib import Path
import subprocess
import tempfile
from rom import ROOT,write_if_changed
from repeat_frame_format import BASE,STRIDE,expand as expand_field,rows as repeat_rows


def h(p):return sha256(Path(p).read_bytes()).hexdigest()


def main():
    directory=ROOT/'data/tests';reports={}
    for name in ('packed-field-video/report.json','packed-profile/report.json','packed-cadence/report.json',
                 'packet-receiver/report.json','sparse-view/report.json','sparse-repeat/report.json','packed-resident-budget/report.json',
                 'sparse-repeat-frame/report.json','repeat-receiver/report.json'):
        r=json.loads((directory/name).read_text());assert r['passed']
        assert all(h(ROOT/p)==v for p,v in r['sources'].items()),('Stale sources',name)
        assert all(h(p)==v for p,v in r.get('dependencies',{}).items()),('Stale dependencies',name)
        reports[name]=r
    video,profile,cadence,receiver,view,repeat,budget,repeat_frame,repeat_receiver=reports.values()
    assert video['metadata_cache_bytes']==96
    assert receiver['valid_cases']==372 and receiver['invalid_cases']==32 and receiver['timed_calls']==2264
    assert receiver['native_rows']==5520 and len(receiver['native_fields'])==23
    assert not receiver['length_cache_required'] and receiver['invalid_mask_header_only'] and receiver['external_memory_unchanged']
    assert receiver['source_ram_bytes_preserved']==2048 and receiver['lut_bytes_preserved']==1025
    assert view['valid_calls']==46 and view['error_calls']==254 and view['view_bytes']==96 and view['phase_scratch_bytes']==246
    assert view['scratch_aliases_raw_rows'] and view['error_destinations_atomic'] and view['source_lut_and_external_fields_unchanged']
    assert video['source_native_fields']==23 and video['palette_cases']==136
    assert video['uses_raw_packets'] and video['row_packet_capacity']==128
    assert video['prefix_colors']==8 and video['cached_tail_colors']==0
    assert len(video['results'])==74 and video['beam_pixels']==2877440
    assert sum(r['unsupported_emphasis'] for r in video['results'])==1
    assert sum(r.get('rows_checked_per_field')==240 for r in video['results'])==23
    assert sum(r.get('rows_checked_per_field')==2 for r in video['results'])==50
    assert video['cache_and_source_preserved'] and video['external_fields_unchanged'] and video['live_ppu_palette_deliberately_stale']
    assert profile['cases']==41 and profile['source_and_lut_preserved']
    assert profile['visible_line_mixer_compared'] and profile['mixer_state_bytes']==24
    assert profile['receive_registers_preserved'] and profile['receive_pointer_preserved']
    assert profile['fixture_uze_sha256']==video['fixture_uze_sha256']
    assert cadence['fixture_uze_sha256']==video['fixture_uze_sha256']
    assert cadence['kernel_phase_cases']==192 and len(cadence['phases'])==192
    assert all(sum(r['phase']==phase for r in cadence['phases'])==64 for phase in (1,2,4))
    assert cadence['complete_fields']==8 and cadence['samples_checked']==2096
    assert [r['rendering_enabled'] for r in cadence['fields']]==[True,True,False,False]
    assert cadence['full_frame_mixer_cadence_qualified'] and cadence['kernel_registers_preserved']
    assert cadence['source_lut_and_external_field_preserved']
    for row in cadence['fields']:
        assert row['fields']==2 and row['samples']==524 and row['sample_interval']==1820 and row['field_clocks']==476840
        assert row['low_widths']==[68,142,774]
        assert h(directory/'packed-cadence'/f"capture-{row['case']}.json")==row['capture_sha256']
    assert {int(r['mask'],16) for r in profile['results']}=={0,3,0xc0000000,0x55555555,0xaaaaaaaa,0xffff,0xffff0000,0xff00ff00,0x00ffff00,*[1<<n for n in range(32)]}
    for row in profile['results']:
        e=row['entries'];assert [e[n]['cycles'] for n in ('spy_packed_hsync','spy_packed_prefix','spy_packed_draw_line')]==[159,51,1506]
        assert e['spy_packed_hsync']['sync_edges']==[dict(clock=2,high=0),dict(clock=144,high=1)]
        assert e['spy_packed_hsync']['pwm_writes']==[dict(clock=16,value=bytes.fromhex(row['mixer_seed'])[23])]
        assert all(v['idle_cycles']+v['other_cycles']==v['cycles'] for v in e.values())
    assert budget['sram_sections_disjoint'] and budget['raster_workspace_bytes']==278
    assert budget['shared_producer_bytes']==278 and budget['metadata_cache_bytes']==96
    assert budget['temporary_schedule_bytes']==246 and budget['temporary_schedule_aliases_raw_rows']
    assert budget['reused_mixer_bytes']==24 and budget['visible_line_mixer_integrated'] and budget['kernel_mixer_integrated']
    intervals=sorted(budget['sram_sections'].values())
    assert all(0x100<=s<e<=0x1100 for s,e in intervals)
    assert all(l[1]<=r[0] for l,r in zip(intervals,intervals[1:]))
    allocated=sum(e-s for s,e in intervals)+sum(budget['excluded_caller_buffers'].values())
    assert allocated==budget['diagnostic_and_caller_sram_bytes']
    assert h(directory/'sparse-resident-budget/report.json')==budget['baseline_report_sha256']
    assert repeat['cases']==6555 and repeat['valid_calls']==6268 and repeat['invalid_calls']==287
    assert len(repeat['fields'])==23 and sum(v['rows'] for v in repeat['fields'])==5520
    assert all(v['repeat_payload']<=v['old_payload'] for v in repeat['fields'])
    assert repeat['legacy_fallback_lossless'] and repeat['max_packet_bytes']==100 and repeat['source_ram_bytes_preserved']==2048
    assert repeat_frame['frames']==23 and repeat_frame['native_calls']==46 and repeat_frame['rows']==5520
    assert repeat_frame['format_version']==2 and repeat_frame['frame_bytes_reserved']==STRIDE
    assert repeat_frame['two_buffers_end']==BASE+2*STRIDE and repeat_frame['remaining_spi_bytes_after_buffers']==192
    assert repeat_frame['line_workspace_bytes']==278 and repeat_frame['lossless_original_field_reconstruction']
    assert repeat_frame['first_frame_invalidated_before_composition'] and repeat_frame['first_frame_complete_before_magic_publication']
    assert repeat_frame['snapshot_replay_verified'] and repeat_frame['other_buffer_and_source_unchanged']
    assert repeat_receiver['valid_cases']==44 and repeat_receiver['invalid_cases']==212 and repeat_receiver['timed_calls']==476
    assert len(repeat_receiver['native_fields'])==23 and repeat_receiver['native_rows']==5520
    assert repeat_receiver['invalid_prefix_destination_unchanged'] and repeat_receiver['external_memory_unchanged']
    assert not repeat_receiver['packet_contents_validated'] and not repeat_receiver['repeat_decoding_implemented']
    for row in repeat_receiver['results']:
        if row.get('invalid'):
            n=row['prefix'];assert row['cycles']==(28 if n<14 else 30 if n>100 else 32)
        else:assert row['cycles']==18*row['packet_bytes']+29
    assert budget['repeat_field_publisher_included'] and budget['repeat_packet_transport_included']
    protection=budget['relaxation'];assert protection['timed_objects_not_relaxed'] and not protection['relaxed_gameplay_execution_qualified']
    for row in protection['objects']:
        assert h(row['source'])==row['source_sha256'] and h(row['object'])==row['object_sha256']
        data=Path(row['object']).read_bytes();flags=int.from_bytes(data[36:40],'little')
        assert flags==row['elf_flags'] and bool(flags&0x80)!=row['relaxation_disabled']
    crt=Path(protection['crt_source']).read_bytes();fixed=Path(protection['crt_fixed']).read_bytes()
    assert h(protection['crt_source'])==protection['crt_original_sha256'] and h(protection['crt_fixed'])==protection['crt_fixed_sha256']
    assert crt[:36]==fixed[:36] and crt[40:]==fixed[40:] and int.from_bytes(fixed[36:40],'little')==int.from_bytes(crt[36:40],'little')&~0x80
    # The new encoder uses only relative branches and caller-owned RAM. Its
    # exact tested instruction bytes must survive the resident link intact.
    object_path=next(r['object'] for r in protection['objects'] if Path(r['source']).name=='sparse_repeat.S')
    sizes=subprocess.check_output(['avr-size','-A',object_path],text=True).splitlines()
    encoder_bytes=next(int(p[1]) for line in sizes if len(p:=line.split())==3 and p[0]=='.text.spy_sparse_repeat')
    native_encoder=[]
    for name in ('sparse-repeat','packed-resident-budget'):
        elf=directory/name/(name+'.elf')
        symbols={p[2]:int(p[0],16) for line in subprocess.check_output(['avr-nm','-n',str(elf)],text=True).splitlines() if len(p:=line.split())==3}
        with tempfile.TemporaryDirectory(prefix='spy-encoder-') as temporary:
            binary=Path(temporary)/'program.bin';subprocess.run(['avr-objcopy','-O','binary','-j','.text',str(elf),str(binary)],check=True)
            start=symbols['spy_sparse_repeat'];native_encoder.append(binary.read_bytes()[start:start+encoder_bytes])
    assert len(native_encoder[0])==encoder_bytes and native_encoder[0]==native_encoder[1]
    packet_object=next(r['object'] for r in protection['objects'] if Path(r['source']).name=='repeat_packet.S')
    packet_sizes=subprocess.check_output(['avr-size','-A',packet_object],text=True).splitlines()
    packet_bytes=next(int(p[1]) for line in packet_sizes if len(p:=line.split())==3 and p[0]=='.text.spy_repeat_packet_read')
    native_reader=[]
    for name in ('repeat-receiver','packed-resident-budget'):
        elf=directory/name/(name+'.elf')
        symbols={p[2]:int(p[0],16) for line in subprocess.check_output(['avr-nm','-n',str(elf)],text=True).splitlines() if len(p:=line.split())==3}
        with tempfile.TemporaryDirectory(prefix='spy-repeat-reader-') as temporary:
            binary=Path(temporary)/'program.bin';subprocess.run(['avr-objcopy','-O','binary','-j','.text',str(elf),str(binary)],check=True)
            start=symbols['spy_repeat_packet_read'];native_reader.append(binary.read_bytes()[start:start+packet_bytes])
    assert len(native_reader[0])==packet_bytes and native_reader[0]==native_reader[1]
    cartridges={};elf_evidence={}
    for name,r in (('packed-field-video',video),('packed-profile',profile),('packed-cadence',cadence),
                   ('packet-receiver',receiver),('sparse-view',view),('sparse-repeat',repeat),('packed-resident-budget',budget),
                   ('sparse-repeat-frame',repeat_frame),('repeat-receiver',repeat_receiver)):
        elf=directory/name/(name+'.elf')
        if h(elf)!=r['fixture_elf_sha256']:
            # The pixel and helper suites share a fixture build path. Helper
            # suites retain exact ELF snapshots; assembler debug paths can
            # change on rebuild even though the cartridge is identical.
            # Resolve only an exact hash match, never a merely similar image.
            snapshots=[directory/n/(n+'.elf') for n in ('packed-profile','packed-cadence','sparse-view')]
            matches=[p for p in snapshots if p.exists() and h(p)==r['fixture_elf_sha256']]
            assert matches,('Missing exact tested ELF',name,r['fixture_elf_sha256'])
            elf=matches[0]
        assert h(elf)==r['fixture_elf_sha256'];elf_evidence[name]=str(elf.relative_to(ROOT))
        with tempfile.TemporaryDirectory(prefix='spy-packed-') as temporary:
            binary=Path(temporary)/'program.bin';subprocess.run(['avr-objcopy','-O','binary',str(elf),str(binary)],check=True)
            program=binary.read_bytes()
        raw=elf.with_suffix('.uze').read_bytes()
        assert raw[512:512+len(program)]==program and raw[0xf200:]==(ROOT/'data/SpyVsSpy.dat').read_bytes()
        assert raw[512+len(program):0xf200]==b'\xff'*(0xf200-512-len(program))
        cartridges[name]=h(elf.with_suffix('.uze'))
    assert cartridges['packed-field-video']==video['fixture_uze_sha256']
    for row in video['results']:assert h(directory/'packed-field-video'/row['name']/'fixture.uze')==video['fixture_uze_sha256']
    assert h(directory/'packed-profile/run/fixture.uze')==profile['fixture_uze_sha256']
    assert h(directory/'packed-cadence/run/fixture.uze')==cadence['fixture_uze_sha256']
    assert h(directory/'packet-receiver/run/fixture.uze')==receiver['fixture_uze_sha256']
    assert h(directory/'sparse-view/run/fixture.uze')==view['fixture_uze_sha256']
    assert h(directory/'sparse-repeat/run/fixture.uze')==repeat['fixture_uze_sha256']
    assert h(directory/'sparse-repeat-frame/emulator/fixture.uze')==repeat_frame['fixture_uze_sha256']
    assert h(directory/'repeat-receiver/run/fixture.uze')==repeat_receiver['fixture_uze_sha256']
    parent_path=directory/'sparse-summary.json';parent=json.loads(parent_path.read_text());assert parent['passed']
    for row in video['results']:
        if not row['source'].startswith('data/tests/packed-field-video/inputs/'):
            assert parent['native_field_archives'][row['source']]==h(ROOT/row['source'])
    native_repeats={}
    for row in repeat_frame['results']:
        path=ROOT/row['native_field_archive'];field=path.read_bytes();assert h(path)==row['frame_sha256']
        original=directory/'sparse-frame/fields'/(row['name']+'.bin')
        assert h(original)==row['legacy_frame_sha256']==parent['native_field_archives'][str(original.relative_to(ROOT))]
        assert expand_field(field)==original.read_bytes()
        assert len(field)==row['frame_bytes'] and len(field)-606==row['payload_bytes']
        assert row['payload_bytes']<=row['legacy_payload_bytes']+240
        assert row['compressed_rows']==sum(packet[:4]==b'\xff'*4 for packet,pal in repeat_rows(field,2))
        native_repeats[row['native_field_archive']]=h(path)
    assert native_repeats=={row['source']:h(ROOT/row['source']) for row in repeat_receiver['native_fields']}
    for row in repeat_receiver['native_fields']:
        field=(ROOT/row['source']).read_bytes();assert sha256(field[606:]).hexdigest()==row['packet_stream_sha256']
        assert row['rows']==240 and row['bytes']==len(field)-606
    current_path=directory/'stream-runtime/current-binding.json';current=json.loads(current_path.read_text())
    assert current['passed'] and parent['current_build_binding_sha256']==h(current_path)
    assert h(ROOT/'default/SpyVsSpy.uze')==current['uze_sha256'] and h(ROOT/'default/SpyVsSpy.elf')==current['current_elf_sha256']
    inline_path=directory/'inline-audio-summary.json';inline=json.loads(inline_path.read_text());assert inline['passed']
    assert inline['reused_mixer_cases']==82688 and inline['current_build_binding_sha256']==h(current_path)
    oracle=json.loads((directory/'apu-inline/report.json').read_text())
    assert inline['reports']['apu-inline/report.json']==h(directory/'apu-inline/report.json')
    assert all(h(ROOT/p)==v for p,v in oracle['sources'].items())
    result=dict(passed=True,scope=__doc__,input_cases=74,beam_pixels=2877440,profile_cases=41,
        hsync_cycles=159,prefix_cycles=51,draw_cycles=1506,source_ram_bytes=2048,lut_bytes=1025,
        raster_workspace_bytes=278,metadata_cache_bytes=96,phase_validation_scratch_bytes=246,
        pixel_color_registers=8,free_receive_registers=8,receive_pointer_preserved=True,
        repeat_encoder_cases=6555,repeat_native_rows=5520,repeat_live_raster_implemented=False,
        repeat_field_native_calls=46,repeat_field_rows=5520,repeat_field_format_version=2,
        repeat_field_spi_end=BASE+2*STRIDE,repeat_field_spi_free_bytes=192,native_repeat_field_archives=native_repeats,
        repeat_receiver_timed_calls=476,repeat_receiver_native_rows=5520,tested_repeat_receiver_matches_resident_bytes=True,
        repeat_packet_contents_validated=False,repeat_packet_decoding_implemented=False,
        tested_repeat_encoder_matches_resident_bytes=True,timed_resident_objects_not_relaxed=True,relaxed_gameplay_execution_qualified=False,
        packet_cases=372,malformed_packets=32,timed_packet_calls=2264,native_packet_stream_rows=5520,
        compact_view_valid_calls=46,compact_view_error_calls=254,partial_program_bytes=budget['fixture_program_bytes'],
        counted_sram_bytes=allocated,remaining_before_final_services_and_stack=4096-allocated,
        reports={p:h(directory/p) for p in reports},cartridge_sha256=cartridges,exact_elf_evidence=elf_evidence,
        native_field_summary_sha256=h(parent_path),current_build_binding_sha256=h(current_path),normal_uze_sha256=current['uze_sha256'],
        qualification_makefile_sha256=h(ROOT/'default/Makefile.packed'),tool_sha256=h(Path(__file__)),
        reused_mixer_summary_sha256=h(inline_path),visible_line_mixer_integrated=True,reused_mixer_bytes=24,
        kernel_mixer_phase_cases=192,complete_fields_checked=8,continuous_samples_checked=2096,
        kernel_field_clocks=476840,kernel_sample_interval=1820,rendering_disabled_fields_checked=4,
        full_field_streaming_implemented=False,source_cadence_qualified=False,production_deadline_qualified=False,
        physical_nes_geometry_qualified=False,full_frame_audio_cadence_qualified=True,source_sound_frontend_integrated=False,
        uart_integrated=False,gameplay_integrated=False,full_game_sram_allocation_qualified=False)
    write_if_changed(directory/'packed-summary.json',json.dumps(result,indent=2)+'\n')
    print('PASS: raw-row pixels, instruction costs/sync edges, partial resident allocation and current normal build')


if __name__=='__main__':main()
