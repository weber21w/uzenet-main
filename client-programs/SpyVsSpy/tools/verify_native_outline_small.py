#!/usr/bin/env python3
"""Verify short-sequence native outlining, including address relocations.

Checks all allocated bytes, symbol locations, runtime relocations and helper
instructions. Normal native CALL semantics are assumed: extra stack/return PC
bytes are not data inputs. Hardware IRQs, stack bounds and timing need their
own tests. This is a build transformation check, not a 6502 interpreter.
"""
import argparse
from hashlib import sha256
import json
from pathlib import Path
import re
import subprocess
from native_outline import Object


def h(path): return sha256(Path(path).read_bytes()).hexdigest()


def verify(path, avr_prefix='avr-'):
    path = Path(path).resolve(); manifest = json.loads(path.read_text())
    assert manifest.get('lds_sts_address_relocations')
    assert manifest['extension_sha256'] == h(Path(__file__).with_name('native_outline_extended.py'))
    assert h(Path(__file__).with_name('native_outline_small.py')) == manifest['tool_sha256']
    assert manifest['parent_tool_sha256'] == h(Path(__file__).with_name('native_outline.py'))
    old = []; new = []
    for record in manifest['objects']:
        assert h(record['source']) == record['source_sha256']
        assert h(record['output']) == record['output_sha256']
        old.append(Object(record['source'])); new.append(Object(record['output']))
    replacements = {}
    for number, record in enumerate(manifest['objects']):
        for name, spans in record['replacements'].items():
            index = next(i for i, s in enumerate(old[number].sections) if s.name == name)
            replacements[number, index] = spans
    def mapped(number, section, value):
        delta = 0
        for begin, end, _ in replacements.get((number, section), ()):
            if value <= begin: break
            assert value >= end, ('Interior runtime entry', number, section, value)
            delta += end-begin-4
        return value-delta
    definitions = {s.name:(n,s) for n,o in enumerate(old) for s in o.symbols
                   if s.info >> 4 and 0 < s.section < len(o.sections)}
    def canonical(number, relocation, *, original=False):
        obj = old[number] if original else new[number]
        symbol = obj.symbols[relocation.symbol]
        addend = relocation.addend
        if symbol.info >> 4:
            if original and symbol.name in definitions:
                owner, definition = definitions[symbol.name]
                # Reject cross-object interior code pointers until the writer
                # explicitly supports remapping them. Current inputs use none.
                if symbol.section == 0 and addend and old[owner].sections[definition.section].flags & 4:
                    raise AssertionError(('Unsupported external interior code pointer', symbol.name, addend))
            if original and 0 < symbol.section < len(obj.sections) and obj.sections[symbol.section].flags & 2:
                addend = mapped(number,symbol.section,symbol.value+addend)-mapped(number,symbol.section,symbol.value)
            return relocation.kind, 'global', symbol.name, addend
        value = symbol.value + addend
        if original and 0 < symbol.section < len(obj.sections) and obj.sections[symbol.section].flags & 2:
            value = mapped(number, symbol.section, value)
        return relocation.kind, number, symbol.section, value
    helper_by_name = {r['name']:r for r in manifest['helpers']}
    allowed = set('adc add adiw and andi asr bld bst call clr com cp cpc cpi dec eor fmul fmuls fmulsu '
        'inc ld ldd ldi lds lpm lsl lsr mov movw mul muls mulsu neg nop or ori rol ror sbc sbci sbiw '
        'ser st std sts sub subi swap tst'.split())
    helper_instructions = 0
    for number, obj in enumerate(new):
        dump = subprocess.check_output([avr_prefix+'objdump', '-dz', str(obj.path)], text=True)
        current = None; ops = []
        for line in dump.splitlines() + ['Disassembly of section sentinel:']:
            match = re.match(r'Disassembly of section (.+):', line)
            if match:
                if current in helper_by_name:
                    assert ops and ops[-1][1] == 'ret'
                    assert all(op in allowed for _,op,_ in ops[:-1]), (current,ops)
                    helper_instructions += len(ops)
                    section_index = helper_by_name[current]['section']
                    relocated = {r.offset for r in obj.relocations[section_index]}
                    raw = obj.sections[section_index].data
                    for where, op, size in ops[:-1]:
                        if op in ('lds','sts') and where not in relocated and where+2 not in relocated:
                            assert int.from_bytes(raw[where+2:where+4],'little') >= 0x100, (current,'IO access')
                    assert sum(size for _,_,size in ops) == len(raw), (current,'Instruction boundaries')
                current = match[1].removeprefix('.text.'); ops = []; continue
            if current not in helper_by_name: continue
            match = re.match(r'\s*([0-9a-f]+):\s+((?:[0-9a-f]{2} )+)\s*([a-z.]+)\b', line)
            if match: ops.append((int(match[1],16),match[3],len(match[2].split())))
    bytes_checked = sites_checked = relocations_checked = 0
    for number, before in enumerate(old):
        after = new[number]
        for index, section in enumerate(before.sections):
            if not section.flags & 2: continue
            assert after.sections[index].name == section.name
            if section.kind == 8:
                assert after.sections[index].size == section.size; continue
            spans = replacements.get((number,index),())
            source_cursor = output_cursor = 0; expanded = bytearray(); actual_relocs = []
            for begin,end,_ in spans:
                size = begin-source_cursor
                expanded.extend(after.sections[index].data[output_cursor:output_cursor+size])
                output_cursor += size
                call = next(r for r in after.relocations[index] if r.offset == output_cursor)
                assert call.kind == 18 and call.addend == 0
                name = after.symbols[call.symbol].name; helper = helper_by_name[name]
                owner, helper_index = helper['owner'], helper['section']
                raw = new[owner].sections[helper_index].data
                assert raw[-2:] == b'\x08\x95' and raw[:-2] == section.data[begin:end]
                expanded.extend(raw[:-2])
                for r in new[owner].relocations[helper_index]:
                    actual_relocs.append((begin+r.offset,canonical(owner,r)))
                source_cursor = end; output_cursor += 4; sites_checked += 1
            expanded.extend(after.sections[index].data[output_cursor:])
            assert bytes(expanded) == section.data, (before.path.name,section.name,'Expanded bytes')
            bytes_checked += len(expanded)
            introduced = {mapped(number,index,begin) for begin,_,_ in spans}
            for r in after.relocations[index]:
                if r.offset in introduced: continue
                # Invert the piecewise offset map at retained instruction/data bytes.
                original_offset = r.offset
                for begin,end,_ in spans:
                    if r.offset < mapped(number,index,begin)+4: break
                    original_offset += end-begin-4
                actual_relocs.append((original_offset,canonical(number,r)))
            expected = [(r.offset,canonical(number,r,original=True)) for r in before.relocations[index]]
            assert sorted(expected) == sorted(actual_relocs), (before.path.name,section.name,'Relocations')
            relocations_checked += len(expected)
        for index,symbol in enumerate(before.symbols):
            if 0 < symbol.section < len(before.sections) and before.sections[symbol.section].flags & 2:
                assert after.symbols[index].value == mapped(number,symbol.section,symbol.value)
                if symbol.size:
                    assert after.symbols[index].size == mapped(number,symbol.section,symbol.value+symbol.size)-mapped(number,symbol.section,symbol.value)
    report = dict(passed=True,scope=__doc__,manifest_sha256=h(path),tool_sha256=h(Path(__file__)),
        objects=len(old), helpers=len(manifest['helpers']), sites=sites_checked,
        allocated_bytes_expanded=bytes_checked, runtime_relocations_checked=relocations_checked,
        helper_instructions_disassembled=helper_instructions, added_stack_bytes_per_active_helper=2,
        hardware_irq_qualified=False, complete_stack_bound_qualified=False, production_timing_qualified=False)
    path.with_name('verification.json').write_text(json.dumps(report,indent=2)+'\n')
    print(f'PASS: {sites_checked} native sites expand to {bytes_checked} exact bytes/{relocations_checked} relocations')
    return report


if __name__ == '__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('manifest');p.add_argument('--avr-prefix',default='avr-')
    args=p.parse_args();verify(args.manifest,args.avr_prefix)
