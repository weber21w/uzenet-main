#!/usr/bin/env python3
"""Bind native packet ownership, SPI byte integrity, cartridge and resident cost.

Row handoff is tested outside active scanout. This does not establish a whole
field receive schedule, final flash fit, gameplay or network integration.
"""
from hashlib import sha256
import json
from pathlib import Path
import re
import subprocess
from summarize_repeat_video import binary, symbols
from rom import ROOT, write_if_changed


def h(p):
    return sha256(Path(p).read_bytes()).hexdigest()


def instructions(native, resident, obj, names=None):
    """Check calls/branches, not just similarity after masking relocations."""
    ns, rs = symbols(native), symbols(resident)
    nt, rt = binary(native,'.text'), binary(resident,'.text')
    if names is None:
        names = tuple('spy_row_queue_'+name for name in ('init','slot','begin','publish','take'))
    sizes = {name:len(binary(obj,'.text.'+name)) for name in names}
    for syms in (ns,rs) if 'spy_row_queue_slot' in names else ():
        # The private slot helper intentionally has no exported symbol. Both
        # links must retain the object's exact init/slot/begin adjacency.
        syms['spy_row_queue_slot'] = syms['spy_row_queue_begin']-sizes['spy_row_queue_slot']
        assert syms['spy_row_queue_init']+sizes['spy_row_queue_init'] == syms['spy_row_queue_slot']
    proof = {}
    for name in names:
        section = '.text.'+name
        size = sizes[name]
        codes = [bytearray(text[syms[name]:syms[name]+size]) for text,syms in ((nt,ns),(rt,rs))]
        calls = branches = 0
        for line in subprocess.check_output(['avr-objdump','-r','-j',section,str(obj)],text=True).splitlines():
            if not re.match(r'^[0-9a-f]{8}\s+R_AVR_',line):
                continue
            offset,kind,value = line.split()
            offset = int(offset,16)
            target,_,addend = value.partition('+')
            target = target.removeprefix('.text.')
            addend = int(addend,16) if addend else 0
            assert target in (*names,'spy_spi_pipeline_read')
            for code,syms in zip(codes,(ns,rs)):
                opcode = int.from_bytes(code[offset:offset+2],'little')
                if kind == 'R_AVR_CALL':
                    assert opcode & 0xfe0e == 0x940e
                    address = int.from_bytes(code[offset+2:offset+4],'little') | ((opcode & 1) << 16) | ((opcode & 0x1f0) << 13)
                    assert address*2 == syms[target]+addend
                    code[offset:offset+4] = bytes.fromhex('0e940000')
                else:
                    if kind == 'R_AVR_13_PCREL':
                        assert opcode & 0xf000 == 0xc000
                        delta = opcode & 0xfff
                        if delta & 0x800:
                            delta -= 4096
                        mask = 0xf000
                    else:
                        assert kind == 'R_AVR_7_PCREL' and opcode & 0xfc00 in (0xf000,0xf400)
                        delta = (opcode >> 3) & 127
                        if delta & 64:
                            delta -= 128
                        mask = 0xfc07
                    assert syms[name]+offset+2+delta*2 == syms[target]+addend
                    code[offset:offset+2] = (opcode & mask).to_bytes(2,'little')
            calls += kind == 'R_AVR_CALL'
            branches += kind != 'R_AVR_CALL'
        assert len(codes[0]) == size and codes[0] == codes[1]
        proof[name] = dict(bytes=size,calls_verified=calls,branches_verified=branches,
                           normalized_instruction_sha256=sha256(codes[0]).hexdigest())
    return proof


