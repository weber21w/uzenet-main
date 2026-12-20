#!/usr/bin/env python3
"""Qualify split raster ownership against the native general queue operations.

Fixed costs and register preservation are tested outside pixel output. This is
not yet instruction placement between pixel writes or an active receive queue.
"""
import argparse
from collections import deque
from hashlib import sha256
import json
from pathlib import Path
import struct
from check_fat import build, write_memory
from check_spi_pipeline import trace
from emulator import Emulator
from rom import ROOT, write_if_changed


def h(p):
    return sha256(Path(p).read_bytes()).hexdigest()


def states():
    """Enumerate reachable ownership states, independently of SRAM layout."""
    root = (0,0,0,255,0)
    seen = {root}
    pending = deque([root])
    while pending:
        head,tail,ready,display,busy = pending.popleft()
        successors = []
        if not busy and ready+int(display != 255) < 3:
            successors.append((head,tail,ready,display,1))
            successors.append((head,tail,ready,display,5))
        if busy == 1:
            successors.append((head,(tail+1) % 3,ready+1,display,0))
        if ready:
            successors.append(((head+1) % 3,tail,ready-1,head,busy))
        for state in successors:
            if state not in seen:
                seen.add(state)
                pending.append(state)
    return sorted(s for s in seen if s[3] != 255)


