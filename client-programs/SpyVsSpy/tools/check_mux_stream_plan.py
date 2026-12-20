#!/usr/bin/env python3
"""Check native cache credits, partial rows and safe echo refills against oracle.

Only prior native foreground snapshots are provided. Native initialization and
all row steps run without host row updates. The original dense-OAM challenge
deliberately exercises stream underflow; the shared-row path still admits it.
This is cold allocator verification, not active game preparation or gameplay.
"""
import argparse
from hashlib import sha256
import json
from pathlib import Path
import struct
from check_fat import build,write_memory
from direct_frame_format import HEADER,FOREGROUND
from mainloop_oracle import WorkEmulator
from mux_foreground_format import BASE,FG_PIXELS
from mux_format import plan
from mux_native_inputs import corpus
from rom import ROOT,write_if_changed

S_BASE,S_LENGTHS,S_POINTERS,S_CACHE,S_END = 0x1dd00,0x1dd20,0x1de10,0x1e000,0x1e623
P_BASE,P_BYTES,RECORDS = 0x18000,23775,1695


def h(path):
    return sha256(Path(path).read_bytes()).hexdigest()


def main(args):
    frames,bindings,rom_hash = corpus(args.reference)
    if args.match:
        frames = [r for r in frames if args.match in r['name']]
    if args.limit:
        frames = frames[:args.limit]
    assert frames
    kernel = Path(args.kernel).resolve()/'spiram.s'
    sources = ('src/mux_stream_init.S','src/mux_stream_row.S','tests/mux_stream_plan_fixture.S',str(kernel))
    elf,syms = build(args,'mux-stream-plan',sources,('-Wl,-Tdata=0x800100,--section-start=.noinit=0x800400',))
    paths = (*sources,'src/mux_stream_plan.h','src/mux_plan.h','src/mux_foreground.h','src/sparse_config.h',
        'src/ppu_config.h','src/storage_config.h','tests/mux_foreground_fixture.S','tools/check_mux_stream_plan.py',
        'tools/mux_native_inputs.py','tools/mux_format.py','tools/direct_frame_format.py','tools/sparse_format.py',
        'tools/check_fat.py','tools/check_sparse.py','tools/mainloop_oracle.py','tools/emulator.py','tools/rom.py',
        'data/SpyVsSpy.dat')
    hashes = {p:h(ROOT/p) for p in paths}
    directory = elf.parent
    run = directory/'run'
    run.mkdir(exist_ok=True)
    if not (run/'coderom.bin').exists():
        (run/'coderom.bin').symlink_to('/dev/null')
    a = lambda n: syms[n]&65535
    guards = []
    for symbol,size in (('mux_hot_guard',416),('spy_sparse_oam',256),('mux_audio_guard',24)):
        guards.append((a(symbol),bytes((i*37+19)&255 for i in range(size))))
    for start,end in ((a('__bss_end'),0x400),(0x400+278,0x1000)):
        guards.append((start,bytes((i*53+7)&255 for i in range(end-start))))
    results = []
    rows_checked = refill_checked = 0
    with WorkEmulator(args.emulator,elf.with_suffix('.uze'),run) as emu:
        def stop(label):
            emu.command(f'RUN_TO {syms[label]//2}');emu.wait()
            assert emu.command('READ_REGS')['pc']&0x7fff == syms[label]//2
        stop('mux_prepare_ready')
        write_memory(emu,'SPIRAM',0,bytes((i*53+19)&255 for i in range(0x20000)))
        for address,data in guards:
            write_memory(emu,'SRAM',address,data)
        for frame in frames:
            snapshot = (ROOT/frame['snapshot']).read_bytes()
            chosen = plan(frame['field'],1536)
            rows = chosen['rows']
            expected_status = 0 if chosen['admitted'] else 2
            expected_count = 240 if chosen['admitted'] else chosen['first_missing_row']
            times = []
            for replay in range(2):
                stop('mux_prepare_run')
                write_memory(emu,'SRAM',a('mux_prepare_kind'),bytes(4))
                write_memory(emu,'SPIRAM',BASE,snapshot)
                write_memory(emu,'SPIRAM',P_BASE,bytes([0xb7])*P_BYTES)
                write_memory(emu,'SPIRAM',S_BASE,bytes([0xd7])*(S_END-S_BASE))
                before_spi = emu.memory('SPIRAM',0,0x20000)
                stop('spy_mux_stream_fixture_run')
                emu.commands(f'WRITE_REG R{r} {(r*37+replay*53)&255}' for r in (*range(2,18),28,29))
                before = emu.command('READ_REGS')
                return_pc = int.from_bytes(emu.memory('SRAM',(before['sp']+1)&4095,2),'big')
                emu.command(f'RUN_TO {return_pc}');emu.wait()
                after = emu.command('READ_REGS')
                assert after['regs'][24] == expected_status,(frame['name'],'status',after['regs'][24])
                assert after['regs'][22] | after['regs'][23]<<8 == expected_count,(frame['name'],'row count')
                assert all(before['regs'][r] == after['regs'][r] for r in (*range(1,18),28,29))
                assert after['sp'] == before['sp']+2
                times.append(after['cycle']-before['cycle'])
                stop('mux_prepare_done')
                actual = emu.memory('SPIRAM',P_BASE,P_BYTES)
                cache = bytearray(chosen['initial'])
                assert actual[124:1695] == chosen['initial'],(frame['name'],'native initial cache')
                for y,row in enumerate(rows):
                    record = actual[RECORDS+y*92:RECORDS+(y+1)*92]
                    assert record[:8] == row['header'],(frame['name'],y,'native pointers/mask',record[:8].hex(),row['header'].hex())
                    count = len(row['refill'])
                    assert record[8:8+count] == row['refill'],(frame['name'],y,'native credits/refill')
                    assert record[8+count:43] == bytes([0xb7])*(35-count)
                    assert record[43] == count and record[44:] == bytes([0xb7])*48
                    cache[row['write_offset']:row['write_offset']+count] = row['refill']
                    if not replay:
                        rows_checked += 1
                        refill_checked += count
                assert emu.memory('SPIRAM',S_CACHE,1571) == cache,(frame['name'],'native simulated cache')
                assert actual[RECORDS+len(rows)*92:] == bytes([0xb7])*((240-len(rows))*92)
                assert actual[0] == 0,'Never publish fixture probes as a complete MUXR field'
                state = emu.memory('SPIRAM',S_BASE,32)
                assert state[:5] == b'MCST\1' and state[5] == expected_count
                if chosen['admitted']:
                    assert state[6:9] == bytes([240,0,0])
                    assert int.from_bytes(state[11:13],'little') == chosen['refill_bytes']
                    assert int.from_bytes(state[13:15],'little') == chosen['initial_foreground_bytes']
                else:
                    assert state[17] == expected_count
                for address,data in guards:
                    assert emu.memory('SRAM',address,len(data)) == data,(frame['name'],hex(address),'Guard')
                external = emu.memory('SPIRAM',0,0x20000)
                for start,end in ((0,P_BASE),(P_BASE+P_BYTES,S_BASE),(S_END,0x20000)):
                    assert external[start:end] == before_spi[start:end],(frame['name'],hex(start),'Source/bounds')
                assert external[S_POINTERS+480:S_CACHE] == bytes([0xd7])*(S_CACHE-S_POINTERS-480)
            assert times[0] == times[1]
            result = dict(name=frame['name'],snapshot=frame['snapshot'],snapshot_sha256=frame['snapshot_sha256'],
                source=frame['source'],source_sha256=frame['source_sha256'],admitted=chosen['admitted'],
                first_missing_row=chosen.get('first_missing_row'),rows=len(rows),status=expected_status,
                native_cycles=times[0],initial_cache_sha256=sha256(chosen['initial']).hexdigest(),
                simulated_cache_sha256=sha256(cache).hexdigest())
            results.append(result)
            print(f"PASS: native streaming allocator {frame['name']}, {len(rows)} rows, status {expected_status}",flush=True)
    assert hashes == {p:h(ROOT/p) for p in hashes} and all(h(p) == v for p,v in bindings.items())
    report = dict(passed=True,scope=__doc__,sources=hashes,bindings={str(p):v for p,v in bindings.items()},
        rom_sha256=rom_hash,fixture_elf_sha256=h(elf),fixture_uze_sha256=h(elf.with_suffix('.uze')),
        cases=len(results),results=results,native_calls=2*len(results),rows_checked=rows_checked,refill_bytes_checked=refill_checked,
        scratch_spi_base=S_BASE,scratch_spi_end=S_END,workspace_bytes=278,
        host_row_updates=False,native_streaming_allocator_implemented=True,
        production_deadline_qualified=False,full_game_fit_qualified=False,gameplay_integrated=False)
    write_if_changed(directory/('quick-report.json' if args.limit or args.match else 'report.json'),json.dumps(report,indent=2)+'\n')


if __name__ == '__main__':
    p = argparse.ArgumentParser(description=__doc__)
    for name in ('kernel','packrom','emulator'):
        p.add_argument('--'+name,required=True)
    p.add_argument('--avr-prefix',default='avr-')
    p.add_argument('--reference',default=str(ROOT/'data/reference'))
    p.add_argument('--match');p.add_argument('--limit',type=int)
    main(p.parse_args())
