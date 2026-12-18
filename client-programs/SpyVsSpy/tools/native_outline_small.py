"""Share short repeated native sequences using six-byte minimum candidates.

The object rewrite follows native_outline.outline; selection and object I/O
remain shared with that unchanged implementation. LDS/STS address operands use
the checked extension. Timed sources and compact PC-reading helpers remain
excluded. Every active helper adds a two-byte return PC and native call cycles.
"""
from collections import defaultdict
import copy
from hashlib import sha256
import json
from pathlib import Path
import struct
from native_outline import Symbol, Relocation, Section, write_object
from native_outline_extended import Object


def candidates(objects, max_instructions=12):
    result = defaultdict(list)
    for number, obj in enumerate(objects):
        for index, section in enumerate(obj.sections):
            if not section.name.startswith('.text') or section.kind != 1 or not section.flags & 4: continue
            instructions = list(obj.instructions(index))
            targets = obj.targets[index]
            for first, (start, _, token) in enumerate(instructions):
                if token is None: continue
                keys = []
                for j in range(first, min(len(instructions), first + max_instructions)):
                    offset, length, token = instructions[j]
                    if token is None or j > first and offset in targets: break
                    keys.append(token)
                    size = offset + length - start
                    if size >= 6:
                        result[tuple(keys)].append((number, index, start, size))
    return result


def select(objects, max_instructions=12):
    occupied = defaultdict(set)
    choices = []
    pool = candidates(objects, max_instructions)
    # A stable greedy pass considers the largest potential savings first, then
    # recomputes nonoverlapping occurrences before committing each outline.
    order = sorted(pool, key=lambda k: (-(pool[k][0][3]-4)*len(pool[k])+pool[k][0][3]+2, repr(k)))
    for key in order:
        locations = []
        trial = defaultdict(set)
        for number, index, start, size in pool[key]:
            span = set(range(start, start + size))
            if span & (occupied[number, index] | trial[number, index]): continue
            locations.append((number, index, start, size));trial[number, index].update(span)
        if not locations: continue
        size = locations[0][3]
        saving = (size - 4) * len(locations) - size - 2
        if saving <= 0: continue
        for (number, index), span in trial.items(): occupied[number, index].update(span)
        choices.append(dict(key=key, locations=locations, saving_before_relaxation=saving))
    return choices


