#!/usr/bin/env python3
"""Bind reuse/envelope evidence and original-register requirements for audio integration."""
from hashlib import sha256
import json
from pathlib import Path
from rom import ROOT,write_if_changed


def h(path):return sha256(Path(path).read_bytes()).hexdigest()


def main():
    tests={}
    for rel,elfname in (('apu-inline/report.json','apu-inline/apu-inline.elf'),
                        ('apu-envelope/report.json','apu-envelope/apu-envelope.elf'),
                        ('resident-nmi-budget/report.json','resident-nmi-budget/resident-nmi-budget.elf')):
        path=ROOT/'data/tests'/rel;value=json.loads(path.read_text());assert value['passed']
        assert all(h(ROOT/p)==v for p,v in value['sources'].items()),('Stale sources',rel)
        assert h(ROOT/'data/tests'/elfname)==value.get('fixture_elf_sha256',value.get('elf_sha256'))
        tests[rel]=value
    mix=tests['apu-inline/report.json'];env=tests['apu-envelope/report.json'];budget=tests['resident-nmi-budget/report.json']
    assert mix['cases']==82688 and mix['snapshot_replay_batches']==2584
    assert mix['measured_function_cycles']==dict(spy_inline_reset=141,spy_inline_sample=130,update_sound=217,spy_inline_output=136)
    assert env['cases']==283140 and env['envelope_state_bytes']==3
    assert h(ROOT/'data/tests/apu-envelope/reference')==env['reference_executable_sha256']
    corpus=ROOT/'data/analysis/audio-register-corpus.json';observed=json.loads(corpus.read_text())
    assert all(h(ROOT/p)==v for p,v in observed['sources'].items())
    assert observed['calls']=={'full-nmi':3914,'audio-and-direct':2337}
    nmi=ROOT/'data/tests/nmi-summary.json';nmi_report=json.loads(nmi.read_text());assert nmi_report['passed']
    current=ROOT/'data/tests/stream-runtime/current-binding.json';current_report=json.loads(current.read_text())
    assert current_report['passed'] and current_report['uze_sha256']==h(ROOT/'default/SpyVsSpy.uze')
    assert current_report['current_elf_sha256']==h(ROOT/'default/SpyVsSpy.elf')
    report=dict(passed=True,scope='Native reuse of the four-voice output stage and primary-verified envelope transitions; source clock, complete control frontend, active raster and audible gameplay are not integrated.',
        reused_mixer_cases=mix['cases'],native_mixer_samples_including_replay=mix['native_samples'],
        original_mixer_samples_including_replay=mix['upstream_samples'],mixer_replay_batches=mix['snapshot_replay_batches'],
        output_stage_bytes=24,envelope_bytes_per_voice=3,three_envelope_bytes=9,
        envelope_cases=env['cases'],native_envelope_operations=env['native_operations_including_replay'],envelope_replay_batches=env['snapshot_replay_batches'],
        sample_cycles=130,pwm_and_sample_cycles=136,original_hsync_reference_cycles=217,
        observed_source_apu_writes=observed['writes'],observed_envelope_controls=observed['envelope_mode_control_values'],
        observed_sweep_controls=observed['enabled_sweep_control_values'],observed_fast_noise_periods=observed['noise_periods_faster_than_15734_hz'],
        partial_gameplay_nmi_output_program_bytes=budget['fixture_program_bytes'],remaining_before_missing_code=budget['remaining_before_missing_code'],
        reports={p:h(ROOT/'data/tests'/p) for p in tests},audio_register_corpus_sha256=h(corpus),nmi_summary_sha256=h(nmi),
        current_build_binding_sha256=h(current),uze_sha256=current_report['uze_sha256'],tool_sha256=h(Path(__file__)),
        production_output_selected=False,production_source_clock_integrated=False,production_gameplay_integrated=False,
        waveform_fidelity_qualified=False,full_game_rollback_implemented=False)
    write_if_changed(ROOT/'data/tests/inline-audio-summary.json',json.dumps(report,indent=2)+'\n')
    print('PASS: inline output reuse, envelope transitions, source register corpus and current build bindings')


if __name__=='__main__':main()
