#!/usr/bin/env python3
"""Bind verified clocked audio controls, full NMI semantics and partial sizing.

Host-provided source CPU timestamps clock the native controls. Waveform
sampling, native work accounting, active raster and gameplay are unintegrated.
"""
from hashlib import sha256
import json
from pathlib import Path
from rom import ROOT,Rom,source_rom,write_if_changed


def h(path):return sha256(Path(path).read_bytes()).hexdigest()


def main():
    reports={}
    for name in ('apu-control/report.json','apu-tone-bus/report.json','tone-controls/report.json','apu-wave/report.json','apu-wave/benchmark.json','apu-wave/optimization.json',
                 'tone-nmi/report.json','tone-nmi/fault-report.json','tone-resident-budget/report.json'):
        report=json.loads((ROOT/'data/tests'/name).read_text());assert report['passed']
        assert all(h(ROOT/p)==v for p,v in report['sources'].items()),('Stale sources',name)
        reports[name]=report
    executables={}
    for name,reference in (('apu-control','reference'),('apu-tone-bus','reference-live'),
                           ('tone-controls','reference-live'),('tone-nmi','reference-live'),('apu-wave','reference-waves'),('tone-resident-budget',None)):
        report=reports[name+'/report.json'];elf=ROOT/'data/tests'/name/(name+'.elf')
        assert h(elf)==report.get('fixture_elf_sha256',report.get('elf_sha256')),('Stale ELF',name)
        executables[name+'/'+name+'.elf']=h(elf)
        if reference:
            path=elf.with_name(reference);assert h(path)==report['reference_executable_sha256']
            executables[name+'/'+reference]=h(path)
        if 'record_archive_sha256' in report:
            assert h(elf.with_name('records.bin'))==report['record_archive_sha256']
    unit=reports['apu-control/report.json'];bus=reports['apu-tone-bus/report.json'];controls=reports['tone-controls/report.json']
    nmi=reports['tone-nmi/report.json'];fault=reports['tone-nmi/fault-report.json'];budget=reports['tone-resident-budget/report.json']
    wave=reports['apu-wave/report.json'];wave_benchmark=reports['apu-wave/benchmark.json']
    assert unit['cases']==561674 and unit['snapshot_replay_batches']==4389
    assert bus['operations']==controls['operations']==13896
    assert bus['snapshot_replay_batches']==controls['snapshot_replay_batches']==436
    assert bus['state_bytes']==controls['tone_state_bytes']==nmi['apu_counter_and_control_state_bytes']==73
    assert controls['control_output_bytes']==14 and controls['control_query_read_only']
    assert wave['cases']==216138 and wave['snapshot_replay_batches']==1689 and wave['aggregate_wave_state_bytes']==25
    assert wave['triangle_phase_and_dac_hold_verified'] and not wave['noise_rate_clamped']
    assert wave_benchmark['selected_calls']==90
    assert nmi['calls']==3914 and nmi['native_calls']==7828 and nmi['device_events']==43617
    assert nmi['interrupt_sreg_values_tested']==list(range(256))
    assert nmi['state_bytes']==fault['device_state_bytes']==budget['device_counter_control_state_bytes_in_fixture_bss']==81
    assert fault['fault_boundaries']==26 and fault['native_error_calls']==52 and fault['active_original_music']
    assert fault['fixture_elf_sha256']==nmi['fixture_elf_sha256'] and fault['reference_executable_sha256']==nmi['reference_executable_sha256']
    sequences={r['name'].split('/')[0] for r in nmi['results']}
    assert {'music-0','music-1',*(f'effect-{i}' for i in range(15))}<=sequences
    baseline_path=ROOT/'data/tests/nmi/report.json';baseline=json.loads(baseline_path.read_text())
    assert baseline['passed'] and h(baseline_path)==nmi['baseline_report_sha256']
    assert baseline['bus_timestamp_feed_sha256']==nmi['bus_timestamp_feed_sha256'] and nmi['baseline_request_stream_preserved']
    assert nmi['rom_sha256']==budget['rom_sha256']==Rom.read(source_rom()).digest
    current_path=ROOT/'data/tests/stream-runtime/current-binding.json';current=json.loads(current_path.read_text())
    smoke_path=current_path.with_name('title-report.json');smoke=json.loads(smoke_path.read_text())
    assert current['passed'] and smoke['passed'] and h(smoke_path)==current['smoke_report_sha256']
    assert all(h(ROOT/p)==v for p,v in smoke['sources'].items())
    assert h(ROOT/'default/SpyVsSpy.uze')==current['uze_sha256']
    assert h(ROOT/'default/SpyVsSpy.elf')==current['current_elf_sha256']==smoke['elf_sha256']
    inline_path=ROOT/'data/tests/inline-audio-summary.json';inline=json.loads(inline_path.read_text())
    assert inline['passed'] and inline['current_build_binding_sha256']==h(current_path)
    for p,digest in inline['reports'].items():assert h(ROOT/'data/tests'/p)==digest
    report=dict(passed=True,scope=__doc__,rom_sha256=nmi['rom_sha256'],
        sweep_triangle_cases=unit['cases'],sweep_triangle_replay_batches=unit['snapshot_replay_batches'],
        combined_control_bus_operations=bus['operations'],combined_bus_replay_batches=bus['snapshot_replay_batches'],
        output_control_queries=controls['operations'],output_query_replay_batches=controls['snapshot_replay_batches'],
        waveform_endpoint_cases=wave['cases'],waveform_endpoint_replay_batches=wave['snapshot_replay_batches'],
        source_clock_wave_state_bytes=25,selected_waveform_function_measurements=wave_benchmark['selected_calls'],
        original_full_nmi_calls=nmi['calls'],native_full_nmi_calls=nmi['native_calls'],
        full_nmi_replays=nmi['snapshot_replays'],ordered_source_device_requests=nmi['device_events'],
        complete_music_sequences=2,complete_effect_sequences=15,captured_ppu_inputs=nmi['captured_ppu_inputs'],
        independent_whole_nmi_captures=0,actual_interrupt_sreg_values=256,all_32_registers_preserved=True,
        active_music_error_boundaries=fault['fault_boundaries'],native_error_calls=fault['native_error_calls'],
        tone_state_bytes=73,control_extension_bytes=21,device_state_bytes=81,read_only_output_control_bytes=14,
        partial_program_bytes=budget['fixture_program_bytes'],remaining_before_missing_code=budget['remaining_before_missing_code'],
        fixture_bss_bytes=budget['fixture_bss_bytes'],excluded_caller_owned_source_bytes=2048,
        excluded_caller_owned_output_bytes=24,excluded_caller_owned_control_export_bytes=14,
        excluded_caller_owned_source_clock_wave_bytes=25,
        measured_nmi_body_cycles=[nmi['native_body_cycles_min'],nmi['native_body_cycles_max']],
        reports={p:h(ROOT/'data/tests'/p) for p in reports},executables=executables,
        reused_inline_and_envelope_summary_sha256=h(inline_path),current_build_binding_sha256=h(current_path),
        uze_sha256=current['uze_sha256'],tool_sha256=h(Path(__file__)),
        host_timestamped_quarter_half_controls_verified=True,native_source_work_clock_implemented=False,
        scheduled_waveform_output_integrated=False,waveform_fidelity_qualified=False,
        active_raster_integrated=False,production_gameplay_integrated=False,uzenet_rollback_implemented=False)
    write_if_changed(ROOT/'data/tests/tone-audio-summary.json',json.dumps(report,indent=2)+'\n')
    print('PASS: source-clocked native controls, read-only output bridge, full NMI/errors and current build bindings')


if __name__=='__main__':main()
