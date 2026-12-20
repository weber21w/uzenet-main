#!/usr/bin/env python3
"""Check uninterrupted mixer/sync cadence while the raster consumes queue slots.

Prepared-row, one-packet and selected-scene variants use the same cartridge.
Traces qualify handoff/porch timing and blank/field transitions; complete
original scene updates and source audio controls remain unfinished.
"""
import argparse
from bisect import bisect_right
from collections import Counter
from hashlib import sha256
import json
from pathlib import Path
import random
from build_queue_video import build
from check_fat import write_memory
from check_repeat_rx_cadence import trace
from emulator import Emulator
from repeat_frame_format import BASE
from repeat_frame_format import rows
from rom import ROOT,write_if_changed


def h(p):
    return sha256(Path(p).read_bytes()).hexdigest()


def main(args):
    args.fixture_name = 'queue-stream-cadence' if args.stream else 'queue-receive-cadence' if args.receive else 'queue-cadence'
    directory,elf,symbols,dependencies = build(args)
    a = lambda n: symbols[n] & 65535
    field_path = ROOT/'data/tests/sparse-repeat-frame/fields'/('captured-after-second-start.bin' if args.stream else
        'maximum-line-capacity.bin' if args.receive else 'admission-00.bin')
    paths = ('tools/check_queue_cadence.py','tools/build_queue_video.py','tools/generate_queue_scanline.py',
        'tools/generate_repeat_rx_scanline.py','tools/generate_repeat_scanline.py','tools/generate_packed_scanline.py',
        'tools/generate_sparse_scanline.py','tools/check_repeat_rx_cadence.py','tools/check_fat.py','tools/emulator.py',
        'tools/repeat_frame_format.py','tools/check_queue_stream.py','src/apu_inline.S','src/apu_inline.h',str(field_path.relative_to(ROOT)))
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
            stop('field_video_run')
            write_memory(emu,'SRAM',a('field_video_kind'),b'\1')
            write_memory(emu,'SRAM',a('spy_packed_audio'),seed)
            stop('field_video_done')
            return emu.memory('SRAM',a('spy_packed_audio'),24)

        stop('field_video_ready')
        write_memory(emu,'SRAM',0x100,source)
        # Both variants use the same binary. The standard cadence run checks
        # the kernel ABI; the receive variant adds full fields with publication.
        for i,seed in enumerate(seeds if not (args.receive or args.stream) else []):
            gold = reference(seed)
            for phase,cycles,edge,pwm_clock in ((1,192,62,8),(2,141,135,7),(4,140,None,7)):
                stop('field_video_run')
                write_memory(emu,'SRAM',a('field_video_kind'),bytes([2,phase]))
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
                stop('field_video_done')
        print(f'PASS: {len(phases)} queue-mode kernel mixer ABI/phase cases',flush=True)
        continuous = []
        for seed in seeds[:1 if args.quick else 4]:
            state = seed
            values = []
            for _ in range(524):
                values.append(state[23])
                state = reference(state)
            continuous.append((seed,values,state))
        external = bytearray((i*73+(i >> 3)*17+0x51) & 255 for i in range(0x20000))
        raw = field_path.read_bytes()
        external[BASE:BASE+len(raw)] = raw
        write_memory(emu,'SPIRAM',0,external)
        stop('field_video_run')
        write_memory(emu,'SRAM',a('field_video_kind'),b'\0')
        write_memory(emu,'SRAM',a('field_video_frame'),bytes([0,6 if args.receive else 0]))
        if args.receive or args.stream:
            write_memory(emu,'SRAM',a('field_video_receive'),bytes([2 if args.stream else 1,0,0]))
        stop('field_video_armed')
        working = emu.memory('SRAM',a('spy_packed_rows'),406)
        if args.stream:
            from check_queue_stream import model
            _,start,models,_ = model(raw,0,a('spy_packed_rows'),bytes(406))
            assert working == start[1]
            working = models[-1]['buffer']
        elif args.receive:
            packet = list(rows(raw,2))[8][0]
            assert len(packet) == 62
            working = bytearray(working)
            working[256:256+len(packet)] = packet
        lut = emu.memory('SRAM',0x900,1025)
        stop('spy_video_queue')
        for i,(seed,values,gold) in enumerate(continuous):
            displayed = i < 2
            target = 'spy_video_queue' if displayed else 'VideoModeVsync'
            if not displayed:
                write_memory(emu,'SRAM',a('render_lines_count'),b'\0')
                if i == 2:
                    stop(target)
            before_queue = emu.memory('SRAM',a('spy_row_queue_state'),13)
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
            after_queue = emu.memory('SRAM',a('spy_row_queue_state'),13)
            if displayed:
                assert after_queue[5:10] == bytes([0,0,0,2,0])
            else:
                assert after_queue == before_queue
            assert emu.memory('SRAM',a('spy_packed_rows'),406) == working
            if args.receive or args.stream:
                assert after_queue[12] == 0
            if args.stream:
                assert emu.memory('SRAM',a('spy_queue_stream_left'),1) == b'\0'
            assert emu.memory('SRAM',0x100,2048) == source and emu.memory('SRAM',0x900,1025) == lut
            assert emu.memory('SPIRAM',0,len(external)) == external
            fields.append(dict(case=i,fields=2,rendering_enabled=displayed,samples=524,field_clocks=476840,
                sample_interval=1820,low_widths=sorted(set(lows)),sample_sha256=sha256(bytes(values)).hexdigest(),
                final_state=gold.hex(),queue_before=before_queue.hex(),queue_after=after_queue.hex(),
                received_bytes=(sum(len(p) for p,pal in list(rows(raw,2))[2:]) if args.stream else 62 if args.receive else 0) if i == 0 else 0,
                received_prefixes=237 if args.stream and i == 0 else 0,capture_sha256=h(capture)))
            print(f'PASS: queue handoff full-field mixer cadence case{i}',flush=True)
    assert hashes == {p:h(ROOT/p) for p in paths} and deps == {p:h(p) for p in deps}
    report = dict(passed=True,scope=__doc__,sources=hashes,dependencies=deps,fixture_elf_sha256=h(elf),
        fixture_uze_sha256=h(elf.with_suffix('.uze')),phases=phases,kernel_phase_cases=len(phases),fields=fields,
        complete_fields=sum(c['fields'] for c in fields),samples_checked=sum(c['samples'] for c in fields),
        full_field_mixer_cadence_qualified=True,kernel_registers_preserved=True,
        active_packet_publication_implemented=True,one_armed_packet_received=args.receive,
        active_prefix_arming_implemented=True,selected_scene_streamed=args.stream,all_scene_streaming_qualified=False,
        source_audio_controls_qualified=False,production_deadline_qualified=False)
    write_if_changed(directory/('quick-report.json' if args.quick else 'report.json'),json.dumps(report,indent=2)+'\n')


if __name__ == '__main__':
    p = argparse.ArgumentParser(description=__doc__)
    for key in ('emulator','kernel','packrom'):
        p.add_argument('--'+key,required=True)
    p.add_argument('--avr-prefix',default='avr-')
    p.add_argument('--quick',action='store_true')
    p.add_argument('--receive',action='store_true')
    p.add_argument('--stream',action='store_true')
    main(p.parse_args())