def main():
    root = ROOT/'data/tests'
    path = root/'row-queue/report.json'
    test = json.loads(path.read_text())
    fill_path = root/'row-queue-fill/report.json'
    fill = json.loads(fill_path.read_text())
    raster_path = root/'row-queue-raster/report.json'
    raster = json.loads(raster_path.read_text())
    budget_path = root/'row-queue-resident-budget/report.json'
    budget = json.loads(budget_path.read_text())
    for report in (test,fill,raster,budget):
        assert report['passed'] and all(h(ROOT/p) == v for p,v in report['sources'].items())
    native = path.parent/'row-queue.elf'
    resident = budget_path.parent/'row-queue-resident-budget.elf'
    assert h(native) == test['fixture_elf_sha256'] and h(resident) == budget['fixture_elf_sha256']
    uze = native.with_suffix('.uze')
    assert h(uze) == h(path.parent/'run/fixture.uze') == test['fixture_uze_sha256']
    code = binary(native)
    raw = uze.read_bytes()
    assert raw[512:512+len(code)] == code
    assert raw[512+len(code):0xf200] == b'\xff'*(0xf200-512-len(code))
    assert raw[0xf200:] == (ROOT/'data/SpyVsSpy.dat').read_bytes()
    fill_elf = fill_path.parent/'row-queue-fill.elf'
    assert h(fill_elf) == fill['fixture_elf_sha256']
    fill_uze = fill_elf.with_suffix('.uze')
    assert h(fill_uze) == h(fill_path.parent/'run/fixture.uze') == fill['fixture_uze_sha256']
    fill_code = binary(fill_elf)
    fill_raw = fill_uze.read_bytes()
    assert fill_raw[512:512+len(fill_code)] == fill_code
    assert fill_raw[512+len(fill_code):0xf200] == b'\xff'*(0xf200-512-len(fill_code))
    assert fill_raw[0xf200:] == raw[0xf200:]
    assert fill['calls'] == len(fill['results']) == 746
    assert fill['budget_values'] == 256 and fill['remaining_values'] == 100
    assert fill['original_packet_cases'] == 69 and fill['original_fields'] == 23
    assert fill['displayed_and_ready_slots_preserved'] and fill['external_memory_unchanged']
    assert {r['budget'] for r in fill['results']} == set(range(256))
    assert set(range(1,101)) <= {r['remaining'] for r in fill['results']}
    for row in fill['results']:
        if row['cycles'] is not None and row['accepted_bytes']:
            assert row['cycles'] == 16*row['accepted_bytes']+65
    raster_elf = raster_path.parent/'row-queue-raster.elf'
    assert h(raster_elf) == raster['fixture_elf_sha256']
    raster_uze = raster_elf.with_suffix('.uze')
    assert h(raster_uze) == h(raster_path.parent/'run/fixture.uze') == raster['fixture_uze_sha256']
    raster_code = binary(raster_elf)
    raster_raw = raster_uze.read_bytes()
    assert raster_raw[512:512+len(raster_code)] == raster_code
    assert raster_raw[512+len(raster_code):0xf200] == b'\xff'*(0xf200-512-len(raster_code))
    assert raster_raw[0xf200:] == raw[0xf200:]
    assert raster['peek_inline_clocks'] == 15 and raster['commit_inline_clocks'] == 17
    assert raster['general_native_take_reference'] and raster['pixel_registers_and_receive_pointer_preserved']
    from check_row_queue_raster import states
    reachable = states()
    assert raster['reachable_ownership_states'] == len(reachable)
    assert raster['cases'] == len(raster['results']) == sum(1+int(s[4] == 1) for s in reachable)
    expected_cases = {(h,t,r,d,b,p) for h,t,r,d,b in reachable for p in ((False,True) if b == 1 else (False,))}
    assert {(r['head'],r['tail'],r['ready'],r['display'],r['busy'],r['publication_between_peek_commit'])
            for r in raster['results']} == expected_cases
    for row in raster['results']:
        assert row['peek_cycles'] == 19 and row['commit_cycles'] == 21
    assert not raster['pixel_instruction_placement_qualified']
    assert test['prefix_values'] == test['quota_values'] == 256
    assert test['partial_packet_boundaries'] == sum(n-1 for n in range(14,101,2)) == 2464
    assert test['native_rows'] == 5520 and len(test['fields']) == 23
    assert test['maximum_ready'] == 3 and test['display_ownership_verified']
    assert test['state_bytes'] == budget['queue_state_bytes'] == 13
    assert test['buffer_bytes'] == 384 and test['slot_bytes'] == 128 and test['slots'] == 3
    assert test['source_ram_bytes_preserved'] == 2048 and test['lut_bytes_preserved'] == 1025
    assert test['external_memory_unchanged'] and not test['active_raster_integrated']
    assert not budget['program_fits'] and budget['program_over_limit'] == budget['program_bytes']-61440
    assert budget['sram_delta'] == 13 and not budget['packaged']
    baseline_path = root/'spi-pipeline-resident-budget/report.json'
    assert h(baseline_path) == budget['baseline_report_sha256']
    baseline = json.loads(baseline_path.read_text())
    assert budget['program_delta'] == budget['program_bytes']-baseline['fixture_program_bytes']
    assert budget['preceding_roots_retained'] == baseline['roots']
    for record in budget['added_objects']:
        assert h(record['source']) == record['source_sha256'] and h(record['object']) == record['object_sha256']
        assert not int.from_bytes(Path(record['object']).read_bytes()[36:40],'little') & 0x80
    queue = next(row for row in budget['added_objects'] if Path(row['source']).name == 'row_queue.S')
    proof = instructions(native,resident,queue['object'])
    assert sum(v['bytes'] for v in proof.values()) == test['queue_program_bytes']
    fill_obj = next(row for row in budget['added_objects'] if Path(row['source']).name == 'row_queue_fill.S')
    fill_proof = instructions(fill_elf,resident,fill_obj['object'],('spy_row_queue_fill',))
    assert sum(v['bytes'] for v in proof.values())+sum(v['bytes'] for v in fill_proof.values()) == budget['program_delta']
    modern = budget['v2_only_cost_candidate']
    modern_elf = budget_path.parent/'row-queue-v2-cost.elf'
    assert h(modern_elf) == modern['elf_sha256'] and not modern['packaged']
    assert set(modern['removed_roots']) == {'spy_sparse_frame','spy_sparse_prefetch_read','spy_sparse_packet_read',
                                          'spy_sparse_schedule_load','spy_sparse_view_load'}
    modern_symbols = symbols(modern_elf)
    assert (set(baseline['roots'])-set(modern['removed_roots'])) | set(budget['queue_roots']) <= set(modern_symbols)
    assert not set(modern['removed_roots']) & set(modern_symbols)
    modern_sizes = {p[0]:int(p[1]) for line in subprocess.check_output(['avr-size','-A',str(modern_elf)],text=True).splitlines()
                    if len(p:=line.split()) == 3 and p[0].startswith('.')}
    assert modern_sizes['.text']+modern_sizes.get('.data',0) == modern['program_bytes'] == 59963
    assert modern['program_recovered'] == budget['program_bytes']-modern['program_bytes'] == 1822
    assert modern['remaining_before_missing_code'] == 61440-modern['program_bytes'] == 1477
    modern_proof = instructions(native,modern_elf,queue['object'])
    assert modern_proof == proof
    modern_fill_proof = instructions(fill_elf,modern_elf,fill_obj['object'],('spy_row_queue_fill',))
    assert modern_fill_proof == fill_proof
    parent_path = root/'spi-pipeline-summary.json'
    parent = json.loads(parent_path.read_text())
    assert parent['passed'] and parent['qualification_makefile_sha256'] == h(ROOT/'default/Makefile.packed')
    packed = json.loads((root/'packed-summary.json').read_text())
    for field in test['fields']:
        field_path = ROOT/field['source']
        assert field['rows'] == 240 and h(field_path) == packed['native_repeat_field_archives'][field['source']]
        assert sha256(field_path.read_bytes()[606:]).hexdigest() == field['packet_stream_sha256']
    current_path = root/'stream-runtime/current-binding.json'
    current = json.loads(current_path.read_text())
    assert current['passed'] and h(current_path) == parent['current_build_binding_sha256']
    assert h(ROOT/'default/SpyVsSpy.uze') == current['uze_sha256']
    result = dict(passed=True,scope=__doc__,test_report_sha256=h(path),fill_report_sha256=h(fill_path),
                  split_handoff_report_sha256=h(raster_path),budget_report_sha256=h(budget_path),
                  parent_transport_summary_sha256=h(parent_path),native_rows=5520,partial_packet_boundaries=2464,
                  prefix_values=256,quota_values=256,queue_state_bytes=13,slot_storage_bytes=384,
                  tested_resident_queue=proof,partial_program_bytes=budget['program_bytes'],
                  runtime_fill_calls=746,tested_resident_fill=fill_proof,runtime_fill_cycle_formula='16*N+65',
                  split_handoff_ownership_states=len(reachable),split_handoff_cases=raster['cases'],
                  split_peek_inline_clocks=15,split_commit_inline_clocks=17,split_handoff_not_in_resident_mode=True,
                  partial_program_over_limit=budget['program_over_limit'],
                  v2_only_candidate_program_bytes=modern['program_bytes'],
                  v2_only_candidate_remaining_before_missing_code=modern['remaining_before_missing_code'],
                  tested_v2_only_candidate_queue=modern_proof,
                  sram_before_final_services_and_stack=budget['sram_bytes_before_final_services_and_stack'],
                  current_build_binding_sha256=h(current_path),normal_uze_sha256=current['uze_sha256'],
                  qualification_makefile_sha256=h(ROOT/'default/Makefile.packed'),tool_sha256=h(Path(__file__)),
                  active_raster_integrated=False,full_field_streaming_implemented=False,
                  full_game_fit_qualified=False,gameplay_integrated=False,uzenet_implemented=False)
    write_if_changed(root/'row-queue-summary.json',json.dumps(result,indent=2)+'\n')
    print('PASS: native row ownership/SPI integrity, single-UZE fixture and resident queue cost')


if __name__ == '__main__':
    main()
