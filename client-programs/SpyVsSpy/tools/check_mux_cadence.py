#!/usr/bin/env python3
"""Qualify continuous MUXR fields, inline output and interruptible cache resets.

Gold sample streams come from the pinned preceding native cadence qualification.
Every kernel mixer phase is compared directly with the native standalone output
stage. Original source sound control, gameplay and hardware remain unfinished.
"""
import argparse
from bisect import bisect_right
from collections import Counter
from hashlib import sha256
import json
from pathlib import Path
import random
from build_mux_video import build
from check_fat import write_memory
from check_mux_field import field_input
from check_repeat_rx_cadence import trace
from mainloop_oracle import WorkEmulator
from mux_format import plan
from rom import ROOT,write_if_changed


def h(path):
    return sha256(Path(path).read_bytes()).hexdigest()


def main(args):
    args.fixture_name = 'mux-cadence'
    directory,elf,syms,deps = build(args)
    a = lambda n: syms[n] & 65535
    old_path = ROOT/'data/tests/direct-cadence/report.json'
    old_hash = h(old_path)
    old = json.loads(old_path.read_text())
    assert old['passed'] and old['complete_fields'] == 8 and old['samples_checked'] == 2096
    assert all(h(ROOT/p) == v for p,v in old['sources'].items())
    assert all(h(p) == v for p,v in old['dependencies'].items())
    assert h(ROOT/'data/tests/direct-cadence/direct-cadence.elf') == old['fixture_elf_sha256']
    audit_path = ROOT/'data/tests/mux-plan/report.json'
    audit_hash = h(audit_path)
    audit = json.loads(audit_path.read_text())
    assert audit['passed']
    row, = [r for r in audit['results'] if r['name'] == 'maximum-line-capacity']
    data = field_input(row)
    assert data[54] == 1
    planned = plan((ROOT/row['source']).read_bytes(),1536)
    assert planned['admitted']
    paths = ('tools/check_mux_cadence.py','tools/check_mux_field.py','tools/build_mux_video.py',
        'tools/generate_mux_field_scanline.py','tools/generate_mux_scanline.py','tools/generate_packed_scanline.py',
        'tools/generate_repeat_scanline.py','tools/generate_sparse_scanline.py','tools/check_repeat_rx_cadence.py',
        'tools/check_fat.py','tools/mainloop_oracle.py','tools/emulator.py','tools/mux_format.py',
        'tools/direct_frame_format.py','tools/sparse_format.py','src/apu_inline.S','src/apu_inline.h')
    hashes = {p:h(ROOT/p) for p in paths}
    dependencies = {str(p):h(p) for p in deps}
    rng = random.Random(0x51554555)
    seeds = []
    for i in range(64):
        seed = bytearray(rng.randrange(256) for _ in range(24))
        seed[19] &= 127
        seed[20] = i % 2
        seed[21] = (0,1,2,255)[i % 4]
        seed[22] = (0,1,2,255)[i//4 % 4]
        seed[16] = (0,1,255)[i % 3]
        seeds.append(bytes(seed))
    if args.quick:
        seeds = seeds[:4]
    run = directory/'run'
    run.mkdir(exist_ok=True)
    dump = run/'coderom.bin'
    if not dump.exists():
        dump.symlink_to('/dev/null')
    phases,fields = [],[]
    with WorkEmulator(args.emulator,elf.with_suffix('.uze'),run) as emu:
        def stop(label):
            emu.command(f'RUN_TO {syms[label]//2}');emu.wait()
            assert emu.command('READ_REGS')['pc'] & 0x7fff == syms[label]//2
        stop('mux_field_ready')
        for i,seed in enumerate(seeds):
            stop('mux_field_run')
            write_memory(emu,'SRAM',a('mux_field_kind'),b'\1')
            write_memory(emu,'SRAM',a('spy_packed_audio'),seed)
            stop('mux_field_done')
            gold = emu.memory('SRAM',a('spy_packed_audio'),24)
            for phase,cycles,edge,pwm in ((1,192,62,8),(2,141,135,7),(4,140,None,7)):
                stop('mux_field_run')
                write_memory(emu,'SRAM',a('mux_field_kind'),bytes([2,phase]))
                write_memory(emu,'SRAM',a('spy_packed_audio'),seed)
                stop('update_sound')
                emu.commands(f'WRITE_REG R{r} {(r*37+i*53+phase) & 255}' for r in range(2,30))
                before = emu.command('READ_REGS')
                emu.commands(['MEM_TRACE CLEAR','MEM_TRACE ENABLE'])
                emu.command('STEP_OUT');emu.wait()
                after = emu.command('READ_REGS')
                emu.command('MEM_TRACE DISABLE')
                events = trace(emu,'MEM_TRACE')
                assert after['cycle']-before['cycle'] == cycles
                assert all(before['regs'][r] == after['regs'][r] for r in range(1,30))
                assert emu.memory('SRAM',a('spy_packed_audio'),24) == gold
                sync = [(e['abs_cycle']-before['cycle'],e['value'] & 1) for e in events
                    if e['region'] == 'IO' and e['mode'] == 'W' and e['addr'] == 0x25]
                output = [(e['abs_cycle']-before['cycle'],e['value']) for e in events
                    if e['region'] == 'IO' and e['mode'] == 'W' and e['addr'] == 0xb3]
                assert sync == ([] if edge is None else [(edge,1)])
                assert output == [(pwm,seed[23])]
                assert not any(e['region'] == 'IO' and e['addr'] in (0x4c,0x4d,0x4e) for e in events)
                phases.append(dict(case=i,phase=phase,cycles=cycles,sync=sync,pwm=output))
                stop('mux_field_done')
        print(f'PASS: {len(phases)} mux kernel mixer phase/register cases',flush=True)
        stop('mux_field_run')
        write_memory(emu,'SRAM',a('mux_field_kind'),b'\0')
        write_memory(emu,'SPIRAM',0x18000,data)
        stop('mux_field_armed')
        stop('spy_video_mux')
        lut = emu.memory('SRAM',a('mux_lut'),1025)
        bands = emu.memory('SRAM',a('mux_palette_bands'),240)
        for i in range(1 if args.quick else 4):
            displayed = i < 2
            target = 'spy_video_mux' if displayed else 'VideoModeVsync'
            if not displayed:
                write_memory(emu,'SRAM',a('mux_field_enabled'),b'\0')
                write_memory(emu,'SRAM',a('render_lines_count'),b'\0')
                if i == 2:
                    stop(target)
            reference_path = ROOT/'data/tests/direct-cadence'/f'capture-{i}.json'
            assert h(reference_path) == old['fields'][i]['capture_sha256']
            reference = json.loads(reference_path.read_text())
            values = [s['value'] for s in reference['samples']]
            assert len(values) == 524 and values[0] == seeds[i][23]
            write_memory(emu,'SRAM',a('spy_packed_audio'),seeds[i])
            emu.commands(['AUDIO_DEBUG CLEAR','AUDIO_DEBUG ENABLE','LOGIC_TRACE MASK 4','LOGIC_TRACE CLEAR','LOGIC_TRACE ENABLE'])
            starts = []
            for _ in range(2):
                starts.append(emu.command('READ_REGS')['cycle'])
                emu.command('STEP_INTO');emu.wait()
                stop(target)
            end = emu.command('READ_REGS')['cycle']
            emu.commands(['AUDIO_DEBUG DISABLE','LOGIC_TRACE DISABLE'])
            samples = trace(emu,'AUDIO_DEBUG')
            sync = trace(emu,'LOGIC_TRACE')
            assert len(samples) == 524 and [s['value'] for s in samples] == values
            assert {b['cycle']-a['cycle'] for a,b in zip(samples,samples[1:])} == {1820}
            assert starts[1]-starts[0] == end-starts[1] == 476840
            assert emu.memory('SRAM',a('spy_packed_audio'),24).hex() == old['fields'][i]['final_state']
            low = []
            previous = None
            for event in sync:
                if event['value'] == 0:
                    previous = event['abs_cycle']
                elif previous is not None:
                    low.append(event['abs_cycle']-previous);previous = None
            assert Counter(low) == {68:24,142:506,774:12}
            falling = [s['abs_cycle'] for s in sync if s['value'] == 0]
            for sample in samples:
                index = bisect_right(falling,sample['cycle'])-1
                assert index >= 0 and sample['cycle']-falling[index] == 14
            assert emu.memory('SRAM',a('mux_fg_cache'),1571) == planned['initial']
            assert emu.memory('SRAM',a('mux_lut'),1025) == lut
            assert emu.memory('SRAM',a('mux_palette_bands'),240) == bands
            assert emu.memory('SRAM',a('mux_reload_late'),1) == b'\0'
            assert emu.memory('SPIRAM',0x18000,len(data)) == data
            assert emu.memory('IO',0x22,1)[0] & 16
            capture = directory/f'capture-{i}.json'
            write_if_changed(capture,json.dumps(dict(starts=starts,end=end,samples=samples,sync=sync),indent=2)+'\n')
            fields.append(dict(case=i,fields=2,rendering_enabled=displayed,samples=524,field_clocks=476840,
                sample_interval=1820,low_widths=sorted(set(low)),sample_sha256=sha256(bytes(values)).hexdigest(),
                reference_capture_sha256=h(reference_path),capture_sha256=h(capture),
                blanking_cache_resets_verified=displayed))
            print(f'PASS: mux field/mixer cadence and cache reset, case{i}',flush=True)
    assert hashes == {p:h(ROOT/p) for p in hashes} and all(h(p) == v for p,v in dependencies.items())
    assert h(old_path) == old_hash and h(audit_path) == audit_hash
    report = dict(passed=True,scope=__doc__,sources=hashes,dependencies=dependencies,
        preceding_cadence_report_sha256=old_hash,host_plan_report_sha256=audit_hash,
        fixture_elf_sha256=h(elf),fixture_uze_sha256=h(elf.with_suffix('.uze')),
        phases=phases,kernel_phase_cases=len(phases),fields=fields,complete_fields=sum(r['fields'] for r in fields),
        samples_checked=sum(r['samples'] for r in fields),continuous_mixer_cadence_qualified=True,
        blanking_cache_reset_qualified=True,native_field_planner_implemented=False,
        all_source_inputs_qualified=False,source_audio_controls_qualified=False,physical_board_qualified=False,
        gameplay_integrated=False)
    write_if_changed(directory/('quick-report.json' if args.quick else 'report.json'),json.dumps(report,indent=2)+'\n')


if __name__ == '__main__':
    p = argparse.ArgumentParser(description=__doc__)
    for name in ('kernel','packrom','emulator'):
        p.add_argument('--'+name,required=True)
    p.add_argument('--avr-prefix',default='avr-')
    p.add_argument('--quick',action='store_true')
    main(p.parse_args())
