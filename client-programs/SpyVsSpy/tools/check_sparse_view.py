#!/usr/bin/env python3
"""Verify compact validated views and phase-owned row-buffer scratch on AVR.

All native fields, all 241 offset faults and invalid field arguments are checked.
The 96-byte destination and 246-byte scratch stay unchanged on loader errors.
"""
import argparse
from hashlib import sha256
import json
from pathlib import Path
import shutil
from build_packed_field_video import build
from check_fat import write_memory
from check_sparse_schedule import expected
from emulator import Emulator
from rom import ROOT,write_if_changed


def h(p):return sha256(Path(p).read_bytes()).hexdigest()


def main(args):
    _,elf,symbols,dependencies=build(args);directory=ROOT/'data/tests/sparse-view';directory.mkdir(parents=True,exist_ok=True)
    tested=directory/'sparse-view.elf';shutil.copyfile(elf,tested);shutil.copyfile(elf.with_suffix('.uze'),tested.with_suffix('.uze'));elf=tested
    archives=sorted((ROOT/'data/tests/sparse-frame/fields').glob('*.bin'));assert len(archives)==23
    paths=('src/sparse_view.S','src/sparse_view.h','tools/check_sparse_view.py','tools/check_sparse_schedule.py','tools/emulator.py','tools/check_fat.py',*(str(p.relative_to(ROOT)) for p in archives))
    hashes={p:h(ROOT/p) for p in paths};deps={str(p):h(p) for p in dependencies};cartridge=h(elf.with_suffix('.uze'));elf_hash=h(elf)
    cases=[(p.stem,frame,p.read_bytes(),0) for p in archives for frame in (0,1)]
    seed=archives[0].read_bytes()
    for offset in range(241):
        raw=bytearray(seed);raw[64+offset*2+1]^=64;cases.append((f'bad-offset-{offset}',offset%2,bytes(raw),1))
    for field in (2,3,127,255):cases.append((f'bad-field-{field}',field,seed,2))
    for offset in (0,4,7,8,10,12,14,48,63):
        raw=bytearray(seed);raw[offset]^=1;cases.append((f'bad-header-{offset}',0,bytes(raw),1))
    results=[];source=bytes((i*73+19)&255 for i in range(2048));a=lambda n:symbols[n]&65535
    with Emulator(args.emulator,elf.with_suffix('.uze'),directory/'run') as emu:
        def stop(name):
            emu.command(f'RUN_TO {symbols[name]//2}');emu.wait();assert emu.command('READ_REGS')['pc']&0x7fff==symbols[name]//2
        stop('field_video_ready');write_memory(emu,'SRAM',0x100,source)
        assert a('field_video_cache')+96<=a('spy_packed_rows') or a('spy_packed_rows')+256<=a('field_video_cache')
        lut=bytes((i*53+7)&255 for i in range(1025));write_memory(emu,'SRAM',0x900,lut)
        for number,(name,field,raw,status) in enumerate(cases):
            stop('field_video_run');write_memory(emu,'SRAM',a('field_video_kind'),bytes([0,field,0]))
            base=0x15924 if field!=1 else 0x1ab42;write_memory(emu,'SPIRAM',base,raw)
            view=bytes((i*37+number)&255 for i in range(96));scratch=bytes((i*53+number)&255 for i in range(256))
            write_memory(emu,'SRAM',a('field_video_cache'),view);write_memory(emu,'SRAM',a('spy_packed_rows'),scratch)
            stop('spy_sparse_view_load');emu.commands(f'WRITE_REG R{r} {(r*37+number*17)&255}' for r in (*range(2,18),28,29))
            before=emu.command('READ_REGS');emu.command('STEP_OUT');emu.wait();after=emu.command('READ_REGS')
            assert after['regs'][24]==status,(name,after['regs'][24],status)
            for r in (*range(1,18),28,29):assert before['regs'][r]==after['regs'][r],('View ABI',name,r)
            if status:
                assert emu.memory('SRAM',a('field_video_cache'),96)==view and emu.memory('SRAM',a('spy_packed_rows'),256)==scratch
                assert after['regs'][22:24]==[0,0]
            else:
                full,lengths=expected(raw)
                assert emu.memory('SRAM',a('field_video_cache'),96)==full[150:]
                assert emu.memory('SRAM',a('spy_packed_rows'),256)==full+scratch[246:]
                assert after['regs'][22]+256*after['regs'][23]==sum(lengths)
            assert emu.memory('SRAM',0x100,2048)==source and emu.memory('SRAM',0x900,1025)==lut
            assert emu.memory('SPIRAM',base,len(raw))==raw
            results.append(dict(name=name,status=status,cycles=after['cycle']-before['cycle']))
            # Return to the harness without preparing pixels or enabling IRQs.
            emu.command('WRITE_REG R24 1');stop('field_video_done')
            if number%64==0:print(f'PASS: compact view {number+1}/{len(cases)}',flush=True)
    assert hashes=={p:h(ROOT/p) for p in paths} and deps=={p:h(p) for p in deps}
    assert h(elf)==elf_hash and h(elf.with_suffix('.uze'))==cartridge
    report=dict(passed=True,scope=__doc__,sources=hashes,dependencies=deps,fixture_elf_sha256=elf_hash,fixture_uze_sha256=cartridge,
        results=results,valid_calls=sum(r['status']==0 for r in results),error_calls=sum(r['status']!=0 for r in results),view_bytes=96,
        phase_scratch_bytes=246,scratch_aliases_raw_rows=True,error_destinations_atomic=True,source_lut_and_external_fields_unchanged=True)
    write_if_changed(directory/'report.json',json.dumps(report,indent=2)+'\n')


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--emulator',required=True);p.add_argument('--kernel',required=True)
    p.add_argument('--packrom',required=True);p.add_argument('--avr-prefix',default='avr-');main(p.parse_args())
