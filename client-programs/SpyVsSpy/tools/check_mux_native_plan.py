#!/usr/bin/env python3
"""Check cold source-to-MUXR preparation with native exact-row dictionaries.

Only original ROM/CPU/PPU inputs are supplied for the scene corpus. Native
foreground composition, dictionary, row pointers/cache, BG recomposition,
interleaving and publication are compared to independent existing archives and
host reference plans. Dictionaries that do not fit reject without publishing;
native streaming fallback and incremental preparation remain unfinished.
"""
import argparse
from hashlib import sha256
import json
from pathlib import Path
import struct
from audit_mux_plan import package
from check_fat import build,write_memory
from mainloop_oracle import WorkEmulator
from mux_foreground_format import BASE,CAPACITY,FG_PIXELS,FG_OFFSETS,FG_MASKS
from mux_native_inputs import corpus
from mux_shared_format import shared_plan
from rom import ROOT,write_if_changed

PLAN_BASE,PLAN_BYTES = 0x18000,23775
DICT_BASE,DICT_ROWS,DICT_ENTRIES,DICT_END = 0x1dd00,0x1dd10,0x1def0,0x1e3a0


def h(path):
    return sha256(Path(path).read_bytes()).hexdigest()


def dictionary(snapshot):
    offsets = struct.unpack_from('<241H',snapshot,64)
    distinct = {}
    used = 0
    pointers,entries = bytearray(),bytearray()
    for y in range(240):
        payload = snapshot[FG_PIXELS+offsets[y]:FG_PIXELS+offsets[y+1]]
        if payload and payload not in distinct:
            distinct[payload] = used
            entries += struct.pack('<HHB',offsets[y],used,len(payload))
            used += len(payload)
        pointers += struct.pack('<H',0x400+(distinct[payload] if payload else 0))
    header = bytearray(16)
    header[:6] = b'MCDI\1'+bytes([len(distinct)])
    struct.pack_into('<HH',header,6,used,240)
    return bytes(header+pointers+entries),used,len(distinct)


