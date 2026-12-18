#!/usr/bin/env python3
"""Bind $856F direct-call effects to its native wrapper and resident cost links.

No original reachable caller is known. Source flags, source-clock scheduling,
backend failure injection and gameplay integration are not qualified here.
"""
from hashlib import sha256
import json
from pathlib import Path
import struct
import zlib
from rom import ROOT,Rom,source_rom,write_if_changed
from summarize_repeat_video import binary,symbols
from summarize_queue_video import raster_instructions


def h(path):
    return sha256(Path(path).read_bytes()).hexdigest()


def main():
    root = ROOT/'data/tests'
    path = root/'inventory-all/report.json'
    report = json.loads(path.read_text())
    rom = Rom.read(source_rom())
    assert report['passed'] and report['rom_sha256'] == rom.digest
    assert all(h(ROOT/p) == v for p,v in report['sources'].items())
    assert report['cases'] == len(report['results']) == 452
    assert report['bytes_compared_per_case'] == 3972 and report['excluded_source_stack'] == '$0160..$01FF'
    assert report['call_saved_abi_kinds_checked'] == [0]
    assert report['renderer_sram_outside_working_set_preserved']
    assert {r['name'] for r in report['results'] if r['name'].startswith('returned-x-')} == {
        'returned-x-'+str(x) for x in range(256)}
    items = (0,1,2,3,4,5,6,7,8,11,12,13,14,255)
    assert {r['name'] for r in report['results'] if r['name'].startswith('items-')} == {
        f'items-{a}-{b}' for a in items for b in items}
    native = path.parent/'inventory-all.elf'
    assert h(native) == report['fixture_elf_sha256']
    raw,code = native.with_suffix('.uze').read_bytes(),binary(native)
    size = struct.unpack_from('<I',raw,8)[0]
    assert size == len(code) <= 61440 and raw[512:512+size] == code
    assert struct.unpack_from('<I',raw,334)[0] == zlib.crc32(code)
    assert raw[512+size:0xf200] == b'\xff'*(0xf200-512-size)
    assert raw[0xf200:] == (ROOT/'data/SpyVsSpy.dat').read_bytes()
    assert struct.unpack_from('<I',raw,405)[0] == len(raw)-0xf200
    assert h(native.with_suffix('.uze')) == h(path.parent/'emulator/fixture.uze')
    entries = json.loads((ROOT/'analysis/entries.json').read_text())
    entry, = [r for r in entries if r['address'] == '856F']
    assert entry['verification_report_sha256'] == h(path)
    assert entry['native_source_sha256'] == h(ROOT/entry['native_source'])
    assert rom.prg[0x56f:0x57e] == bytes.fromhex('8a 48 a2 00 20 ae 85 a2 20 20 ae 85 68 aa 60')
    coverage = json.loads((ROOT/'data/analysis/coverage.json').read_text())
    assert entry in coverage['entry_evidence']
    assert coverage['reachable_code_bytes'] == 19215 and coverage['unresolved_bytes'] == 60
    assert (ROOT/'default/obj/rebuilt.prg').read_bytes() == rom.prg
    budget_path = root/'queue-video-resident-budget/report.json'
    budget = json.loads(budget_path.read_text())
    assert budget['passed'] and budget['new_original_entry'] == '856F'
    assert all(h(ROOT/p) == v for p,v in budget['sources'].items())
    proofs = {}
    for candidate in budget['candidates']:
        resident = root/candidate['name']/(candidate['name']+'.elf')
        assert h(resident) == candidate['elf_sha256']
        assert 'spy_inventory_discard_both_856f' in candidate['roots']
        record, = [r for r in candidate['relaxation']['objects'] if Path(r['source']).name == 'inventory_all.S']
        assert h(record['source']) == record['source_sha256'] and h(record['object']) == record['object_sha256']
        assert 'spy_inventory_discard_both_856f' in symbols(resident)
        proofs[candidate['name']] = raster_instructions(native,resident,record['object'],
            ('spy_inventory_discard_both_856f',),False)
    assert len({json.dumps(p,sort_keys=True) for p in proofs.values()}) == 1
    result = dict(passed=True,scope=__doc__,source_address='856F',source_bytes=15,cases=452,
        original_native_byte_comparisons=452*3972,returned_a_cases=452,incoming_x_values=256,
        report_sha256=h(path),tool_sha256=h(Path(__file__)),entry_registry_sha256=h(ROOT/'analysis/entries.json'),
        qualification_makefile_sha256=h(ROOT/'default/Makefile.packed'),
        resident_budget_report_sha256=h(budget_path),native_elf_sha256=h(native),
        tested_resident_wrapper_instructions=proofs,original_known_reachable_caller=False,
        remaining_unresolved_prg_bytes=60,source_clock_qualified=False,source_flags_qualified=False,
        backend_failures_qualified=False,gameplay_integrated=False)
    write_if_changed(root/'inventory-all-summary.json',json.dumps(result,indent=2)+'\n')
    print('PASS: $856F original/native effects, returned A, resident wrapper instructions and byte-perfect classification; no caller inferred')


if __name__ == '__main__':
    main()
