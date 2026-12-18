#!/usr/bin/env python3
"""Check native MUXR row interleaving against independently decoded source rows.

Background planes, masks and refill inputs come from qualified native fields
and host cache plans. This checks native transport production, including all
5,520 corpus rows. Cache-credit allocation remains a host test input.
"""
import argparse
from hashlib import sha256
import json
from pathlib import Path
import random
import struct
from check_fat import build,write_memory
from direct_frame_format import MASKS,to_sparse
from mainloop_oracle import WorkEmulator
from mux_format import encode_row,plan,receive_count
from rom import ROOT,write_if_changed


def h(path):
    return sha256(Path(path).read_bytes()).hexdigest()


def main(args):
    sources = ('src/mux_interleave.S','tests/mux_interleave_fixture.S')
    elf,syms = build(args,'mux-interleave',sources,('-Wl,-Tdata=0x800100',))
    audit_path = ROOT/'data/tests/mux-plan/report.json'
    audit_hash = h(audit_path)
    audit = json.loads(audit_path.read_text())
    assert audit['passed'] and all(h(ROOT/p) == v for p,v in audit['sources'].items())
    paths = (*sources,'src/sparse_config.h','tools/check_mux_interleave.py','tools/check_fat.py',
        'tools/mainloop_oracle.py','tools/emulator.py','tools/direct_frame_format.py','tools/sparse_format.py',
        'tools/mux_format.py','data/SpyVsSpy.dat')
    hashes = {p:h(ROOT/p) for p in paths}
    directory = elf.parent
    run = directory/'run'
    run.mkdir(exist_ok=True)
    dump = run/'coderom.bin'
    if not dump.exists():
        dump.symlink_to('/dev/null')
    cases = {}
    coverage = []
    def add(work,count,expected,label,valid=True):
        key = bytes(work),count
        if key in cases:
            assert cases[key]['expected'] == expected and cases[key]['valid'] == valid
        else:
            cases[key] = dict(expected=expected,label=label,valid=valid)
    for frame in audit['results']:
        field = (ROOT/frame['source']).read_bytes()
        assert h(ROOT/frame['source']) == frame['source_sha256']
        chosen = plan(field,1536)
        assert chosen['admitted']
        for y,row in enumerate(chosen['rows']):
            work = bytearray((i*53+19) & 255 for i in range(278))
            work[128:132] = field[MASKS+y*4:MASKS+y*4+4]
            work[132:132+len(row['refill'])] = row['refill']
            work[192:256] = field[y*64:y*64+64]
            add(work,len(row['refill']),row['stream'],f"{frame['name']}:{y}")
        coverage.append(dict(name=frame['name'],rows=240,source=frame['source'],sha256=h(ROOT/frame['source'])))
    # All bit positions, alternating masks, source-admissible dense masks and
    # nonzero ignored BG bytes probe parity/first-cell handling independently.
    rng = random.Random(0x4d555849)
    masks = {0,0x55555555,0xaaaaaaaa,0xffff,0xffff0000,0x80000001}
    masks.update(1 << i for i in range(32))
    masks.update(sum(1 << i for i in rng.sample(range(32),rng.randrange(17))) for _ in range(256))
    for mask in sorted(masks):
        work = bytearray(rng.randbytes(278))
        work[128:132] = mask.to_bytes(4,'little')
        count = receive_count(mask)
        packet = bytearray(work[128:132])
        for cell in range(32):
            packet += rng.randbytes(4) if mask >> cell & 1 else work[192+cell*2:194+cell*2]
        add(work,count,encode_row(packet,work[132:132+count]),f'parity-{mask:08x}')
    for mask in (0,1,2,0x55555555,0xaaaaaaaa,0x80000001):
        work = bytearray(rng.randbytes(278))
        work[128:132] = mask.to_bytes(4,'little')
        for count in (0,19,20,21,34,35,36,255):
            if count != receive_count(mask):
                add(work,count,b'',f'bad-count-{mask:08x}-{count}',False)
    for bits in range(17,33):
        mask = sum(1 << i for i in rng.sample(range(32),bits))
        work = bytearray(rng.randbytes(278))
        work[128:132] = mask.to_bytes(4,'little')
        add(work,receive_count(mask),b'',f'bad-mask-{bits}',False)
    rows = list(cases.items())[:args.limit] if args.limit else list(cases.items())
    digest = sha256()
    cycles = []
    rejected = 0
    a = lambda n: syms[n] & 65535
    lower = bytes(range(16))
    upper = bytes(range(16,32))
    with WorkEmulator(args.emulator,elf.with_suffix('.uze'),run) as emu:
        def stop(label):
            emu.command(f'RUN_TO {syms[label]//2}');emu.wait()
            assert emu.command('READ_REGS')['pc'] & 0x7fff == syms[label]//2
        stop('mux_interleave_ready')
        write_memory(emu,'SRAM',a('mux_interleave_guard_before'),lower)
        write_memory(emu,'SRAM',a('mux_interleave_guard_after'),upper)
        for index,((work,count),case) in enumerate(rows):
            stop('mux_interleave_run')
            write_memory(emu,'SRAM',a('mux_interleave_workspace'),work)
            write_memory(emu,'SRAM',a('mux_interleave_count'),bytes([count]))
            stop('spy_mux_interleave')
            emu.commands(f'WRITE_REG R{r} {(r*37+index*53) & 255}' for r in (*range(2,18),28,29))
            before = emu.command('READ_REGS')
            return_pc = int.from_bytes(emu.memory('SRAM',(before['sp']+1) & 4095,2),'big')
            emu.command(f'RUN_TO {return_pc}');emu.wait()
            after = emu.command('READ_REGS')
            assert all(before['regs'][r] == after['regs'][r] for r in (*range(1,18),28,29)),case['label']
            assert after['sp'] == before['sp']+2
            actual = emu.memory('SRAM',a('mux_interleave_workspace'),278)
            if case['valid']:
                assert after['regs'][24] == 0 and after['regs'][22] == 84
                assert actual == case['expected']+work[84:],case['label']
                cycles.append(after['cycle']-before['cycle'])
            else:
                assert after['regs'][24] == 1 and after['regs'][22] == 0
                assert actual == work,case['label']
                rejected += 1
            assert emu.memory('SRAM',a('mux_interleave_guard_before'),16) == lower
            assert emu.memory('SRAM',a('mux_interleave_guard_after'),16) == upper
            digest.update(work+bytes([count])+actual+bytes([after['regs'][24],after['regs'][22]]))
            stop('mux_interleave_done')
            if (index+1) % 500 == 0:
                print(f'PASS: {index+1} native interleaving cases',flush=True)
    assert hashes == {p:h(ROOT/p) for p in hashes} and h(audit_path) == audit_hash
    report = dict(passed=True,scope=__doc__,sources=hashes,host_plan_report_sha256=audit_hash,
        fixture_elf_sha256=h(elf),fixture_uze_sha256=h(elf.with_suffix('.uze')),
        cases=len(rows),accepted=len(rows)-rejected,rejected=rejected,checked_digest=digest.hexdigest(),
        native_cycles_min=min(cycles),native_cycles_max=max(cycles),coverage=coverage,
        covered_source_rows=sum(row['rows'] for row in coverage) if not args.limit else None,
        native_interleaver_implemented=True,native_cache_planner_implemented=False,
        production_deadline_qualified=False,gameplay_integrated=False)
    write_if_changed(directory/('quick-report.json' if args.limit else 'report.json'),json.dumps(report,indent=2)+'\n')
    print(f'PASS: {len(rows)} native interleaving cases, {rejected} rejected without scratch writes',flush=True)


if __name__ == '__main__':
    p = argparse.ArgumentParser(description=__doc__)
    for name in ('kernel','packrom','emulator'):
        p.add_argument('--'+name,required=True)
    p.add_argument('--avr-prefix',default='avr-')
    p.add_argument('--limit',type=int)
    main(p.parse_args())
