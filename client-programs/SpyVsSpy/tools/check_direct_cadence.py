#!/usr/bin/env python3
"""Check continuous inline mixing/sync with direct SPI BG and palette handoff.

The field fixture repeats one composed FG row. This qualifies output timing,
not complete foreground-cache production or original source audio controls.
"""
import argparse
from bisect import bisect_right
from collections import Counter
from hashlib import sha256
import json
from pathlib import Path
import random
from build_direct_video import build
from check_fat import write_memory
from check_repeat_rx_cadence import trace
from emulator import Emulator
from check_direct_line import split
import struct
from rom import ROOT,write_if_changed


def h(p):
    return sha256(Path(p).read_bytes()).hexdigest()


def main(args):
    args.fixture_name = 'direct-cadence'
    directory,elf,symbols,dependencies = build(args)
    a = lambda n: symbols[n] & 65535
    field_path = ROOT/'data/tests/sparse-frame/fields/maximum-line-capacity.bin'
    raw = field_path.read_bytes()
    offsets = struct.unpack_from('<241H',raw,64)
    packets = [raw[606+offsets[y]:606+offsets[y+1]] for y in range(240)]
    y = max(range(240),key=lambda y:len(packets[y]))
    packet = packets[y]
    pal = raw[546+y//16*4:550+y//16*4]
    paths = ('tools/check_direct_cadence.py','tools/build_direct_video.py','tools/check_direct_line.py',
        'tools/generate_direct_field_scanline.py','tools/generate_direct_scanline.py',
        'tools/generate_repeat_scanline.py','tools/generate_packed_scanline.py','tools/generate_sparse_scanline.py',
        'tools/check_repeat_rx_cadence.py','tools/check_fat.py','tools/emulator.py',
        'src/apu_inline.S','src/apu_inline.h',str(field_path.relative_to(ROOT)))
    hashes = {p:h(ROOT/p) for p in paths}
    deps = {str(p):h(p) for p in dependencies}
    rng = random.Random(0x51554555)
    seeds = []
    for i in range(64):
        seed = bytearray(rng.randrange(256) for _ in range(24))
        seed[19] &= 127
        seed[20] = i % 2
        seed[21] = (0,1,2,255)[i % 4]
        seed[22] = (0,1,2,255)[i // 4 % 4]
        seed[16] = (0,1,255)[i % 3]
        seeds.append(bytes(seed))
    if args.quick:
        seeds = seeds[:4]
    run = directory/'run'
    run.mkdir(exist_ok=True)
    dump = run/'coderom.bin'
    if not dump.exists():
        dump.symlink_to('/dev/null')
    phases = []
    fields = []
    source = bytes((i*73+19) & 255 for i in range(2048))
    with Emulator(args.emulator,elf.with_suffix('.uze'),run) as emu:
        def stop(label):
            emu.command(f'RUN_TO {symbols[label]//2}')
            emu.wait()
            assert emu.command('READ_REGS')['pc'] & 0x7fff == symbols[label]//2

        def reference(seed):
            stop('direct_field_run')
            write_memory(emu,'SRAM',a('direct_field_kind'),b'\1')
            write_memory(emu,'SRAM',a('spy_packed_audio'),seed)
            stop('direct_field_done')
            return emu.memory('SRAM',a('spy_packed_audio'),24)

        stop('direct_field_ready')
        write_memory(emu,'SRAM',0x100,source)
        # The native field and cadence tests use the same linked binary.
        for i,seed in enumerate(seeds):
            gold = reference(seed)
            for phase,cycles,edge,pwm_clock in ((1,192,62,8),(2,141,135,7),(4,140,None,7)):
                stop('direct_field_run')
                write_memory(emu,'SRAM',a('direct_field_kind'),bytes([2,phase]))
                write_memory(emu,'SRAM',a('spy_packed_audio'),seed)
                stop('update_sound')
                emu.commands(f'WRITE_REG R{r} {(r*37+i*53+phase) & 255}' for r in range(2,30))
                before = emu.command('READ_REGS')
                emu.commands(['MEM_TRACE CLEAR','MEM_TRACE ENABLE'])
                emu.command('STEP_OUT')
                emu.wait()
                after = emu.command('READ_REGS')
                emu.command('MEM_TRACE DISABLE')
                events = trace(emu,'MEM_TRACE')
                assert after['cycle']-before['cycle'] == cycles
                for r in range(1,30):
                    assert before['regs'][r] == after['regs'][r], ('Kernel mixer ABI',r,phase)
                assert emu.memory('SRAM',a('spy_packed_audio'),24) == gold
                sync = [(e['abs_cycle']-before['cycle'],e['value'] & 1) for e in events
                        if e['region'] == 'IO' and e['mode'] == 'W' and e['addr'] == 0x25]
                pwm = [(e['abs_cycle']-before['cycle'],e['value']) for e in events
                       if e['region'] == 'IO' and e['mode'] == 'W' and e['addr'] == 0xb3]
                assert sync == ([] if edge is None else [(edge,1)])
                assert pwm == [(pwm_clock,seed[23])]
                assert not any(e['region'] == 'IO' and e['addr'] in (0x4c,0x4d,0x4e) for e in events)
                phases.append(dict(case=i,phase=phase,cycles=cycles,sync=sync,pwm=pwm))
                stop('direct_field_done')
        print(f'PASS: {len(phases)} direct-mode kernel mixer ABI/phase cases',flush=True)
        continuous = []
        for seed in seeds[:1 if args.quick else 4]:
            state = seed
            values = []
            for _ in range(524):
                values.append(state[23])
                state = reference(state)
            continuous.append((seed,values,state))
        external = bytearray((i*73+(i >> 3)*17+0x51) & 255 for i in range(0x20000))
        external[0x1d000:0x1d000+len(packet)] = packet
        external[0x1d100:0x1d100+60] = pal*15
        external[0x15800:0x15820] = raw[16:48]
        write_memory(emu,'SPIRAM',0,external)
        stop('direct_field_run')
        write_memory(emu,'SRAM',a('direct_field_kind'),b'\0')
        write_memory(emu,'SRAM',a('direct_field_length'),bytes([len(packet),raw[6]]))
        stop('direct_field_armed')
        working = bytearray(split(packet,bytes(278)))
        working[256:272] = bytes((pal[i//4] >> (i % 4*2)) & 3 for i in range(16))
        assert emu.memory('SRAM',a('direct_workspace'),278) == working
        external[0x18000:0x1bc00] = working[192:256]*240
        lut = emu.memory('SRAM',0x900,1025)
        palette = emu.memory('SRAM',a('spy_packed_palrow'),256)
        stop('spy_video_direct')
        for i,(seed,values,gold) in enumerate(continuous):
            displayed = i < 2
            target = 'spy_video_direct' if displayed else 'VideoModeVsync'
            if not displayed:
                write_memory(emu,'SRAM',a('render_lines_count'),b'\0')
                if i == 2:
                    stop(target)
            write_memory(emu,'SRAM',a('spy_packed_audio'),seed)
            emu.commands(['AUDIO_DEBUG CLEAR','AUDIO_DEBUG ENABLE','LOGIC_TRACE MASK 4','LOGIC_TRACE CLEAR','LOGIC_TRACE ENABLE'])
            starts = []
            for _ in range(2):
                starts.append(emu.command('READ_REGS')['cycle'])
                emu.command('STEP_INTO')
                emu.wait()
                stop(target)
            end = emu.command('READ_REGS')['cycle']
            emu.commands(['AUDIO_DEBUG DISABLE','LOGIC_TRACE DISABLE'])
            samples = trace(emu,'AUDIO_DEBUG')
            sync = trace(emu,'LOGIC_TRACE')
            capture = directory/f'capture-{i}.json'
            write_if_changed(capture,json.dumps(dict(starts=starts,end=end,samples=samples,sync=sync),indent=2)+'\n')
            assert len(samples) == 524
            assert {b['cycle']-a['cycle'] for a,b in zip(samples,samples[1:])} == {1820}
            assert [s['value'] for s in samples] == values
            assert emu.memory('SRAM',a('spy_packed_audio'),24) == gold
            assert starts[1]-starts[0] == end-starts[1] == 476840
            lows = []
            last = None
            for event in sync:
                if event['value'] == 0:
                    last = event['abs_cycle']
                elif last is not None:
                    lows.append(event['abs_cycle']-last)
                    last = None
            assert Counter(lows) == {68:24,142:506,774:12}
            falling = [event['abs_cycle'] for event in sync if event['value'] == 0]
            for sample in samples:
                index = bisect_right(falling,sample['cycle'])-1
                assert index >= 0 and sample['cycle']-falling[index] == 14
            assert emu.memory('SRAM',a('direct_workspace'),278) == working
            assert emu.memory('SRAM',a('spy_packed_palrow'),256) == palette
            assert emu.memory('SRAM',0x100,2048) == source and emu.memory('SRAM',0x900,1025) == lut
            assert emu.memory('SPIRAM',0,len(external)) == external
            assert emu.memory('IO',0x22,1)[0] & 16
            fields.append(dict(case=i,fields=2,rendering_enabled=displayed,samples=524,field_clocks=476840,
                sample_interval=1820,low_widths=sorted(set(lows)),sample_sha256=sha256(bytes(values)).hexdigest(),
                final_state=gold.hex(),background_bytes_streamed=30720 if displayed else 0,
                capture_sha256=h(capture)))
            print(f'PASS: direct SPI full-field mixer cadence case{i}',flush=True)
    assert hashes == {p:h(ROOT/p) for p in paths} and deps == {p:h(p) for p in deps}
    report = dict(passed=True,scope=__doc__,sources=hashes,dependencies=deps,fixture_elf_sha256=h(elf),
        fixture_uze_sha256=h(elf.with_suffix('.uze')),phases=phases,kernel_phase_cases=len(phases),fields=fields,
        complete_fields=sum(c['fields'] for c in fields),samples_checked=sum(c['samples'] for c in fields),
        full_field_mixer_cadence_qualified=True,kernel_registers_preserved=True,
        direct_background_streaming_implemented=True,palette_band_updates_implemented=True,
        full_field_foreground_cache_implemented=False,all_scene_streaming_qualified=False,
        source_audio_controls_qualified=False,production_deadline_qualified=False)
    write_if_changed(directory/('quick-report.json' if args.quick else 'report.json'),json.dumps(report,indent=2)+'\n')


if __name__ == '__main__':
    p = argparse.ArgumentParser(description=__doc__)
    for key in ('emulator','kernel','packrom'):
        p.add_argument('--'+key,required=True)
    p.add_argument('--avr-prefix',default='avr-')
    p.add_argument('--quick',action='store_true')
    main(p.parse_args())