def main(args):
    frames,bindings,rom_hash = corpus(args.reference)
    if args.match:
        frames = [r for r in frames if args.match in r['name']]
    if args.limit:
        frames = frames[:args.limit]
    assert frames
    kernel = Path(args.kernel).resolve()/'spiram.s'
    sources = ('src/mux_native_field.S','src/mux_dictionary.S','src/mux_foreground.S','src/mux_background_row.S',
        'src/mux_interleave.S','src/sparse_oam_line.S','src/direct_split.S','src/sparse_encode.S',
        'tests/mux_native_plan_fixture.S',str(kernel))
    elf,syms = build(args,'mux-native-plan',sources,('-Wl,-Tdata=0x800100,--section-start=.noinit=0x800400',))
    paths = (*sources,'src/mux_plan.h','src/mux_foreground.h','src/sparse_line.S','src/sparse_config.h',
        'src/resident_state.h','src/ppu_config.h','src/storage_config.h','tests/mux_foreground_fixture.S',
        'tools/check_mux_native_plan.py','tools/mux_native_inputs.py','tools/mux_shared_format.py',
        'tools/mux_format.py','tools/audit_mux_plan.py','tools/direct_frame_format.py','tools/mux_foreground_format.py',
        'tools/check_fat.py','tools/check_sparse.py','tools/mainloop_oracle.py','tools/emulator.py','tools/rom.py',
        'data/storage.inc','data/stream/config.inc','data/sparse/pair-encode.bin','data/SpyVsSpy.dat')
    hashes = {p:h(ROOT/p) for p in paths}
    a = lambda n: syms[n] & 65535
    assert a('mux_prepare_workspace') == 0x400 and a('mux_prepare_lut') == 0xb00
    directory = elf.parent
    run = directory/'run'
    run.mkdir(exist_ok=True)
    if not (run/'coderom.bin').exists():
        (run/'coderom.bin').symlink_to('/dev/null')
    guards = [(a('mux_hot_guard'),bytes((i*37+19)&255 for i in range(416))),
        (a('mux_audio_guard'),bytes((i*53+7)&255 for i in range(24)))]
    for start,end in ((a('__bss_end'),0x400),(0x400+278,0x1000)):
        guards.append((start,bytes((i*29+11)&255 for i in range(end-start))))
    results = []
    with WorkEmulator(args.emulator,elf.with_suffix('.uze'),run) as emu:
        def stop(label):
            emu.command(f'RUN_TO {syms[label]//2}');emu.wait()
            assert emu.command('READ_REGS')['pc'] & 0x7fff == syms[label]//2
        def check_guards():
            for address,data in guards:
                assert emu.memory('SRAM',address,len(data)) == data,(hex(address),'Live phase allocation')
        def unchanged(before,allowed):
            after = emu.memory('SPIRAM',0,0x20000)
            for start,end in zip((0,*[b for _,b in allowed]),(*[a for a,_ in allowed],0x20000)):
                assert after[start:end] == before[start:end],(hex(start),hex(end),'SPI ownership')
        def command(kind,cpu):
            stop('mux_prepare_run')
            write_memory(emu,'SRAM',a('mux_prepare_kind'),bytes([kind,cpu[0],cpu[1],0]))
            write_memory(emu,'SRAM',0x400,bytes([0x67])*278)
        stop('mux_prepare_ready')
        write_memory(emu,'SPIRAM',0,(ROOT/'data/SpyVsSpy.dat').read_bytes())
        for address,data in guards:
            write_memory(emu,'SRAM',address,data)
        for frame in frames:
            chosen = shared_plan(frame['field'])
            admitted = chosen['admitted']
            expected = bytearray(package(frame['field'],chosen)) if admitted else None
            if admitted:
                expected[4] = 2
            snapshot = (ROOT/frame['snapshot']).read_bytes()
            dict_gold,used,unique = dictionary(snapshot)
            times = []
            for replay in range(2):
                write_memory(emu,'SPIRAM',0x10000,frame['cpu'])
                write_memory(emu,'SPIRAM',0x15000,frame['video'])
                write_memory(emu,'SPIRAM',BASE,bytes([0x97])*CAPACITY)
                write_memory(emu,'SPIRAM',PLAN_BASE,bytes([0xb7])*PLAN_BYTES)
                write_memory(emu,'SPIRAM',DICT_BASE,bytes([0xd7])*(DICT_END-DICT_BASE))
                before_spi = emu.memory('SPIRAM',0,0x20000)
                command(0,frame['cpu'])
                stop('spy_mux_native_field')
                emu.commands(f'WRITE_REG R{r} {(r*37+replay*53)&255}' for r in (*range(2,18),28,29))
                before = emu.command('READ_REGS')
                return_pc = int.from_bytes(emu.memory('SRAM',(before['sp']+1)&4095,2),'big')
                if admitted and not replay:
                    stop('spy_mux_dictionary_publish')
                    pending = emu.memory('SPIRAM',DICT_BASE,len(dict_gold))
                    assert pending[:4] == bytes(4) and pending[4:] == dict_gold[4:]
                    assert emu.memory('SPIRAM',PLAN_BASE,1) == b'\0'
                    stop('spy_mux_native_field_publish')
                    pending = emu.memory('SPIRAM',PLAN_BASE,PLAN_BYTES)
                    assert pending[:4] == bytes(4) and pending[4:] == expected[4:]
                emu.command(f'RUN_TO {return_pc}');emu.wait()
                after = emu.command('READ_REGS')
                assert after['regs'][24] == (0 if admitted else 2),(frame['name'],after['regs'][24])
                assert after['regs'][22] | after['regs'][23]<<8 == (PLAN_BYTES if admitted else 0)
                assert all(before['regs'][r] == after['regs'][r] for r in (*range(1,18),28,29))
                assert after['sp'] == before['sp']+2
                times.append(after['cycle']-before['cycle'])
                stop('mux_prepare_done')
                assert emu.memory('SPIRAM',BASE,len(snapshot)) == snapshot
                assert emu.memory('SRAM',a('spy_sparse_oam'),256) == frame['cpu'][0x200:0x300]
                if admitted:
                    assert emu.memory('SPIRAM',PLAN_BASE,PLAN_BYTES) == expected,(frame['name'],'Native shared plan')
                    assert emu.memory('SPIRAM',DICT_BASE,len(dict_gold)) == dict_gold
                else:
                    assert emu.memory('SPIRAM',PLAN_BASE,1) == b'\0'
                    assert emu.memory('SPIRAM',DICT_BASE,1) == b'\0'
                    assert emu.memory('SPIRAM',PLAN_BASE+1695,240*92) == bytes([0xb7])*(240*92)
                check_guards()
                unchanged(before_spi,[(BASE,BASE+len(snapshot)),(PLAN_BASE,PLAN_BASE+PLAN_BYTES),(DICT_BASE,DICT_END)])
            assert times[0] == times[1]
            result = dict(name=frame['name'],source=frame['source'],source_sha256=frame['source_sha256'],
                snapshot=frame['snapshot'],snapshot_sha256=frame['snapshot_sha256'],admitted=admitted,
                status=0 if admitted else 2,native_prepare_cycles=times[0],calls=2)
            if admitted:
                output = directory/'plans'/(frame['name']+'.mux')
                write_if_changed(output,bytes(expected))
                result.update(plan_file=str(output.relative_to(ROOT)),plan_sha256=h(output),
                    dictionary_sha256=sha256(dict_gold).hexdigest(),used_cache_bytes=used,unique_rows=unique)
            results.append(result)
            print(f"PASS: native source-to-plan {frame['name']}, status {result['status']}, {times[0]} clocks",flush=True)
    assert hashes == {p:h(ROOT/p) for p in hashes} and all(h(p) == v for p,v in bindings.items())
    report = dict(passed=True,scope=__doc__,sources=hashes,bindings={str(p):v for p,v in bindings.items()},
        rom_sha256=rom_hash,fixture_elf_sha256=h(elf),fixture_uze_sha256=h(elf.with_suffix('.uze')),
        cases=len(results),results=results,native_calls=2*len(results),
        admitted=sum(r['admitted'] for r in results),capacity_rejections=sum(not r['admitted'] for r in results),
        host_plans_supplied=False,native_dictionary_implemented=True,native_plan_publication_implemented=True,
        native_streaming_fallback_implemented=False,incremental_preparation_implemented=False,
        production_deadline_qualified=False,full_game_fit_qualified=False,gameplay_integrated=False)
    write_if_changed(directory/('quick-report.json' if args.limit or args.match else 'report.json'),json.dumps(report,indent=2)+'\n')


if __name__ == '__main__':
    p = argparse.ArgumentParser(description=__doc__)
    for name in ('kernel','packrom','emulator'):
        p.add_argument('--'+name,required=True)
    p.add_argument('--avr-prefix',default='avr-')
    p.add_argument('--reference',default=str(ROOT/'data/reference'))
    p.add_argument('--match')
    p.add_argument('--limit',type=int)
    main(p.parse_args())