def outline(paths, directory, max_instructions=12):
    directory = Path(directory).resolve(); directory.mkdir(parents=True, exist_ok=True)
    original = [Object(path) for path in paths]
    objects = copy.deepcopy(original)
    assert not any(s.name.startswith('spy_native_late_outline_small_') for o in original for s in o.symbols)
    choices = select(original, max_instructions)
    replacements = defaultdict(list)
    helpers = []
    for number, choice in enumerate(choices):
        name = f'spy_native_late_outline_small_{number}'
        owner, index, start, size = choice['locations'][0]
        helper_index = len(objects[owner].sections)
        data = original[owner].sections[index].data[start:start+size]
        objects[owner].sections.append(Section('.text.' + name, 1, 6, 0, 0,
            size + 2, 0, 0, 1, 0, data + b'\x08\x95'))
        copies = {}
        for target, target_section, target_start, target_size in choice['locations']:
            assert target_size == size
            # The selection key binds complete bytes and relocation expressions.
            assert original[target].sections[target_section].data[target_start:target_start+size] == data
            if target not in copies:
                copies[target] = len(objects[target].symbols)
                objects[target].symbols.append(Symbol(name, 0, size + 2 if target == owner else 0,
                    0x12, 0, helper_index if target == owner else 0))
            replacements[target, target_section].append((target_start, target_start+size, copies[target]))
        relocs = [Relocation(r.offset-start, r.symbol, r.kind, r.addend)
                  for r in original[owner].relocations[index] if start <= r.offset < start+size]
        objects[owner].relocations[helper_index] = relocs
        helpers.append(dict(name=name, owner=owner, section=helper_index,
            original_bytes=data.hex(), locations=choice['locations'],
            original_relocations=[dict(offset=r.offset, symbol=original[owner].symbols[r.symbol].name,
                kind=r.kind, addend=r.addend) for r in relocs],
            saving_before_relaxation=choice['saving_before_relaxation']))
    for spans in replacements.values(): spans.sort()

    def mapped(number, section, offset):
        delta = 0
        for begin, end, _ in replacements[number, section]:
            if offset <= begin: break
            assert offset >= end, ('Runtime target inside outlined sequence', number, section, offset, begin, end)
            delta += end - begin - 4
        return offset - delta

    for number, (old, obj) in enumerate(zip(original, objects)):
        for index, section in enumerate(old.sections):
            spans = replacements[number, index]
            if spans:
                data = bytearray(); previous = 0; relocs = []
                for begin, end, symbol in spans:
                    data.extend(section.data[previous:begin])
                    relocs.append(Relocation(len(data), symbol, 18, 0))
                    data.extend(b'\x0e\x94\x00\x00'); previous = end
                data.extend(section.data[previous:])
                for relocation in old.relocations[index]:
                    if any(begin <= relocation.offset < end for begin, end, _ in spans): continue
                    relocs.append(Relocation(mapped(number, index, relocation.offset),
                        relocation.symbol, relocation.kind, relocation.addend))
                obj.sections[index].data = bytes(data); obj.relocations[index] = relocs
        # Debug line addresses point inside ordinary instructions, but are not
        # runtime entries. Keep the original debug ELF and an explicit mapping
        # manifest; empty these non-runtime sections in the optimized object.
        for index, section in enumerate(obj.sections):
            if section.name.startswith(('.debug', '.stab', '.zdebug')):
                section.data = b''; obj.relocations[index] = []
        for index, symbol in enumerate(old.symbols):
            if 0 < symbol.section < len(old.sections) and old.sections[symbol.section].flags & 2:
                value = mapped(number, symbol.section, symbol.value)
                objects[number].symbols[index].value = value
                if symbol.size:
                    objects[number].symbols[index].size = mapped(number, symbol.section, symbol.value+symbol.size)-value
        for source, relocs in list(obj.relocations.items()):
            if source >= len(obj.sections) or not obj.sections[source].flags & 2:
                obj.relocations[source] = []; continue
            adjusted = []
            for relocation in relocs:
                assert relocation.kind in (2, 3, 4, 5, 6, 7, 18), ('Unqualified relocation', relocation)
                addend = relocation.addend
                if relocation.symbol < len(old.symbols):
                    symbol = old.symbols[relocation.symbol]
                    if 0 < symbol.section < len(old.sections) and old.sections[symbol.section].flags & 2:
                        addend = mapped(number, symbol.section, symbol.value+addend) - obj.symbols[relocation.symbol].value
                adjusted.append(Relocation(relocation.offset, relocation.symbol, relocation.kind, addend))
            obj.relocations[source] = adjusted
        # Rebuild existing relocation sections and add one for each new helper.
        present = set()
        for section in obj.sections:
            if section.kind != 4: continue
            present.add(section.info)
            section.data = b''.join(struct.pack('<IIi', r.offset, (r.symbol << 8) | r.kind, r.addend)
                                    for r in obj.relocations[section.info])
        for index, relocs in list(obj.relocations.items()):
            if index in present or not relocs: continue
            data = b''.join(struct.pack('<IIi', r.offset, (r.symbol << 8) | r.kind, r.addend) for r in relocs)
            obj.sections.append(Section('.rela' + obj.sections[index].name, 4, 0x40, 0, 0, len(data),
                obj.symbol_section, index, 4, 12, data))
    outputs = []; records = []
    for number, (old, obj) in enumerate(zip(original, objects)):
        target = directory / (str(number) + '-' + old.path.name)
        write_object(obj, target)
        # Parse the written ELF again; section/symbol/relocation reconstruction
        # is independently checked before a linker or emulator consumes it.
        checked = Object(target)
        assert len(checked.symbols) == len(obj.symbols)
        assert all(a.data == b.data for a, b in zip(checked.sections, obj.sections))
        outputs.append(str(target))
        records.append(dict(source=str(old.path), source_sha256=sha256(old.raw).hexdigest(),
            output=str(target), output_sha256=sha256(target.read_bytes()).hexdigest(),
            replacements={old.sections[i].name:spans for (n,i),spans in replacements.items() if n == number and spans}))
    report = dict(scope=__doc__, tool_sha256=sha256(Path(__file__).read_bytes()).hexdigest(),
        lds_sts_address_relocations=True,
        extension_sha256=sha256(Path(__file__).with_name('native_outline_extended.py').read_bytes()).hexdigest(),
        parent_tool_sha256=sha256(Path(__file__).with_name('native_outline.py').read_bytes()).hexdigest(),
        helpers=helpers, objects=records, saving_before_relaxation=sum(h['saving_before_relaxation'] for h in helpers),
        return_pc_sensitive_calls_excluded=True, branches_stack_io_excluded=True,
        runtime_incoming_targets_preserved=True, debug_input_objects_preserved=True,
        added_call_stack_bytes=2, execution_verified=False)
    (directory / 'manifest.json').write_text(json.dumps(report, indent=2) + '\n')
    return outputs, report

