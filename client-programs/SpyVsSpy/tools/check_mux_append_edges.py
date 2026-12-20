#!/usr/bin/env python3
"""Check append admission failures preserve the published plan and source data.

Candidate storage may change on a failed admission; published cache/records,
retained image, source state and all other SPI bytes must remain unchanged.
Uses the same native firmware as the complete append corpus check.
"""
import argparse
from hashlib import sha256
import json
from pathlib import Path
from check_fat import write_memory
from check_mux_append_retained import verify
from check_sparse_frame import expected_frame
from direct_frame_format import from_sparse
from mainloop_oracle import WorkEmulator
from mux_native_inputs import corpus
from rom import ROOT,Rom,source_rom,chr_pixels,write_if_changed
from summarize_repeat_video import symbols


def h(path):return sha256(Path(path).read_bytes()).hexdigest()


def main(args):
    directory=ROOT/'data/tests/mux-append-retained'
    elf=directory/'mux-append-retained.elf'
    report=json.loads((directory/'report.json').read_text())
    assert report['passed'] and h(elf)==report['fixture_elf_sha256'] and h(elf.with_suffix('.uze'))==report['fixture_uze_sha256']
    assert all(h(ROOT/p)==v for p,v in report['sources'].items())
    syms=symbols(elf);a=lambda n:syms[n]&65535
    frame=next(r for r in corpus(args.reference)[0] if r['name']=='captured-after-a')
    cpu=bytearray(frame['cpu']);video=frame['video']
    run=directory/'edges-run';run.mkdir(exist_ok=True)
    if not (run/'coderom.bin').exists():(run/'coderom.bin').symlink_to('/dev/null')
    results=[]
    with WorkEmulator(args.emulator,elf.with_suffix('.uze'),run) as emu:
        def stop(label):
            emu.command(f'RUN_TO {syms[label]//2}');emu.wait()
            assert emu.command('READ_REGS')['pc']&0x7fff==syms[label]//2
        def source():
            write_memory(emu,'SPIRAM',0x10000,cpu);write_memory(emu,'SPIRAM',0x15000,video)
            write_memory(emu,'SRAM',a('spy_sparse_oam'),cpu[0x200:0x300])
        def invoke(kind,method=0):
            stop('mux_prepare_run');write_memory(emu,'SRAM',a('mux_prepare_kind'),bytes([kind,*cpu[:2],0]))
            write_memory(emu,'SRAM',a('mux_retained_method'),bytes([method]))
            target={1:'spy_mux_build_guard_retained_field',2:'spy_mux_append_retained_field'}.get(method,
                'spy_sparse_retained_init' if kind==0 else 'spy_sparse_retained_update')
            stop(target);before=emu.command('READ_REGS')
            ret=int.from_bytes(emu.memory('SRAM',(before['sp']+1)&4095,2),'big')
            emu.command(f'RUN_TO {ret}');emu.wait();after=emu.command('READ_REGS')
            assert all(before['regs'][r]==after['regs'][r] for r in (*range(1,18),28,29)) and after['sp']==before['sp']+2
            stop('mux_prepare_done');return after['regs'][24]
        stop('mux_prepare_ready')
        write_memory(emu,'SPIRAM',0,bytes((i*53+19)&255 for i in range(0x40000)))
        write_memory(emu,'SPIRAM',0,(ROOT/'data/SpyVsSpy.dat').read_bytes());source()
        assert invoke(0)==invoke(1,1)==0
        record=next(i for i in range(64) if cpu[0x200+i*4]<239 and cpu[0x203+i*4]<248)
        cpu[0x201+record*4]^=1;source();assert invoke(1)==0
        stable=emu.memory('SPIRAM',0,0x40000)
        faults=[('full-cache',0x18038,b'\0\6',2),('magic',0x18000,b'\0',1),('version',0x18004,b'\3',1),
            ('rows',0x18008,b'\xef',1),('non-guard',0x18037,b'\0',2),('unaligned-used',0x18038,b'\x81\2',1),
            ('used-too-large',0x18038,b'\1\6',1),('retained-magic',0x20000,b'\0',1),
            ('late-palette-band',0x20020+224*128+100,b'\4',1)]
        for name,address,value,status in faults:
            write_memory(emu,'SPIRAM',address,value)
            expected=bytearray(stable);expected[address:address+len(value)]=value
            assert invoke(1,2)==status,(name,'status')
            actual=emu.memory('SPIRAM',0,0x40000)
            expected[0x28200:0x2de7c]=actual[0x28200:0x2de7c]
            assert actual==expected,(name,'published/source data changed')
            write_memory(emu,'SPIRAM',address,stable[address:address+len(value)])
            results.append(dict(name=name,status=status))
        assert invoke(1,2)==0
        ppu=bytearray(16384);ppu[0x2000:0x2800]=video[:2048];ppu[0x3f00:0x3f20]=video[2048:2080]
        field=from_sparse(expected_frame(chr_pixels(Rom.read(source_rom()).chr),cpu,ppu))
        verify(emu.memory('SPIRAM',0x18000,23775),field)
    paths=('tools/check_mux_append_edges.py','tools/check_mux_append_retained.py','tools/check_sparse_frame.py',
           'tools/check_fat.py','tools/mainloop_oracle.py','tools/emulator.py','tools/rom.py')
    out=dict(passed=True,scope=__doc__,sources={p:h(ROOT/p) for p in paths},fixture_elf_sha256=h(elf),
             fixture_uze_sha256=h(elf.with_suffix('.uze')),parent_report_sha256=h(directory/'report.json'),
             cases=len(results),results=results,successful_commit_after_rejections=True)
    write_if_changed(directory/'edges-report.json',json.dumps(out,indent=2)+'\n')
    print('PASS: nine admission failures preserve published data; valid append still commits')


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--emulator',required=True)
    p.add_argument('--reference',default=str(ROOT/'data/reference'));main(p.parse_args())
