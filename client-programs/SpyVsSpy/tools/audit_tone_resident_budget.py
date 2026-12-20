#!/usr/bin/env python3
"""Link full-resident gameplay, NMI and the 73-byte clocked tone bus for partial sizing.

Uses test source-time/work observers, without a raster or scheduled output.
The resulting fixture is not a deployable game or a final flash/SRAM fit proof.
"""
import argparse
from hashlib import sha256
import json
from pathlib import Path
import subprocess
from check_audio import SOURCES as AUDIO
from check_mainloop import SOURCES as GAME
from check_fat import build
from check_resident_budget import ROOTS
from resident_fixture import prepare
from rom import ROOT,Rom,source_rom,write_if_changed


def main(args):
    directory=ROOT/'data/tests/tone-resident-budget';generated=prepare(directory)
    base=directory/'nmi_base_fixture.S'
    write_if_changed(base,(ROOT/'tests/mainloop_fixture.S').read_text())
    fixture=directory/'fixture.S'
    text=(ROOT/'tests/nmi_fixture.S').read_text().replace(
        '"../data/tests/nmi/nmi_base_fixture.S"','"'+str(base)+'"')
    text='#include "'+str(ROOT/'src/apu_tone_bus.h')+'"\n'+text
    text=text.replace('spy_device_context: .skip SPY_DEVICE_BYTES','spy_device_context: .skip SPY_DEVICE_APU+SPY_TONE_BUS_BYTES')
    write_if_changed(fixture,text)
    sources=tuple(dict.fromkeys(('src/nmi.S','src/source_devices.S','src/apu_tone_bus.S','src/apu_tone_controls.S','src/apu_model.S','src/apu_inline.S','src/apu_wave.S','src/apu_envelope.S','src/apu_sweep.S','src/apu_triangle.S','src/resident_ppu.S',
        *('src/resident_state.S' if p=='src/source_data.S' else 'src/resident_oam.S' if p=='src/oam_publish.S' else p
          for p in (*GAME,*AUDIO) if not p.startswith('tests/') and p!='src/state_cache.S'),str(fixture.relative_to(ROOT)))))
    roots=(*(s for s in ROOTS if not s.startswith('spy_apu_bus_')),
        'spy_tone_bus_reset','spy_tone_bus_sync','spy_tone_bus_read','spy_tone_bus_write',
        'spy_tone_bus_controls',
        'spy_wave_reset','spy_wave_timer','spy_wave_pulse','spy_wave_pulse_refresh','spy_wave_triangle','spy_wave_noise',
        'spy_sweep_reset','spy_sweep_control','spy_sweep_timer_low','spy_sweep_timer_high','spy_sweep_tick','spy_sweep_probe',
        'spy_triangle_reset','spy_triangle_restart','spy_triangle_tick','spy_triangle_gate','spy_nmi_apply_8066','spy_nmi_interrupt_8066','spy_nmi_dma_92fe','spy_device_reset',
        'spy_gameplay_begin_9a43','spy_gameplay_iteration_9a52','spy_inline_reset','spy_inline_sample','spy_inline_output',
        'spy_envelope_reset','spy_envelope_restart','spy_envelope_tick','spy_envelope_volume','test_nmi_call','test_device_call')
    flags=('-DSPY_BANKED_STATE=0','-DSPY_WRAP_GFX=1','-include','../src/resident_state_abi.h','-I',str(ROOT/'tests'),
        *(f'-Dspy_apu_bus_{name}=spy_tone_bus_{name}' for name in ('reset','sync','read','write')),
        '-Wl,-Tdata=0x800900,--wrap=spy_gfx_service_8f37,--wrap=SpiRamReadU8',
        '-Wl,'+','.join('--undefined='+s for s in roots))
    kernel_source=str(Path(args.kernel).resolve()/'spiram.s')
    elf,symbols=build(args,'tone-resident-budget',(*sources,kernel_source),flags)
    assert set(roots)<=set(symbols)
    assert not any(s.startswith('spy_apu_bus_') for s in symbols)
    assert symbols['spy_nmi_status']-symbols['spy_device_context']==81
    raw=subprocess.check_output([args.avr_prefix+'size','-A',str(elf)],text=True)
    sections={p[0]:int(p[1]) for line in raw.splitlines() if len(p:=line.split())==3 and p[0].startswith('.')}
    program=sections.get('.text',0)+sections.get('.data',0);assert program<=61440
    paths=(*sources,*generated[:2],str(base.relative_to(ROOT)),'tools/audit_tone_resident_budget.py','tools/resident_fixture.py',
        'tests/nmi_fixture.S','tests/mainloop_fixture.S','tests/menu_call_fixture.S','tests/ending_io_fixture.S',
        *(str(p.relative_to(ROOT)) for p in sorted((ROOT/'src').glob('*.h'))),'data/storage.inc','data/nmi-outline.bin')
    report=dict(passed=True,scope=__doc__,rom_sha256=Rom.read(source_rom()).digest,roots=roots,
        sources={p:sha256((ROOT/p).read_bytes()).hexdigest() for p in paths},
        kernel_spiram_sha256=sha256(Path(kernel_source).read_bytes()).hexdigest(),
        elf_sha256=sha256(elf.read_bytes()).hexdigest(),fixture_program_bytes=program,
        app_limit_bytes=61440,remaining_before_missing_code=61440-program,fixture_bss_bytes=sections.get('.bss',0),
        caller_owned_source_ram_bytes_excluded_from_bss=2048,caller_owned_output_state_bytes_excluded_from_bss=24,
        caller_owned_three_envelope_bytes_excluded_from_bss=0,
        caller_owned_control_export_bytes_excluded_from_bss=14,
        caller_owned_source_clock_wave_state_bytes_excluded_from_bss=25,
        device_counter_control_state_bytes_in_fixture_bss=81,apu_counter_control_state_bytes=73,source_sram_base=0x100,
        compile_sources=sources,extra_flags=flags,test_only_source_time_and_work_binding=True,
        production_mainloop_integrated=False,production_raster_integrated=False,output_stage_and_envelope_roots_linked=True,source_frame_clock_controls_bound=True,
        source_clock_waveform_roots_linked=True,source_clock_waveform_control_binding_implemented=False,
        missing_scope=['production source work/time provider and NMI placement','compatible raster and incremental rendering',
            'complete waveform control/frontend, scheduled and confirmation-gated audio','Uzenet and full-game rollback','complete hardware SRAM/stack/timing accounting'])
    write_if_changed(directory/'report.json',json.dumps(report,indent=2)+'\n')
    print(f'PASS: partial full-resident gameplay/NMI/tone audit {program}/61440 bytes; {61440-program} before missing code; fixture BSS {sections.get(".bss",0)} excludes 2048 source bytes')


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--kernel',required=True);p.add_argument('--packrom',required=True);p.add_argument('--avr-prefix',default='avr-');main(p.parse_args())
