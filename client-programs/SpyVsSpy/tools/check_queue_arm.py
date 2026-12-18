#!/usr/bin/env python3
"""Check fixed-time prefix arming and bounded porch reception with ownership guards.

This isolated fixture verifies arming and porch body reception, not pixel
placement, palette-band changes or complete-field fidelity. Body service is bounded
to three bytes; full/fault/EOF guards apply to new prefix reads. A validated0..240 row budget
is a caller precondition; only accepted prefixes decrement it.
"""
import argparse
from hashlib import sha256
import json
from pathlib import Path
import struct
from check_fat import build,write_memory
from check_spi_pipeline import trace
from emulator import Emulator
from rom import ROOT,write_if_changed


def h(p):
    return sha256(Path(p).read_bytes()).hexdigest()


def main(args):
    kernel = Path(args.kernel).resolve()/'spiram.s'
    sources = ('tests/queue_arm_fixture.S','src/sparse_prefetch.S',str(kernel))
    elf,symbols = build(args,'queue-arm',sources,('-Wl,-Tdata=0x800900',))
    directory = elf.parent
    a = lambda n: symbols[n] & 65535
    paths = (*sources,'src/row_queue.h','src/row_queue_arm.inc','tools/check_queue_arm.py',
        'tools/check_fat.py','tools/check_spi_pipeline.py','tools/emulator.py')
    hashes = {p:h(ROOT/p) for p in paths}
    run = directory/'run'
    run.mkdir(exist_ok=True)
    dump = run/'coderom.bin'
    if not dump.exists():
        dump.symlink_to('/dev/null')
    results = []
    external = bytearray((i*73+(i >> 3)*17+0x51) & 255 for i in range(0x20000))
    with Emulator(args.emulator,elf.with_suffix('.uze'),run) as emu:
        def stop(label):
            emu.command(f'RUN_TO {symbols[label]//2}')
            emu.wait()
            assert emu.command('READ_REGS')['pc'] & 0x7fff == symbols[label]//2

        stop('arm_ready')
        write_memory(emu,'SPIRAM',0,external)
        guards = []
        for start,size in ((0x100,2048),(a('arm_lut'),1025),(a('spy_packed_rows'),384),
                           (a('arm_guard'),16),(a('__bss_end'),0x1000-a('__bss_end'))):
            guard = bytes((i*31+19) & 255 for i in range(start,start+size))
            write_memory(emu,'SRAM',start,guard)
            guards.append((start,guard))

        slot_guard = bytearray(emu.memory('SRAM',a('spy_packed_rows'),384))

        def invoke(prefix,tail=2,left=237,ready=1,busy=0,address=0x1fff8,remaining=17,offset=37):
            external[address] = prefix
            write_memory(emu,'SPIRAM',address,bytes([prefix]))
            stop('arm_run')
            write_memory(emu,'SRAM',a('arm_command'),bytes([0,address >> 16])+struct.pack('<H',address & 65535))
            stop('arm_done')
            stop('arm_run')
            state = bytearray(struct.pack('<H',a('spy_packed_rows'))+bytes([68,82,100,
                (tail-ready) % 3,tail,ready,(tail-ready-1) % 3,busy])+struct.pack('<H',a('spy_packed_rows')+tail*128+offset)+bytes([remaining]))
            old_state = bytes(state)
            write_memory(emu,'SRAM',a('spy_row_queue_state'),state+bytes([left]))
            page = 9+len(results) % 4
            write_memory(emu,'SRAM',a('spy_packed_palrow'),bytes([page])+bytes(15))
            write_memory(emu,'SRAM',a('arm_command'),b'\1')
            stop('spy_queue_arm')
            emu.commands(f'WRITE_REG R{r} {(r*37+len(results)*17) & 255}' for r in range(32) if r != 1)
            emu.commands([f'WRITE_REG R29 {page}',f'WRITE_REG R21 {remaining}',
                          f'WRITE_REG R30 {(a("spy_packed_rows")+tail*128+offset) & 255}',
                          f'WRITE_REG R31 {(a("spy_packed_rows")+tail*128+offset) >> 8}'])
            before = emu.command('READ_REGS')
            emu.commands(['MEM_TRACE CLEAR','MEM_TRACE ENABLE'])
            emu.command('STEP_OUT')
            emu.wait()
            after = emu.command('READ_REGS')
            emu.command('MEM_TRACE DISABLE')
            assert after['cycle']-before['cycle'] == 53, ('Arm cost',prefix,tail,left,ready,busy,after['cycle']-before['cycle'])
            for r in (*range(21),26,27):
                assert before['regs'][r] == after['regs'][r], ('Arm ABI',r)
            assert after['regs'][25] == ready
            read = not busy and left > 0 and ready < 2
            accepted = read and 14 <= prefix <= 100 and not prefix % 2
            pointer = before['regs'][30] | before['regs'][31] << 8
            remaining = before['regs'][21]
            copied = min(3,remaining) if busy == 1 else 0
            if copied:
                begin = tail*128+offset
                slot_guard[begin:begin+copied] = external[address:address+copied]
                pointer += copied
                remaining -= copied
            if accepted:
                state[2+tail] = prefix
                state[9] = 1
                left -= 1
                pointer = a('spy_packed_rows')+128*tail
                remaining = prefix
                assert after['regs'][29] == page
            else:
                assert before['regs'][28:30] == after['regs'][28:30]
                if read:
                    state[9] = 5
                    remaining = 0
            assert after['regs'][21] == remaining and after['regs'][30] | after['regs'][31] << 8 == pointer
            events = trace(emu)
            spi = [(e['mode'],e['abs_cycle']-before['cycle']) for e in events if e['region'] == 'IO' and e['addr'] == 0x4e]
            expected_spi = [('W',16),('R',16)] if read else [(m,c) for c in (11,27,43)[:copied] for m in ('W','R')]
            assert spi == expected_spi, (prefix,busy,copied,spi,expected_spi)
            writes = [e['addr'] for e in events if e['region'] == 'SRAM' and e['mode'] == 'W']
            expected_writes = ([a('spy_row_queue_state')+2+tail,a('spy_row_queue_state')+9,a('spy_queue_stream_left')]
                               if accepted else [a('spy_row_queue_state')+9] if read else
                               list(range(a('spy_packed_rows')+tail*128+offset,a('spy_packed_rows')+tail*128+offset+copied)))
            assert writes == expected_writes
            stop('arm_done')
            assert emu.memory('SRAM',a('spy_row_queue_state'),14) == state+bytes([left])
            assert emu.memory('SRAM',a('spy_packed_rows'),384) == slot_guard
            assert not emu.memory('SRAM',a('arm_spi_status'),1)[0] & 64
            results.append(dict(prefix=prefix,tail=tail,left_before=(left+1 if accepted else left),ready=ready,busy=busy,
                prefix_read=read,accepted=accepted,body_bytes=copied,initial_remaining=before['regs'][21],cycles=53,original_context_sha256=sha256(old_state).hexdigest()))

        for tail in range(3):
            for prefix in range(256):
                invoke(prefix,tail=tail)
            print(f'PASS: all256 prefixes at arm slot{tail}',flush=True)
        for left in range(241):
            invoke(14,left=left,ready=left % 2,tail=left % 3,address=(0x7ff0,0xfff8,0x1fff8)[left % 3])
        for busy in (0,1,5):
            for ready in (0,1,2):
                for left in (0,1,240):
                    for prefix in (0,14,100,255):
                        invoke(prefix,ready=ready,left=left,busy=busy)
        for tail in range(3):
            for remaining in range(101):
                invoke(0,tail=tail,busy=1,remaining=remaining,offset=0)
        for busy in (2,3,4,6,255):
            for remaining in (0,1,2,3,100):
                invoke(14,busy=busy,remaining=remaining,offset=0)
        assert emu.memory('SPIRAM',0,len(external)) == external
        for start,guard in guards:
            assert emu.memory('SRAM',start,len(guard)) == (bytes(slot_guard) if start == a('spy_packed_rows') else guard)
    assert hashes == {p:h(ROOT/p) for p in paths}
    report = dict(passed=True,scope=__doc__,sources=hashes,fixture_elf_sha256=h(elf),fixture_uze_sha256=h(elf.with_suffix('.uze')),
        cases=len(results),results=results,cycles=53,prefix_values=256,slots=3,row_budgets=241,
        source_ram_bytes_preserved=2048,lut_bytes_preserved=1025,slot_bytes_guarded=384,porch_body_bytes_received=sum(r['body_bytes'] for r in results),porch_body_byte_limit=3,external_memory_unchanged=True,
        no_prefix_reads_on_busy_full_eof=True,bad_prefix_latches_fault=True,pixel_placement_qualified=False,
        full_field_streaming_qualified=False,physical_board_qualified=False)
    write_if_changed(directory/'report.json',json.dumps(report,indent=2)+'\n')


if __name__ == '__main__':
    p = argparse.ArgumentParser(description=__doc__)
    for name in ('emulator','kernel','packrom'):
        p.add_argument('--'+name,required=True)
    p.add_argument('--avr-prefix',default='avr-')
    main(p.parse_args())