def main(args):
    sources = ('src/row_queue.S','src/spi_pipeline.S','tests/row_queue_raster_fixture.S')
    elf,symbols = build(args,'row-queue-raster',sources,('-Wl,-Tdata=0x800900',))
    directory = elf.parent
    a = lambda n: symbols[n] & 65535
    paths = (*sources,'src/row_queue.h','src/row_queue_raster.inc','tools/check_row_queue_raster.py',
             'tools/check_fat.py','tools/check_spi_pipeline.py','tools/emulator.py')
    hashes = {p:h(ROOT/p) for p in paths}
    initial = bytes((i*53+29) & 255 for i in range(384))
    lengths = [68,82,100]
    results = []
    run = directory/'run'
    run.mkdir(parents=True,exist_ok=True)
    dump = run/'coderom.bin'
    if not dump.exists():
        dump.symlink_to('/dev/null')
    reachable = states()
    with Emulator(args.emulator,elf.with_suffix('.uze'),run) as emu:
        def stop(label):
            emu.command(f'RUN_TO {symbols[label]//2}')
            emu.wait()
            assert emu.command('READ_REGS')['pc'] & 0x7fff == symbols[label]//2

        stop('raster_queue_ready')
        write_memory(emu,'SRAM',a('raster_queue_storage'),initial)
        guards = []
        for start,size in ((0x100,2048),(a('raster_queue_lut'),1025),(a('raster_queue_guard'),16),
                           (a('__bss_end'),0x1000-a('__bss_end'))):
            guard = bytes((i*31+19) & 255 for i in range(start,start+size))
            write_memory(emu,'SRAM',start,guard)
            guards.append((start,guard))

        def invoke(command,state=None,timed=False):
            stop('raster_queue_run')
            if state is not None:
                write_memory(emu,'SRAM',a('raster_queue_state'),state)
            write_memory(emu,'SRAM',a('raster_queue_command'),bytes([command]))
            cycles = None
            if timed:
                entry = 'spy_row_queue_raster_peek' if command == 1 else 'spy_row_queue_raster_commit'
                stop(entry)
                changed = (0,20,22,23,24) if command == 1 else (20,)
                seeded = [r for r in range(32) if r != 1 and (command == 1 or r not in (0,22,23))]
                emu.commands(f'WRITE_REG R{r} {(r*37+len(results)*17) & 255}' for r in seeded)
                before = emu.command('READ_REGS')
                emu.commands(['MEM_TRACE CLEAR','MEM_TRACE ENABLE'])
                emu.command('STEP_OUT')
                emu.wait()
                after = emu.command('READ_REGS')
                emu.command('MEM_TRACE DISABLE')
                cycles = after['cycle']-before['cycle']
                assert cycles == (19 if command == 1 else 21)
                for r in range(32):
                    if r not in changed:
                        assert before['regs'][r] == after['regs'][r], ('Raster handoff ABI',command,r)
                events = trace(emu)
                assert not [e for e in events if e['region'] == 'IO' and e['addr'] == 0x4e], 'Unexpected SPI'
                writes = [e['addr'] for e in events if e['region'] == 'SRAM' and e['mode'] == 'W']
                if command == 1:
                    assert not writes, 'Peek changed queue or packet data'
                else:
                    expected = [] if before['regs'][0] == 255 else [a('raster_queue_state')+i for i in (8,5,7)]
                    assert writes == expected, ('Commit writes',writes,expected)
            stop('raster_queue_done')
            return (emu.memory('SRAM',a('raster_queue_state'),13),
                    emu.memory('SRAM',a('raster_queue_pointer'),2),cycles)

        for head,tail,ready,display,busy in reachable:
            for publication in ((False,True) if busy == 1 else (False,)):
                base = a('raster_queue_storage')
                state = bytearray(struct.pack('<H',base)+bytes(lengths)+bytes([head,tail,ready,display,busy])+
                                  struct.pack('<H',base+128*tail+lengths[tail])+b'\0')
                assert len(state) == 13
                after_publication = bytearray(state)
                if publication:
                    after_publication[6] = (tail+1) % 3
                    after_publication[7] += 1
                    after_publication[9] = 0
                if ready:
                    # General acquisition is an independently native reference.
                    general,ptr,_ = invoke(0,after_publication)
                    expected_pointer = struct.pack('<H',base+128*head)
                    assert ptr == expected_pointer
                    expected = bytearray(after_publication)
                    expected[5] = (head+1) % 3
                    expected[7] -= 1
                    expected[8] = head
                    assert general == expected
                else:
                    expected = after_publication
                    expected_pointer = struct.pack('<H',base+128*display)
                peek_state,pointer,peek_cycles = invoke(1,state,timed=True)
                assert peek_state == state and pointer == expected_pointer
                registers = emu.command('READ_REGS')['regs']
                assert registers[0] == (head if ready else 255)
                if publication:
                    publish_state,pointer,_ = invoke(3)
                    assert emu.memory('SRAM',a('raster_queue_status'),1) == b'\0'
                    assert publish_state == after_publication and pointer == expected_pointer
                commit_state,pointer,commit_cycles = invoke(2,timed=True)
                assert commit_state == expected and pointer == expected_pointer
                assert emu.memory('SRAM',a('raster_queue_storage'),384) == initial
                results.append(dict(head=head,tail=tail,ready=ready,display=display,busy=busy,
                    publication_between_peek_commit=publication,peek_cycles=peek_cycles,commit_cycles=commit_cycles,
                    uses_display_on_underrun=not ready))
        for start,guard in guards:
            assert emu.memory('SRAM',start,len(guard)) == guard
    assert hashes == {p:h(ROOT/p) for p in paths}
    report = dict(passed=True,scope=__doc__,sources=hashes,fixture_elf_sha256=h(elf),fixture_uze_sha256=h(elf.with_suffix('.uze')),
        reachable_ownership_states=len(reachable),cases=len(results),results=results,peek_inline_clocks=15,commit_inline_clocks=17,
        function_return_clocks=4,general_native_take_reference=True,source_ram_bytes_preserved=2048,lut_bytes_preserved=1025,
        packet_bytes_preserved=384,spi_untouched=True,pixel_registers_and_receive_pointer_preserved=True,
        pixel_instruction_placement_qualified=False,active_queue_scanout_implemented=False,production_deadline_qualified=False)
    write_if_changed(directory/'report.json',json.dumps(report,indent=2)+'\n')
    print(f'PASS: split queue handoff in {len(reachable)} ownership states/{len(results)} cases, inline15+17 clocks',flush=True)


if __name__ == '__main__':
    p = argparse.ArgumentParser(description=__doc__)
    for name in ('packrom','emulator'):
        p.add_argument('--'+name,required=True)
    p.add_argument('--avr-prefix',default='avr-')
    main(p.parse_args())
