#!/usr/bin/env python3
"""Verify native zero-copy row ownership over real sequential SPI reads.

This exercises packet publication and retention under producer/consumer stalls,
not a complete active-raster schedule or its per-row deadlines.
"""
import argparse
from collections import deque
from hashlib import sha256
import json
from pathlib import Path
import random
import struct
from check_fat import build, write_memory
from check_spi_pipeline import trace
from emulator import Emulator
from repeat_frame_format import BASE, STRIDE, rows
from rom import ROOT, write_if_changed


def h(p):
    return sha256(Path(p).read_bytes()).hexdigest()


def main(args):
    kernel = Path(args.kernel).resolve()/'spiram.s'
    sources = ('src/row_queue.S', 'src/spi_pipeline.S', 'src/sparse_prefetch.S', 'tests/row_queue_fixture.S')
    elf, symbols = build(args, 'row-queue', (*sources, str(kernel)), ('-Wl,-Tdata=0x800900',))
    directory = elf.parent
    a = lambda n: symbols[n] & 65535
    archives = sorted((ROOT/'data/tests/sparse-repeat-frame/fields').glob('*.bin'))
    assert len(archives) == 23
    paths = (*sources, 'src/row_queue.h', 'tools/check_row_queue.py', 'tools/check_spi_pipeline.py',
             'tools/check_fat.py', 'tools/emulator.py', 'tools/repeat_frame_format.py', 'tools/repeat_format.py',
             'tools/sparse_format.py', *(str(p.relative_to(ROOT)) for p in archives))
    hashes = {p: h(ROOT/p) for p in paths}
    kernel_hash = h(kernel)
    data = bytearray((i*73+(i >> 3)*17+(i >> 9)*59+0x51) & 255 for i in range(0x20000))
    state = bytearray(13)
    storage = bytearray((i*53+29) & 255 for i in range(512))
    ready = deque()
    display = None
    writing = None
    cursor = 0
    base = a('queue_storage')
    results = []
    fields = []
    actions = [0]*8
    rx_bytes = published = acquired = stalled = 0
    max_ready = 0
    rng = random.Random(0x535059)
    run = directory/'run'
    run.mkdir(exist_ok=True)
    dump = run/'coderom.bin'
    if not dump.exists():
        dump.symlink_to('/dev/null')
    with Emulator(args.emulator, elf.with_suffix('.uze'), run) as emu:
        def stop(label):
            emu.command(f'RUN_TO {symbols[label]//2}')
            emu.wait()
            assert emu.command('READ_REGS')['pc'] & 0x7fff == symbols[label]//2

        stop('queue_ready')
        write_memory(emu, 'SPIRAM', 0, data)
        write_memory(emu, 'SRAM', a('queue_storage'), storage)
        guards = []
        for start, size in ((0x100, 2048), (a('queue_lut'), 1025), (a('queue_guard'), 16),
                            (a('__bss_end'), 0x1000-a('__bss_end'))):
            guard = bytes((i*31+19) & 255 for i in range(start, start+size))
            write_memory(emu, 'SRAM', start, guard)
            guards.append((start, guard))

        def invoke(command, quota=0, address=0, shift=0, timed=False, model_only=False):
            nonlocal cursor, base, display, writing, rx_bytes, published, acquired, stalled, max_ready
            if not model_only:
                stop('queue_run')
                write_memory(emu, 'SRAM', a('queue_command'), bytes([command, quota])+
                             struct.pack('<HHB', a('queue_storage')+shift, address & 65535, address >> 16))
            actions[command] += 1
            spi_reads = 0
            status = length = pointer = 0
            old_storage = bytes(storage)
            old_display = display
            if command == 0:
                state[:] = bytes(13)
                base = a('queue_storage')+shift
                state[:2] = struct.pack('<H', base)
                state[8] = 255
                ready.clear()
                display = writing = None
            elif command == 5:
                cursor = address
            elif command == 1:
                if state[9] == 5:
                    status = 5
                elif writing is not None:
                    status = 3
                elif len(ready)+int(display is not None) == 3:
                    status = 2
                else:
                    length = data[cursor]
                    cursor = (cursor+1) & 0x1ffff
                    spi_reads = 1
                    state[12] = length
                    if length < 14 or length > 100 or length % 2:
                        state[9] = status = 5
                        length = 0
                    else:
                        slot = state[6]
                        assert slot not in [v[0] for v in ready] and (display is None or slot != display[0])
                        state[2+slot] = length
                        state[9] = 1
                        state[10:12] = struct.pack('<H', base+128*slot)
                        writing = (slot, bytes(data[(cursor+i) & 0x1ffff] for i in range(length)))
            elif command == 2:
                if state[9] == 5:
                    status = 5
                elif writing is None:
                    status = 6
                elif not 1 <= quota <= 128:
                    status = 7
                elif not state[12]:
                    status = 4
                else:
                    length = min(quota, state[12])
                    spi_reads = length
                    p = struct.unpack('<H', state[10:12])[0]
                    start = p-a('queue_storage')
                    storage[start:start+length] = bytes(data[(cursor+i) & 0x1ffff] for i in range(length))
                    cursor = (cursor+length) & 0x1ffff
                    state[10:12] = struct.pack('<H', p+length)
                    state[12] -= length
            elif command == 3:
                if state[9] == 5:
                    status = 5
                elif writing is None:
                    status = 6
                elif state[12]:
                    status = 4
                else:
                    slot, packet = writing
                    start = base-a('queue_storage')+slot*128
                    assert storage[start:start+len(packet)] == packet
                    ready.append(writing)
                    writing = None
                    state[6] = (slot+1) % 3
                    state[7] += 1
                    state[9] = 0
                    published += 1
            elif command == 4:
                if not ready:
                    status = 1
                else:
                    display = ready.popleft()
                    slot, packet = display
                    pointer = base+slot*128
                    length = len(packet)
                    state[5] = (slot+1) % 3
                    state[7] -= 1
                    state[8] = slot
                    acquired += 1
            elif command == 6:
                calls = [(1,0),(2,quota),(3,0),(4,0),(2,128),(3,0),(4,0)]
                intermediate = []
                for op,q in calls:
                    status,length,pointer,n = invoke(op,quota=q,model_only=True)
                    spi_reads += n
                    intermediate.append(status)
                assert intermediate == [0,0,4,1,0,0,0]
            elif command == 7:
                status,length,pointer,n = invoke(4,model_only=True)
                if not status:
                    status,_,_,n = invoke(1,model_only=True)
                    spi_reads += n
                    if not status:
                        while state[12]:
                            status,_,_,n = invoke(2,quota=quota,model_only=True)
                            assert status == 0
                            spi_reads += n
                        status,_,_,n = invoke(3,model_only=True)
                        assert status == 0
            if model_only:
                return status,length,pointer,spi_reads
            entry = {0: 'spy_row_queue_init', 1: 'spy_row_queue_begin', 3: 'spy_row_queue_publish', 4: 'spy_row_queue_take'}.get(command)
            if timed:
                if entry:
                    stop(entry)
                    emu.commands(f'WRITE_REG R{r} {(r*37+len(results)*17) & 255}' for r in (*range(2,18), 28,29))
                before = emu.command('READ_REGS')
                emu.commands(['MEM_TRACE CLEAR', 'MEM_TRACE ENABLE'])
                if entry:
                    emu.command('STEP_OUT')
                    emu.wait()
                    after = emu.command('READ_REGS')
                    for r in (*range(1,18),28,29):
                        assert before['regs'][r] == after['regs'][r], ('Queue ABI', command,r)
                else:
                    after = None
            stop('queue_done')
            if timed:
                emu.command('MEM_TRACE DISABLE')
                events = trace(emu)
                spi = [e for e in events if e['region'] == 'IO' and e['addr'] == 0x4e]
                # The fixture clears observed flags by reading SPDR before API
                # entry; only non-API traces include that non-advancing read.
                if not entry:
                    assert spi.pop(0)['mode'] == 'R'
                assert len(spi) == spi_reads*2, ('SPI side effects',command,status,len(spi),spi_reads)
                assert all(e['mode'] == ('W' if i % 2 == 0 else 'R') for i,e in enumerate(spi))
                results.append(dict(command=command,quota=quota,status=status,spi_bytes=spi_reads,
                                    clocks=after['cycle']-before['cycle'] if after else None))
            actual = emu.memory('SRAM', a('queue_status'), 5)
            assert actual[:4] == bytes([status,length])+struct.pack('<H',pointer), (command,quota,actual.hex(),status,length,pointer)
            assert not actual[4] & 64, ('SPI collision',command,quota)
            assert emu.memory('SRAM', a('queue_state'), 13) == state, ('State',command,quota,bytes(state).hex())
            assert emu.memory('SRAM', a('queue_storage'), 512) == storage, ('Slot/tail/guard overwrite',command,quota)
            if command == 6:
                assert emu.memory('SRAM',a('queue_batch_status'),7) == bytes([0,0,4,1,0,0,0])
            if old_display is not None and command not in (0,4,6,7):
                slot, packet = old_display
                start = base-a('queue_storage')+slot*128
                assert storage[start:start+128] == old_storage[start:start+128], ('Displayed slot changed',command)
            if display is not None:
                slot,packet = display
                start = base-a('queue_storage')+slot*128
                assert storage[start:start+len(packet)] == packet, ('Display retention/order',command)
            if command == 4 and status == 1:
                assert display == old_display, 'Underrun releases display'
            rx_bytes += spi_reads
            stalled += status in (1,2,3,4)
            max_ready = max(max_ready,len(ready))
            return status

        def install(address, packets):
            stream = b''.join(bytes([len(p)])+p for p in packets)
            for i,v in enumerate(stream):
                data[(address+i) & 0x1ffff] = v
            # Two writes cover a physical wrap without touching another region.
            n = min(len(stream),0x20000-address)
            write_memory(emu,'SPIRAM',address,stream[:n])
            if n < len(stream):
                write_memory(emu,'SPIRAM',0,stream[n:])
            invoke(5,address=address)

        def complete(timed=False):
            assert invoke(1,timed=timed) == 0
            while state[12]:
                invoke(2,quota=rng.choice((1,2,3,7,31,64,100,127,128)),timed=timed)
                if state[12]:
                    assert invoke(3,timed=timed) == 4
            assert invoke(3,timed=timed) == 0

        # All prefix byte values; errors latch and never advance the stream
        # again. Valid counts are split after every possible body boundary.
        for n in range(256):
            invoke(0,shift=n % 128,timed=True)
            address = 0x1fff8
            packet = bytes((i*73+n*17) & 255 for i in range(n))
            install(address,[packet])
            status = invoke(1,timed=True)
            if status:
                assert status == 5
                for command in (1,2,3):
                    assert invoke(command,quota=128,timed=True) == 5
                assert invoke(4,timed=True) == 1
            else:
                assert invoke(3,timed=True) == 4
                assert invoke(1,timed=True) == 3
                assert invoke(4,timed=True) == 1
                invoke(2,quota=1,timed=True)
                assert invoke(3,timed=True) == 4
                invoke(2,quota=128,timed=True)
                assert invoke(3,timed=True) == 0
                assert invoke(3,timed=True) == 6
                assert invoke(4,timed=True) == 0
                assert invoke(4,timed=True) == 1
        print('PASS: all256 prefixes, fault latch, publication and underrun retention',flush=True)

        packet = bytes((i*73+19) & 255 for i in range(100))
        for quota in range(256):
            invoke(0)
            install(0xfff8,[packet])
            invoke(1)
            invoke(2,quota=quota,timed=True)
            if state[12]:
                invoke(2,quota=128)
            invoke(3)
            invoke(4)
        # Every valid packet count at every interior split; take must not expose
        # a partial row, even when there is no previously displayed row.
        split_cases = 0
        for n in range(14,101,2):
            packet = bytes((i*37+n*23) & 255 for i in range(n))
            for split in range(1,n):
                invoke(0,shift=split % 128)
                install(0x7ff0,[packet])
                assert invoke(6,quota=split) == 0
                split_cases += 1
        print(f'PASS: all256 quotas and {split_cases} partial-packet boundaries',flush=True)

        # Real native fields: a full queue, repeated display/producer stalls,
        # wraparound reuse, and randomized interleaving at partial receive points.
        for index,path in enumerate(archives[:1] if args.quick else archives):
            raw = path.read_bytes()
            packets = [p for p,pal in rows(raw,2)]
            invoke(0,shift=(index*37) % 128)
            install(BASE+STRIDE*(index % 2)+606,packets)
            for _ in range(3):
                complete()
            assert invoke(1,timed=True) == 2
            assert invoke(4) == 0
            assert invoke(1,timed=True) == 2
            sent = 3
            seen = 1
            while sent < 240:
                assert invoke(7,quota=rng.choice((1,2,7,31,64,128)),timed=sent == 3) == 0
                assert display == (seen % 3,packets[seen])
                sent += 1
                seen += 1
                if sent % 37 == 0:
                    assert invoke(1) == 2
                    assert invoke(3) == 6
            while ready:
                assert invoke(4) == 0
                assert display == (seen % 3,packets[seen])
                seen += 1
            assert sent == 240 and not ready and writing is None
            assert invoke(4) == 1
            fields.append(dict(source=str(path.relative_to(ROOT)),rows=240,
                               packet_stream_sha256=sha256(b''.join(bytes([len(p)])+p for p in packets)).hexdigest()))
            print(f'PASS: native queued field {path.stem}',flush=True)
        assert emu.memory('SPIRAM',0,len(data)) == data
        for start,guard in guards:
            assert emu.memory('SRAM',start,len(guard)) == guard, ('Guard',hex(start))
    assert hashes == {p:h(ROOT/p) for p in paths} and h(kernel) == kernel_hash
    import subprocess
    # Assembly labels lack .size; collect section sizes from a private object.
    obj = directory/'row_queue.o'
    subprocess.run([args.avr_prefix+'gcc','-mmcu=atmega644','-c','-x','assembler-with-cpp',str(ROOT/'src/row_queue.S'),'-o',str(obj)],check=True)
    sections = subprocess.check_output([args.avr_prefix+'size','-A',str(obj)],text=True)
    queue_bytes = sum(int(p[1]) for line in sections.splitlines() if len(p:=line.split()) >= 2 and p[0].startswith('.text.spy_row_queue_'))
    report = dict(passed=True,scope=__doc__,sources=hashes,kernel_spiram_sha256=kernel_hash,
                  fixture_elf_sha256=h(elf),fixture_uze_sha256=h(elf.with_suffix('.uze')),
                  state_bytes=13,slot_bytes=128,slots=3,buffer_bytes=384,queue_program_bytes=queue_bytes,
                  prefix_values=256,quota_values=256,partial_packet_boundaries=split_cases,
                  actions=actions,api_and_io_cases=results,total_actions=sum(actions),received_spi_bytes=rx_bytes,
                  rows_published=published,rows_acquired=acquired,stall_results=stalled,maximum_ready=max_ready,
                  fields=fields,native_rows=sum(v['rows'] for v in fields),display_ownership_verified=True,
                  source_ram_bytes_preserved=2048,lut_bytes_preserved=1025,external_memory_unchanged=True,
                  active_raster_integrated=False,production_deadline_qualified=False,gameplay_integrated=False)
    write_if_changed(directory/('quick-report.json' if args.quick else 'report.json'),json.dumps(report,indent=2)+'\n')


if __name__ == '__main__':
    p = argparse.ArgumentParser(description=__doc__)
    for name in ('emulator','kernel','packrom'):
        p.add_argument('--'+name,required=True)
    p.add_argument('--avr-prefix',default='avr-')
    p.add_argument('--quick',action='store_true')
    main(p.parse_args())
