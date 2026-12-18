#!/usr/bin/env python3
"""Check the runtime bounded queue filler, independently of active scanout.

The queue/display and ready slots are retained while real SPI reads fill only
the armed slot. This qualifies preload/blank-phase service, not pixel overlap.
"""
import argparse
from hashlib import sha256
import json
from pathlib import Path
import struct
from check_fat import build, write_memory
from check_spi_pipeline import trace
from emulator import Emulator
from repeat_frame_format import BASE, STRIDE, rows
from rom import ROOT, write_if_changed


def h(p):
    return sha256(Path(p).read_bytes()).hexdigest()


def main(args):
    directory = ROOT/'data/tests/row-queue-fill'
    directory.mkdir(parents=True,exist_ok=True)
    original = ROOT/'tests/row_queue_fixture.S'
    code = original.read_text().replace('"../src/','"'+str(ROOT/'src')+'/')
    begin,end = code.index('.Lqueue_fill_bytes:'),code.index('.macro QUEUE_CONTEXT')
    code = code[:begin]+'''.Lqueue_fill_bytes:
    ldi r24,lo8(queue_state)
    ldi r25,hi8(queue_state)
    jmp spy_row_queue_fill
'''+code[end:]
    fixture = directory/'fixture.S'
    write_if_changed(fixture,code)
    kernel = Path(args.kernel).resolve()/'spiram.s'
    sources = ('src/row_queue.S','src/row_queue_fill.S','src/spi_pipeline.S','src/sparse_prefetch.S',str(fixture))
    elf,symbols = build(args,'row-queue-fill',(*sources,str(kernel)),('-Wl,-Tdata=0x800900',))
    a = lambda n: symbols[n] & 65535
    archives = sorted((ROOT/'data/tests/sparse-repeat-frame/fields').glob('*.bin'))
    assert len(archives) == 23
    paths = (*sources,'src/row_queue.h','src/row_queue_fill.h','tests/row_queue_fixture.S',
             'tools/check_row_queue_fill.py','tools/check_fat.py','tools/check_spi_pipeline.py','tools/emulator.py',
             'tools/repeat_frame_format.py','tools/repeat_format.py','tools/sparse_format.py',
             *(str(p.relative_to(ROOT)) for p in archives))
    hashes = {p:h(ROOT/p) for p in paths}
    kernel_hash = h(kernel)
    external = bytearray((i*73+(i >> 3)*17+(i >> 9)*59+0x51) & 255 for i in range(0x20000))
    initial = bytes((i*53+29) & 255 for i in range(512))
    results = []
    run = directory/'run'
    run.mkdir(exist_ok=True)
    dump = run/'coderom.bin'
    if not dump.exists():
        dump.symlink_to('/dev/null')
    with Emulator(args.emulator,elf.with_suffix('.uze'),run) as emu:
        def stop(label):
            emu.command(f'RUN_TO {symbols[label]//2}')
            emu.wait()
            assert emu.command('READ_REGS')['pc'] & 0x7fff == symbols[label]//2

        stop('queue_ready')
        write_memory(emu,'SPIRAM',0,external)
        guards = []
        for start,size in ((0x100,2048),(a('queue_lut'),1025),(a('queue_guard'),16),
                           (a('__bss_end'),0x1000-a('__bss_end'))):
            guard = bytes((i*31+19) & 255 for i in range(start,start+size))
            write_memory(emu,'SRAM',start,guard)
            guards.append((start,guard))

        def invoke(busy,remaining,budget,address,timed=False,name=None):
            stop('queue_run')
            write_memory(emu,'SRAM',a('queue_command'),bytes([5,0])+struct.pack('<HHB',a('queue_storage'),address & 65535,address >> 16))
            stop('queue_done')
            stop('queue_run')
            state = bytearray(struct.pack('<H',a('queue_storage'))+bytes([68,14,100,1,2,1,0,busy])+bytes(2)+bytes([remaining]))
            pointer = a('queue_storage')+256+100-remaining
            state[10:12] = struct.pack('<H',pointer)
            assert len(state) == 13
            write_memory(emu,'SRAM',a('queue_state'),state)
            write_memory(emu,'SRAM',a('queue_storage'),initial)
            write_memory(emu,'SRAM',a('queue_command'),bytes([2,budget]))
            status = 5 if busy == 5 else 6 if not busy else 7 if not 1 <= budget <= 128 else 4 if not remaining else 0
            copied = 0 if status else min(remaining,budget)
            gold = bytearray(initial)
            start = pointer-a('queue_storage')
            gold[start:start+copied] = bytes(external[(address+i) & 0x1ffff] for i in range(copied))
            if copied:
                state[10:12] = struct.pack('<H',pointer+copied)
                state[12] -= copied
            cycles = None
            if timed:
                stop('spy_row_queue_fill')
                emu.commands(f'WRITE_REG R{r} {(r*37+len(results)*17) & 255}' for r in (*range(2,18),28,29))
                before = emu.command('READ_REGS')
                emu.commands(['MEM_TRACE CLEAR','MEM_TRACE ENABLE'])
                emu.command('STEP_OUT')
                emu.wait()
                after = emu.command('READ_REGS')
                emu.command('MEM_TRACE DISABLE')
                for r in (*range(1,18),28,29):
                    assert before['regs'][r] == after['regs'][r], ('Fill ABI',r)
                events = trace(emu)
                spi = [(e['mode'],e['abs_cycle']-before['cycle']) for e in events if e['region'] == 'IO' and e['addr'] == 0x4e]
                assert len(spi) == copied*2
                assert all(mode == ('W' if i % 2 == 0 else 'R') for i,(mode,clock) in enumerate(spi))
                assert all(spi[i][1]-spi[i-2][1] == 16 for i in range(2,len(spi),2))
                cycles = after['cycle']-before['cycle']
                if copied:
                    assert cycles == 16*copied+65, ('Fill cost',budget,remaining,cycles)
            stop('queue_done')
            actual = emu.memory('SRAM',a('queue_status'),5)
            assert actual[:4] == bytes([status,copied,0,0]), (busy,remaining,budget,actual.hex())
            assert not actual[4] & 64, 'SPI write collision'
            assert emu.memory('SRAM',a('queue_state'),13) == state
            assert emu.memory('SRAM',a('queue_storage'),512) == gold, 'Display/READY/tail overwrite'
            results.append(dict(name=name,busy=busy,remaining=remaining,budget=budget,accepted_bytes=copied,status=status,cycles=cycles,address=address))

        for budget in range(256):
            invoke(1,(budget*37) % 100+1,budget,0x1fff8,timed=budget in (0,1,2,3,14,68,99,100,127,128,129,255))
        print('PASS: runtime queue fill at all256 budgets',flush=True)
        for remaining in range(1,101):
            for budget in (1,remaining,remaining+1,128):
                invoke(1,remaining,budget,(0x7ff0,0xfff8,0x1fff8)[remaining % 3],timed=remaining in (1,2,99,100))
        for busy in (0,1,5):
            for budget in (0,1,2,100,128,129,255):
                invoke(busy,0,budget,0x1fff8,timed=True)
        print('PASS: every1..100 remaining count, saturation and non-active/fault states',flush=True)
        # Read original packet bytes, not generated stand-ins, at early/middle/
        # late rows of every native field. The source prefix/queue semantics are
        # checked separately by check_row_queue; this test starts at packet data.
        for index,path in enumerate(archives):
            raw = path.read_bytes()
            base = BASE+STRIDE*(index % 2)
            external[base:base+len(raw)] = raw
            write_memory(emu,'SPIRAM',base,raw)
            packets = list(rows(raw,2))
            for y in (0,119,239):
                packet,_ = packets[y]
                offset = struct.unpack_from('<H',raw,64+y*2)[0]
                invoke(1,len(packet),128,base+606+offset+1,name=path.stem+f'-{y}')
            print(f'PASS: runtime queue fill native packets {path.stem}',flush=True)
        assert emu.memory('SPIRAM',0,len(external)) == external
        for start,guard in guards:
            assert emu.memory('SRAM',start,len(guard)) == guard
    assert hashes == {p:h(ROOT/p) for p in paths} and h(kernel) == kernel_hash
    report = dict(passed=True,scope=__doc__,sources=hashes,kernel_spiram_sha256=kernel_hash,
        fixture_elf_sha256=h(elf),fixture_uze_sha256=h(elf.with_suffix('.uze')),results=results,calls=len(results),
        budget_values=256,remaining_values=100,original_packet_cases=69,original_fields=23,
        valid_cycle_formula='16*N+65',source_ram_bytes_preserved=2048,lut_bytes_preserved=1025,
        displayed_and_ready_slots_preserved=True,external_memory_unchanged=True,
        publishes_packets=False,active_raster_integrated=False,production_deadline_qualified=False)
    write_if_changed(directory/'report.json',json.dumps(report,indent=2)+'\n')


if __name__ == '__main__':
    p = argparse.ArgumentParser(description=__doc__)
    for name in ('kernel','packrom','emulator'):
        p.add_argument('--'+name,required=True)
    p.add_argument('--avr-prefix',default='avr-')
    main(p.parse_args())
