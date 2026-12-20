#!/usr/bin/env python3
"""Check reclamation admission failures preserve the published plan and source data.

Candidate storage may change on a failed admission; published cache/records,
retained image, source state and all other SPI bytes must remain unchanged.
Uses the same native firmware as the complete reclamation corpus check.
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
    directory=ROOT/'data/tests/mux-indexed-retained'
    elf=directory/'mux-indexed-retained.elf'
    report=json.loads((directory/'report.json').read_text())
    assert report['passed'] and h(elf)==report['fixture_elf_sha256'] and h(elf.with_suffix('.uze'))==report['fixture_uze_sha256']
    assert all(h(ROOT/p)==v for p,v in report['sources'].items())
    syms=symbols(elf);a=lambda n:syms[n]&65535
    frame=next(r for r in corpus(args.reference)[0] if r['name']=='captured-after-a')
    cpu=bytearray(frame['cpu']);video=frame['video']
    run=directory/'edges-run';run.mkdir(exist_ok=True)
    if not (run/'coderom.bin').exists():(run/'coderom.bin').symlink_to('/dev/null')
    results=[]
    collision_probe={}
    with WorkEmulator(args.emulator,elf.with_suffix('.uze'),run) as emu:
        def stop(label):
            emu.command(f'RUN_TO {syms[label]//2}');emu.wait()
            assert emu.command('READ_REGS')['pc']&0x7fff==syms[label]//2
        def source():
            write_memory(emu,'SPIRAM',0x10000,cpu);write_memory(emu,'SPIRAM',0x15000,video)
            write_memory(emu,'SRAM',a('spy_sparse_oam'),cpu[0x200:0x300])
        def invoke(kind,method=0,collide=False):
            stop('mux_prepare_run');write_memory(emu,'SRAM',a('mux_prepare_kind'),bytes([kind,*cpu[:2],0]))
            write_memory(emu,'SRAM',a('mux_retained_method'),bytes([method]))
            target={1:'spy_mux_build_guard_retained_field',2:'spy_mux_indexed_retained_field'}.get(method,
                'spy_sparse_retained_init' if kind==0 else 'spy_sparse_retained_update')
            stop(target);before=emu.command('READ_REGS')
            ret=int.from_bytes(emu.memory('SRAM',(before['sp']+1)&4095,2),'big')
            if collide:
                # Verification-only fault injection: make filter candidates
                # collide for one lookup, then restore native metadata before
                # the next row. Production inputs never supply this index.
                stop('spy_mux_indexed_retained_lookup')
                regs=emu.command('READ_REGS')['regs'];length=regs[5]
                original=emu.memory('SPIRAM',0x2e240,240*6)
                index=bytearray(original);wanted=emu.memory('SRAM',0x400,length)
                eligible=[]
                for y in range(240):
                    at=y*6;ptr=int.from_bytes(index[at:at+2],'little')
                    if index[at+2]!=length or index[at+3]==1:continue
                    address=(0x18000+124 if index[at+3]==0 else 0x28200)+ptr-0x400
                    payload=emu.memory('SPIRAM',address,length)
                    eligible.append((y,payload!=wanted))
                    index[at+4:at+6]=bytes(regs[12:14])
                assert eligible and eligible[0][1],'first checksum candidate must be a false match'
                write_memory(emu,'SPIRAM',0x2e240,index)
                stop('spy_mux_interleave')
                write_memory(emu,'SPIRAM',0x2e240,original)
                collision_probe.update(length=length,first_false_candidate_row=eligible[0][0],
                    forced_candidates=len(eligible),differing_payloads=sum(x[1] for x in eligible))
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
        faults=[('magic',0x18000,b'\0',1),('version',0x18004,b'\3',1),
            ('rows',0x18008,b'\xef',1),('non-guard',0x18037,b'\0',2),('unaligned-used',0x18038,b'\x81\2',1),
            ('used-too-large',0x18038,b'\1\6',1),('retained-magic',0x20000,b'\0',1),
            ('late-palette-band',0x20020+224*128+100,b'\4',1),
            ('negative-cache-pointer',0x18000+1695,b'\xfc\3',1),
            ('unaligned-cache-pointer',0x18000+1695,b'\1\4',1),
            ('cache-span-overflow',0x18000+1695,b'\0\x0b',1),
            ('too-many-fg-cells',0x18000+1695+2,b'\xff\xff\1\0',1),
            ('nonisolated-refills',0x18000+1695+6,b'\0\4',1)]
        for name,address,value,status in faults:
            write_memory(emu,'SPIRAM',address,value)
            expected=bytearray(stable);expected[address:address+len(value)]=value
            assert invoke(1,2)==status,(name,'status')
            actual=emu.memory('SPIRAM',0,0x40000)
            expected[0x28200:0x2de7c]=actual[0x28200:0x2de7c]
            expected[0x2e200:0x2e230]=actual[0x2e200:0x2e230]
            expected[0x2e240:0x2ec63]=actual[0x2e240:0x2ec63]
            assert actual==expected,(name,'published/source data changed')
            write_memory(emu,'SPIRAM',address,stable[address:address+len(value)])
            results.append(dict(name=name,status=status))
        # A valid full live cache must reject without changing publication.
        # This intentionally synthetic old plan reserves every 64-byte block
        # through an unchanged row. It is allocator admission input, not a
        # source-game image or a replacement for original-ROM pixel checks.
        dirty=stable[0x1e640:0x1ea00]
        rows=[y for y in range(240) if not any(dirty[y*4:y*4+4])][:24]
        assert len(rows)==24
        crowded=bytearray(stable[0x18000:0x18000+23775])
        crowded[56:58]=(1536).to_bytes(2,'little')
        for i,y in enumerate(rows):
            at=1695+y*92
            crowded[at:at+2]=(0x400+i*64).to_bytes(2,'little')
            crowded[at+2:at+6]=(65535).to_bytes(4,'little')
        write_memory(emu,'SPIRAM',0x18000,crowded)
        expected=bytearray(emu.memory('SPIRAM',0,0x40000))
        assert invoke(1,2)==2,'live capacity must reject'
        actual=emu.memory('SPIRAM',0,0x40000)
        expected[0x28200:0x2de7c]=actual[0x28200:0x2de7c]
        expected[0x2e200:0x2e230]=actual[0x2e200:0x2e230]
        expected[0x2e240:0x2ec63]=actual[0x2e240:0x2ec63]
        assert actual==expected,'capacity rejection changed published/source bytes'
        results.append(dict(name='all-live-capacity',status=2))
        write_memory(emu,'SPIRAM',0x18000,stable[0x18000:0x18000+23775])
        # Historical high-water is only a bound: unreferenced cache bytes must
        # be available even when this old bound covers the entire cache.
        write_memory(emu,'SPIRAM',0x18038,(1536).to_bytes(2,'little'))
        assert invoke(1,2,collide=True)==0
        assert int.from_bytes(emu.memory('SPIRAM',0x18038,2),'little')<1536
        ppu=bytearray(16384);ppu[0x2000:0x2800]=video[:2048];ppu[0x3f00:0x3f20]=video[2048:2080]
        field=from_sparse(expected_frame(chr_pixels(Rom.read(source_rom()).chr),cpu,ppu))
        verify(emu.memory('SPIRAM',0x18000,23775),field)
    paths=('tools/check_mux_indexed_edges.py','tools/check_mux_indexed_retained.py','tools/check_sparse_frame.py',
           'tools/check_fat.py','tools/mainloop_oracle.py','tools/emulator.py','tools/rom.py')
    out=dict(passed=True,scope=__doc__,sources={p:h(ROOT/p) for p in paths},fixture_elf_sha256=h(elf),
             fixture_uze_sha256=h(elf.with_suffix('.uze')),parent_report_sha256=h(directory/'report.json'),
             cases=len(results),results=results,successful_commit_after_rejections=True,historical_full_high_water_reclaimed=True,signature_collision_probe=collision_probe,host_collision_fault_injection=True)
    write_if_changed(directory/'edges-report.json',json.dumps(out,indent=2)+'\n')
    print(f'PASS: {len(results)} rejections preserve published data; historical full cache is reclaimed; forced checksum collisions preserve source pixels')


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--emulator',required=True)
    p.add_argument('--reference',default=str(ROOT/'data/reference'));main(p.parse_args())
