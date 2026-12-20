#!/usr/bin/env python3
"""Probe the proposed page4/page7 SRAM placement during existing MUX scanout.

Replays the unchanged, already pixel-qualified warm-video ELF and its native
plan archives. This probe supplies those archived plans, seeds the full upper
LUT alignment gap and watches every read/write through arming and two fields.
It qualifies that gap for these raster paths, not simultaneous source work,
gameplay, stack bounds for game calls or an arbitrary-input video guarantee.
"""
import argparse
from hashlib import sha256
import json
from pathlib import Path
import subprocess
from check_fat import write_memory
from mainloop_oracle import WorkEmulator
from rom import ROOT, source_rom, write_if_changed


def h(path): return sha256(Path(path).read_bytes()).hexdigest()


def main(args):
    previous = ROOT / 'data/tests/mux-warm-video/report.json'
    proof = json.loads(previous.read_text())
    assert proof['passed'] and proof['native_fields'] == 64
    for path, digest in (*proof['sources'].items(), *proof['dependencies'].items()):
        assert h(ROOT / path) == digest, ('stale video input', path)
    elf = previous.parent / 'mux-warm-video.elf'
    assert h(elf) == proof['fixture_elf_sha256']
    assert h(elf.with_suffix('.uze')) == proof['fixture_uze_sha256']
    syms = {p[2]: int(p[0], 16) for line in subprocess.check_output(
        [args.avr_prefix + 'nm', '-n', str(elf)], text=True).splitlines() if len(p := line.split()) == 3}
    a = lambda n: syms[n] & 65535
    assert a('mux_lut') == 0xb00 and a('mux_fg_cache') == 0x400
    assert a('_end') == 0x1000
    begin, end = a('mux_lut') + 1025, a('_end')
    assert begin == 0xf01 and end - begin == 255
    directory = ROOT / 'data/tests/mux-hot-padding'
    directory.mkdir(parents=True, exist_ok=True)
    inputs = {str(previous.relative_to(ROOT)): h(previous), str(elf.relative_to(ROOT)): h(elf),
              str(elf.with_suffix('.uze').relative_to(ROOT)): h(elf.with_suffix('.uze'))}
    results = []
    for row in proof['results']:
        if not row['native_fields']: continue
        plan = ROOT / row['plan_file']
        assert h(plan) == row['plan_sha256']
        inputs[str(plan.relative_to(ROOT))] = h(plan)
        raw = plan.read_bytes()
        guard = bytes((i * 73 + len(results) * 19 + 11) & 255 for i in range(end - begin))
        with WorkEmulator(args.emulator, elf.with_suffix('.uze'), directory / 'emulator') as emu:
            def stop(label):
                emu.command(f'RUN_TO {syms[label] // 2}'); emu.wait()
                assert emu.command('READ_REGS')['pc'] & 0x7fff == syms[label] // 2
            stop('mux_field_ready')
            write_memory(emu, 'SPIRAM', 0x18000, raw)
            write_memory(emu, 'SRAM', a('mux_field_kind'), b'\0')
            write_memory(emu, 'SRAM', begin, guard)
            emu.commands(['WATCH CLEAR ALL', f'WATCH SET 0 SRAM RW {begin} {end - 1}'])
            stop('mux_field_armed')
            assert emu.memory('SRAM', a('mux_field_status'), 1) == b'\0'
            fields = []
            for _ in range(2):
                stop('mux_field_cache_complete')
                fields.append(emu.command('READ_REGS')['cycle'])
                stop('spy_video_mux')
                assert emu.memory('SRAM', a('mux_reload_late'), 1) == b'\0'
            assert fields[1] - fields[0] == 476840
            assert emu.memory('SRAM', begin, end - begin) == guard
            assert not emu.command('WATCH HIT').get('hit')
            assert emu.memory('SPIRAM', 0x18000, len(raw)) == raw
            emu.command('WATCH CLEAR ALL')
        results.append(dict(name=row['name'], native_fields=2, guard_protocol=raw[55],
                            streaming=bool(raw[54]), no_upper_padding_access=True))
        print(f'PASS: upper padding untouched during arming/two fields, {row["name"]}', flush=True)
    assert len(results) == 32
    assert inputs == {p: h(ROOT / p) for p in inputs}
    report = dict(passed=True, scope=__doc__, rom_sha256=h(source_rom()), inputs=inputs,
        source_sha256=h(Path(__file__)), fixture_elf_sha256=h(elf),
        watched_begin=begin, watched_end=end, watched_bytes=end - begin,
        proposed_page4_begin=begin, proposed_page7_begin=begin + 128, proposed_hot_bytes=160,
        cases=len(results), native_fields=len(results) * 2, results=results,
        native_plans_supplied_as_host_test_inputs=True, source_work_concurrent=False,
        complete_game_memory_qualified=False)
    write_if_changed(directory / 'report.json', json.dumps(report, indent=2) + '\n')
    print('PASS: all 255 upper-padding bytes stayed untouched across 64 native fields', flush=True)


if __name__ == '__main__':
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--emulator', required=True)
    p.add_argument('--avr-prefix', default='avr-')
    main(p.parse_args())
