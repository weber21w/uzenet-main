#!/usr/bin/env python3
"""Bind current NMI semantics/error tests, partial sizing and normal-build checks."""
from hashlib import sha256
import json
from pathlib import Path
from rom import ROOT,Rom,source_rom,write_if_changed


def digest(path):return sha256(Path(path).read_bytes()).hexdigest()


def main():
    reports={}
    for rel in ('nmi/report.json','nmi/fault-report.json','resident-nmi-budget/report.json'):
        path=ROOT/'data/tests'/rel;report=json.loads(path.read_text());assert report['passed']
        assert all(digest(ROOT/p)==v for p,v in report['sources'].items()),('Stale sources',rel)
        reports[rel]=report
    nmi=reports['nmi/report.json'];fault=reports['nmi/fault-report.json'];budget=reports['resident-nmi-budget/report.json']
    elf=ROOT/'data/tests/nmi/nmi.elf';reference=elf.with_name('reference-live')
    assert digest(elf)==nmi['fixture_elf_sha256']==fault['fixture_elf_sha256']
    assert digest(reference)==nmi['reference_executable_sha256']==fault['reference_executable_sha256']
    assert digest(ROOT/'data/tests/resident-nmi-budget/resident-nmi-budget.elf')==budget['elf_sha256']
    assert nmi['rom_sha256']==budget['rom_sha256']==Rom.read(source_rom()).digest
    assert nmi['captured_inputs']==1192 and nmi['interrupt_sreg_values_tested']==list(range(256))
    assert nmi['dma_stall_clocks']==[513,514] and nmi['device_apis']['oam_dma_offsets']==256
    assert nmi['device_apis']['cases']==380 and fault['fault_boundaries']==9 and fault['native_error_calls']==18
    sequences={row['name'].split('/')[0] for row in nmi['results']}
    assert {'music-0','music-1',*(f'effect-{i}' for i in range(15))}<=sequences
    current=ROOT/'data/tests/stream-runtime/current-binding.json';binding=json.loads(current.read_text())
    assert binding['passed'] and digest(ROOT/'default/SpyVsSpy.uze')==binding['uze_sha256']
    assert digest(ROOT/'default/SpyVsSpy.elf')==binding['current_elf_sha256']
    smoke=ROOT/'data/tests/stream-runtime/title-report.json';smoke_report=json.loads(smoke.read_text())
    assert digest(smoke)==binding['smoke_report_sha256'] and smoke_report['passed']
    assert all(digest(ROOT/p)==v for p,v in smoke_report['sources'].items())
    report=dict(passed=True,rom_sha256=nmi['rom_sha256'],original_full_nmi_calls=nmi['calls'],native_nmi_calls=nmi['native_calls'],
        replayed_calls=nmi['snapshot_replays'],ordered_device_events=nmi['device_events'],
        captured_ppu_inputs=nmi['captured_inputs'],independent_whole_nmi_captures=nmi['independent_whole_nmi_captures'],
        complete_music_sequences=2,complete_effect_sequences=15,
        interrupt_sreg_values=256,interrupt_all_32_registers_preserved=True,
        device_api_cases=nmi['device_apis']['cases'],device_api_replays=nmi['device_apis']['snapshot_replays'],
        oam_dma_offsets=256,device_context_bytes=60,raw_oam_bytes=256,
        nmi_error_boundaries=9,native_error_calls=18,
        partial_gameplay_nmi_program_bytes=budget['fixture_program_bytes'],remaining_before_missing_code=budget['remaining_before_missing_code'],
        partial_fixture_bss_bytes=budget['fixture_bss_bytes'],caller_owned_source_ram_excluded_from_bss=2048,
        caller_owned_output_state_excluded_from_bss=budget.get('caller_owned_output_state_bytes_excluded_from_bss',0),
        caller_owned_envelope_state_excluded_from_bss=budget.get('caller_owned_three_envelope_bytes_excluded_from_bss',0),
        sreg_probe_debugger_data_address=0x5f,
        reports={p:digest(ROOT/'data/tests'/p) for p in reports},
        executables={'nmi/nmi.elf':digest(elf),'nmi/reference-live':digest(reference),
            'resident-nmi-budget/resident-nmi-budget.elf':budget['elf_sha256']},
        current_build_binding_sha256=digest(current),uze_sha256=binding['uze_sha256'],
        tool_sha256=digest(Path(__file__)),
        production_backend_selected=False,production_source_clock_integrated=False,
        production_raster_integrated=False,production_mainloop_integrated=False,
        waveform_output_implemented=False,uzenet_rollback_implemented=False,
        scope='Explicit full-NMI call semantics, live-source DMA/video, computed native APU counters, snapshot replay, ABI/errors and partial link sizing. Host-provided source timestamps; not final game/phase/raster/audio/network integration.')
    write_if_changed(ROOT/'data/tests/nmi-summary.json',json.dumps(report,indent=2)+'\n')
    print(f"PASS: bound {nmi['calls']} original full NMIs, {nmi['native_calls']} native calls, 380 device API cases, 18 error calls")


if __name__=='__main__':main()
