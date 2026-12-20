#!/usr/bin/env python3
"""Verify warm idle rejection/protocols with the live cache and LUT watched.

Debug-only faults never replace production inputs. All 960 dirty-map bytes are
individually exercised. Valid guarded/classic/shared-lifetime images then cover
no-op, palette, control and grayscale metadata, including an invalidated MFGS.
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
from mux_idle_video_inputs import corpus
from rom import ROOT,Rom,source_rom,chr_pixels,write_if_changed
from summarize_repeat_video import symbols


def h(path):return sha256(Path(path).read_bytes()).hexdigest()


def main(args):
    directory=ROOT/'data/tests/mux-warm-retained';elf=directory/'mux-warm-retained.elf'
    parent=json.loads((directory/'report.json').read_text())
    assert parent['passed'] and h(elf)==parent['fixture_elf_sha256']
    assert h(elf.with_suffix('.uze'))==parent['fixture_uze_sha256']
    assert all(h(ROOT/p)==v for p,v in parent['sources'].items())
    frames,bindings,rom_hash=corpus(args.reference);frames={r['name']:r for r in frames}
    syms=symbols(elf);a=lambda n:syms[n]&65535
    run=directory/'edges-run';run.mkdir(exist_ok=True)
    if not (run/'coderom.bin').exists():(run/'coderom.bin').symlink_to('/dev/null')
    tiles=chr_pixels(Rom.read(source_rom()).chr);faults=[];valid=[]
    cpu=bytearray(frames['captured-after-a']['cpu']);video=bytearray(frames['captured-after-a']['video'])
    with WorkEmulator(args.emulator,elf.with_suffix('.uze'),run) as emu:
        def stop(label):
            emu.command(f'RUN_TO {syms[label]//2}');emu.wait()
            assert emu.command('READ_REGS')['pc']&0x7fff==syms[label]//2
        def source():
            write_memory(emu,'SPIRAM',0x10000,cpu);write_memory(emu,'SPIRAM',0x15000,video)
            write_memory(emu,'SRAM',a('spy_sparse_oam'),cpu[0x200:0x300])
        def invoke(kind,method=0):
            stop('mux_prepare_run')
            write_memory(emu,'SRAM',a('mux_prepare_kind'),bytes([kind,*cpu[:2],0]))
            write_memory(emu,'SRAM',a('mux_retained_method'),bytes([method]))
            target={1:'spy_mux_build_guard_retained_field',2:'spy_mux_try_warm_retained_field',5:'spy_mux_warm_prime'}.get(method,
                'spy_sparse_retained_init' if kind==0 else 'spy_sparse_retained_update')
            stop(target);before=emu.command('READ_REGS')
            ret=int.from_bytes(emu.memory('SRAM',(before['sp']+1)&4095,2),'big')
            if method==2:
                emu.commands(['WATCH CLEAR ALL','WATCH SET 0 SRAM RW 1024 2594',
                    'WATCH SET 1 SRAM RW 2816 3840','PROFILE CLEAR','PROFILE ON'])
            emu.command(f'RUN_TO {ret}');emu.wait();after=emu.command('READ_REGS')
            if method==2:
                emu.command('PROFILE OFF')
                hit=emu.command('WATCH HIT')
                assert not hit.get('hit'),hit
                emu.command('WATCH CLEAR ALL')
                counts={n:emu.command(f'READ_PROFILE {syms[n]//2} 1')['samples'][0]['hits']
                    for n in ('SpiRamWriteU8','SpiRamWriteFrom')}
                metadata=after['regs'][24]==0 and after['regs'][20]==1
                assert counts==({'SpiRamWriteU8':2,'SpiRamWriteFrom':4} if metadata
                    else {'SpiRamWriteU8':0,'SpiRamWriteFrom':0}),counts
                assert after['regs'][22:24]==[0,0]
            assert all(before['regs'][r]==after['regs'][r] for r in (*range(1,18),28,29))
            assert after['sp']==before['sp']+2
            stop('mux_prepare_done')
            return after['regs'],after['cycle']-before['cycle']
        def field():
            ppu=bytearray(16384);ppu[0x2000:0x2800]=video[:2048];ppu[0x3f00:0x3f20]=video[2048:2080]
            return from_sparse(expected_frame(tiles,cpu,ppu))
        stop('mux_prepare_ready')
        write_memory(emu,'SPIRAM',0,bytes((i*53+19)&255 for i in range(0x40000)))
        write_memory(emu,'SPIRAM',0,(ROOT/'data/SpyVsSpy.dat').read_bytes());source()
        assert invoke(0)[0][24]==invoke(1,1)[0][24]==invoke(1)[0][24]==0
        assert invoke(1,5)[0][24]==0
        cache=emu.memory('SRAM',0x400,1571)
        stable=emu.memory('SPIRAM',0,0x40000)
        assert not any(stable[0x1e640:0x1ea00])
        for offset in range(960):
            write_memory(emu,'SPIRAM',0x1e640+offset,bytes([1<<(offset%8)]))
            regs,_=invoke(1,2);assert regs[24]==2,offset
            write_memory(emu,'SPIRAM',0x1e640+offset,b'\0')
            if offset%128==127:print(f'PASS: warm cache/LUT watches, dirty bytes through {offset}',flush=True)
        assert emu.memory('SPIRAM',0,0x40000)==stable
        assert emu.memory('SRAM',0x400,1571)==cache
        print('PASS: each of 960 dirty bytes routes away without executing SPI writes',flush=True)
        cases=(('plan-magic',0x18000,b'\0'),('plan-version',0x18004,b'\3'),
            ('row-count',0x18008,b'\xef'),('row-count-high',0x18009,b'\1'),
            ('record-size',0x1800a,b'\x5b'),('capacity',0x1800c,b'\1'),
            ('cache-base',0x1800e,b'\1'),('initial-offset',0x18030,b'\x7d'),
            ('records-offset',0x18032,b'\xa0'),('initial-size',0x18034,b'\x24'),
            ('reset-flag',0x18036,b'\2'),('protocol',0x18037,b'\3'),
            ('guard-streaming',0x18036,b'\1'),('unaligned-used',0x18038,b'\x81\2'),
            ('large-used',0x18038,b'\1\6'),('retained-magic',0x20000,b'\0'),
            ('retained-version',0x20004,b'\2'),('retained-ctrl',0x20005,bytes([cpu[0]^1])),
            ('retained-mask',0x20006,bytes([cpu[1]^1])),('retained-rows-high',0x20009,b'\1'),
            ('retained-stride-high',0x2000b,b'\1'),('row0-admitted',0x20020+116,b'\11'),
            ('row0-length',0x20020+117,b'\x45'),('late-band-selector',0x20020+224*128+100,b'\4'))
        for name,address,value in cases:
            write_memory(emu,'SPIRAM',address,value)
            expected=bytearray(stable);expected[address:address+len(value)]=value
            regs,_=invoke(1,2);assert regs[24]==1,(name,regs[24])
            assert emu.memory('SPIRAM',0,0x40000)==expected,name
            write_memory(emu,'SPIRAM',address,stable[address:address+len(value)])
            faults.append(dict(name=name,status=1))
        print(f'PASS: {len(faults)} malformed idle admissions make no SPI writes',flush=True)
        for name,protocol in (('captured-after-a',1),('synthetic-80-1e',0),('dense-original-chr-sprite-tile',2)):
            base=frames[name];cpu[:],video[:]=base['cpu'],base['video'];source()
            assert invoke(0)[0][24]==invoke(1,1)[0][24]==invoke(1)[0][24]==0
            old=emu.memory('SPIRAM',0x18000,23775);assert old[55]==protocol
            for step in ('noop','palette','control','grayscale','noop-after-metadata'):
                if step=='palette':video[2049]^=1
                elif step=='control':cpu[0]^=128
                elif step=='grayscale':cpu[1]^=1
                source();assert invoke(1)[0][24]==0
                assert invoke(1,5)[0][24]==0
                cache=emu.memory('SRAM',0x400,1571)
                before=bytearray(emu.memory('SPIRAM',0,0x40000))
                assert not any(before[0x1e640:0x1ea00])
                regs,cycles=invoke(1,2)
                mode=int(not step.startswith('noop'))
                assert regs[24]==0 and regs[20]==mode,(name,step,regs[24],regs[20])
                actual=emu.memory('SPIRAM',0x18000,23775);verify(actual,field())
                assert emu.memory('SRAM',0x400,1571)==cache
                assert actual[124:]==old[124:] and actual[48:64]==old[48:64]
                external=emu.memory('SPIRAM',0,0x40000)
                if mode:
                    for start,end in ((0x18005,0x18007),(0x18010,0x18030),(0x18040,0x1807c),(0x15924,0x15925)):
                        before[start:end]=external[start:end]
                    assert external[0x15924]==0
                assert external==before
                valid.append(dict(name=name,step=step,protocol=protocol,mode=mode,cycles=cycles))
                old=actual
                print(f'PASS: idle protocol{protocol} {step}: {cycles} clocks',flush=True)
    paths=('tools/check_mux_warm_edges.py','tools/mux_idle_video_inputs.py','tools/mux_append_video_inputs.py',
        'tools/check_mux_append_retained.py','tools/check_sparse_frame.py','tools/check_fat.py',
        'tools/mainloop_oracle.py','tools/emulator.py','tools/rom.py')
    report=dict(passed=True,scope=__doc__,sources={p:h(ROOT/p) for p in paths},
        bindings={str(p):v for p,v in bindings.items()},rom_sha256=rom_hash,
        fixture_elf_sha256=h(elf),fixture_uze_sha256=h(elf.with_suffix('.uze')),
        parent_report_sha256=h(directory/'report.json'),dirty_byte_probes=960,
        admission_failures=len(faults),faults=faults,valid_protocol_calls=len(valid),valid=valid,
        native_write_entries_profiled=True,no_op_and_rejection_execute_no_spi_writes=True,
        stale_mfgs_supported=True,cache_and_lut_watched=True,warm_scratch_base=0xa23,warm_scratch_end=0xafb,host_dirty_faults_injected=True)
    write_if_changed(directory/'edges-report.json',json.dumps(report,indent=2)+'\n')


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--emulator',required=True)
    p.add_argument('--reference',default=str(ROOT/'data/reference'));main(p.parse_args())
