#!/usr/bin/env python3
"""Verify native dictionary contents, publication, bounds and malformed inputs.

The corpus contains prior native original-ROM snapshots. Additional synthetic
transport vectors test exact 1536-byte admission, 1600-byte rejection, complete
row comparison and length distinctions. Synthetic vectors are not game assets
or source gameplay reachability claims. No streaming fallback is implemented.
"""
import argparse
from hashlib import sha256
import json
from pathlib import Path
import struct
from check_fat import build,write_memory
from check_mux_native_plan import dictionary,DICT_BASE,DICT_ROWS,DICT_ENTRIES,DICT_END,PLAN_BASE
from mainloop_oracle import WorkEmulator
from mux_foreground_format import BASE,FG_PIXELS,FG_MASKS
from mux_native_inputs import corpus
from rom import ROOT,write_if_changed


def h(path):
    return sha256(Path(path).read_bytes()).hexdigest()


def vector(payloads):
    assert len(payloads) <= 240
    payloads = [*payloads,*([b'']*(240-len(payloads)))]
    offsets = [0]
    masks = bytearray()
    for p in payloads:
        assert len(p) % 4 == 0 and len(p) <= 64
        offsets.append(offsets[-1]+len(p))
        masks += struct.pack('<I',(1 << (len(p)//4))-1)
    assert offsets[-1] <= 8192
    header = bytearray(64)
    header[:7] = b'MFGS\1\x80\x14'
    struct.pack_into('<HHH',header,8,240,offsets[-1],FG_PIXELS)
    return bytes(header)+struct.pack('<241H',*offsets)+bytes(60)+masks+b''.join(payloads)


def main(args):
    frames,bindings,rom_hash = corpus(args.reference)
    kernel = Path(args.kernel).resolve()/'spiram.s'
    sources = ('src/mux_dictionary.S','tests/mux_dictionary_fixture.S',str(kernel))
    elf,syms = build(args,'mux-dictionary',sources,('-Wl,-Tdata=0x800100,--section-start=.noinit=0x800400',))
    paths = (*sources,'src/mux_plan.h','src/mux_foreground.h','src/sparse_config.h','src/ppu_config.h',
        'src/storage_config.h','tests/mux_foreground_fixture.S','tools/check_mux_dictionary.py',
        'tools/check_mux_native_plan.py','tools/mux_native_inputs.py','tools/check_fat.py',
        'tools/mainloop_oracle.py','tools/emulator.py','tools/rom.py','data/SpyVsSpy.dat')
    hashes = {p:h(ROOT/p) for p in paths}
    directory = elf.parent
    cases = [(r['name'],(ROOT/r['snapshot']).read_bytes(),None) for r in frames]
    rows = [bytes((i*37+j*19)&255 for j in range(64)) for i in range(25)]
    cases += [('exact-1536-repeated-to-8192',vector([rows[i%24] for i in range(128)]),0),
        ('overflow-1600',vector(rows),2),
        ('complete-compare-final-byte',vector([bytes(63)+bytes([i]) for i in range(24)]),0),
        ('same-prefix-different-lengths',vector([bytes(i) for i in range(4,65,4)]*3),0),
        ('empty',vector([]),0)]
    original = vector([rows[0]])
    for offset in (0,1,2,3,4,8,9,12,13):
        changed = bytearray(original)
        changed[offset] ^= 1
        cases.append((f'bad-header-{offset}',bytes(changed),1))
    for name,offset,value in (('total-nonmultiple',10,2),('total-overflow',10,8196),
        ('offset-zero',64,4),('row-overflow',66,68),('row-nonmultiple',66,2),
        ('row-beyond-total',66,128),('terminal-offset-short',64+240*2,60)):
        changed = bytearray(original)
        struct.pack_into('<H',changed,offset,value)
        cases.append((name,bytes(changed),1))
    changed = bytearray(original)
    changed[FG_MASKS] ^= 1
    cases.append(('mask-length-mismatch',bytes(changed),1))
    changed = bytearray(original)
    struct.pack_into('<H',changed,68,0)
    cases.append(('decreasing-offset',bytes(changed),1))
    changed = bytearray(vector([]))
    struct.pack_into('<H',changed,10,4)
    cases.append(('final-offset-total-mismatch',bytes(changed),1))
    a = lambda n: syms[n]&65535
    run = directory/'run'
    run.mkdir(exist_ok=True)
    if not (run/'coderom.bin').exists():
        (run/'coderom.bin').symlink_to('/dev/null')
    results = []
    with WorkEmulator(args.emulator,elf.with_suffix('.uze'),run) as emu:
        def stop(label):
            emu.command(f'RUN_TO {syms[label]//2}');emu.wait()
            assert emu.command('READ_REGS')['pc'] & 0x7fff == syms[label]//2
        stop('mux_prepare_ready')
        write_memory(emu,'SPIRAM',0,bytes((i*53+19)&255 for i in range(0x20000)))
        sram_guard = bytes((i*37+11)&255 for i in range(0x1000-0x400-278))
        write_memory(emu,'SRAM',0x400+278,sram_guard)
        for index,(name,data,status) in enumerate(cases):
            if status != 1:
                gold,used,unique = dictionary(data)
                status = 0 if used <= 1536 else 2
            else:
                gold = None
            stop('mux_prepare_run')
            write_memory(emu,'SRAM',a('mux_prepare_kind'),b'\0\0\0\0')
            write_memory(emu,'SPIRAM',BASE,data)
            write_memory(emu,'SPIRAM',PLAN_BASE,b'MUXR')
            write_memory(emu,'SPIRAM',DICT_BASE,bytes([0xd7])*(DICT_END-DICT_BASE))
            before_spi = emu.memory('SPIRAM',0,0x20000)
            stop('spy_mux_dictionary')
            emu.commands(f'WRITE_REG R{r} {(r*37+index*53)&255}' for r in (*range(2,18),28,29))
            before = emu.command('READ_REGS')
            return_pc = int.from_bytes(emu.memory('SRAM',(before['sp']+1)&4095,2),'big')
            if status == 0:
                stop('spy_mux_dictionary_publish')
                pending = emu.memory('SPIRAM',DICT_BASE,len(gold))
                assert pending[:4] == bytes(4) and pending[4:] == gold[4:]
            emu.command(f'RUN_TO {return_pc}');emu.wait()
            after = emu.command('READ_REGS')
            assert after['regs'][24] == status,(name,status,after['regs'][24])
            assert all(before['regs'][r] == after['regs'][r] for r in (*range(1,18),28,29))
            assert after['sp'] == before['sp']+2
            if status == 0:
                assert after['regs'][22] | after['regs'][23]<<8 == used and after['regs'][20] == unique
                assert emu.memory('SPIRAM',DICT_BASE,len(gold)) == gold
                expected_cache = bytearray((i*53+19)&255 for i in range(1571))
                offsets = struct.unpack_from('<241H',data,64)
                seen = set()
                cursor = 0
                for y in range(240):
                    p = data[FG_PIXELS+offsets[y]:FG_PIXELS+offsets[y+1]]
                    if p and p not in seen:
                        expected_cache[cursor:cursor+len(p)] = p
                        cursor += len(p)
                        seen.add(p)
                assert cursor == used and emu.memory('SPIRAM',PLAN_BASE+124,1571) == expected_cache
                assert emu.memory('SPIRAM',DICT_BASE+len(gold),DICT_END-DICT_BASE-len(gold)) == bytes([0xd7])*(DICT_END-DICT_BASE-len(gold))
            else:
                assert after['regs'][22] == after['regs'][23] == after['regs'][20] == 0
                assert emu.memory('SPIRAM',DICT_BASE,1) == b'\0'
            assert emu.memory('SPIRAM',PLAN_BASE,4) == b'\0UXR'
            assert emu.memory('SRAM',0x400+278,len(sram_guard)) == sram_guard
            actual = emu.memory('SPIRAM',0,0x20000)
            for start,end in ((0,PLAN_BASE),(PLAN_BASE+1,PLAN_BASE+124),
                (PLAN_BASE+124+1571,DICT_BASE),(DICT_END,0x20000)):
                assert actual[start:end] == before_spi[start:end],(name,hex(start),'Output bounds/source preservation')
            stop('mux_prepare_done')
            input_path = directory/'inputs'/(name+'.mfgs')
            write_if_changed(input_path,data)
            results.append(dict(name=name,input_file=str(input_path.relative_to(ROOT)),input_sha256=h(input_path),
                status=status,native_cycles=after['cycle']-before['cycle'],
                used_cache_bytes=used if status==0 else None,unique_rows=unique if status==0 else None))
            print(f'PASS: native dictionary {name}, status {status}',flush=True)
    assert hashes == {p:h(ROOT/p) for p in hashes} and all(h(p) == v for p,v in bindings.items())
    report = dict(passed=True,scope=__doc__,sources=hashes,bindings={str(p):v for p,v in bindings.items()},
        rom_sha256=rom_hash,fixture_elf_sha256=h(elf),fixture_uze_sha256=h(elf.with_suffix('.uze')),
        cases=len(results),results=results,admitted=sum(r['status']==0 for r in results),
        malformed_rejections=sum(r['status']==1 for r in results),capacity_rejections=sum(r['status']==2 for r in results),
        exact_capacity_admitted=True,overflow_rejected_without_publication=True,source_preserved=True,
        native_dictionary_implemented=True,native_streaming_fallback_implemented=False,
        production_deadline_qualified=False,gameplay_integrated=False)
    write_if_changed(directory/'report.json',json.dumps(report,indent=2)+'\n')


if __name__ == '__main__':
    p = argparse.ArgumentParser(description=__doc__)
    for name in ('kernel','packrom','emulator'):
        p.add_argument('--'+name,required=True)
    p.add_argument('--avr-prefix',default='avr-')
    p.add_argument('--reference',default=str(ROOT/'data/reference'))
    main(p.parse_args())
