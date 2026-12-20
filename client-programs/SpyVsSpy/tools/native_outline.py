"""Conservative native AVR straight-line outlining (host build tool).

Only relocatable AVR assembly objects are inputs. Branch/skip/stack/IO
instructions and return-PC-sensitive helpers are boundaries. Timed objects
must be excluded by the caller. No original CPU opcode is interpreted.
"""
from collections import Counter, defaultdict
from dataclasses import dataclass
from hashlib import sha256
from pathlib import Path
import struct
import copy
import json


@dataclass
class Section:
    name: str
    kind: int
    flags: int
    address: int
    offset: int
    size: int
    link: int
    info: int
    alignment: int
    entry_size: int
    data: bytes


@dataclass
class Symbol:
    name: str
    value: int
    size: int
    info: int
    other: int
    section: int


@dataclass(frozen=True)
class Relocation:
    offset: int
    symbol: int
    kind: int
    addend: int


class Object:
    def __init__(self, path):
        self.path = Path(path).resolve()
        self.raw = self.path.read_bytes()
        assert self.raw[:7] == b'\x7fELF\x01\x01\x01', self.path
        self.header = list(struct.unpack_from('<16sHHIIIIIHHHHHH', self.raw))
        assert self.header[1:3] == [1, 83], ('Not an AVR relocatable object', self.path)
        offset, count, names_index = self.header[6], self.header[12], self.header[13]
        rows = [struct.unpack_from('<10I', self.raw, offset + 40 * i) for i in range(count)]
        names = self.raw[rows[names_index][4]:rows[names_index][4]+rows[names_index][5]]
        self.sections = []
        for row in rows:
            name = names[row[0]:].split(b'\0', 1)[0].decode()
            data = self.raw[row[4]:row[4]+row[5]] if row[1] != 8 else b''
            self.sections.append(Section(name, *row[1:], data))
        self.symbols = []
        self.symbol_section = next(i for i, s in enumerate(self.sections) if s.kind == 2)
        table = self.sections[self.symbol_section]
        names = self.sections[table.link].data
        for off in range(0, len(table.data), 16):
            name, value, size, info, other, section = struct.unpack_from('<IIIBBH', table.data, off)
            self.symbols.append(Symbol(names[name:].split(b'\0', 1)[0].decode(), value, size, info, other, section))
        self.relocations = defaultdict(list)
        for section in self.sections:
            if section.kind != 4: continue
            assert section.link == self.symbol_section and section.entry_size == 12
            for off in range(0, len(section.data), 12):
                where, info, addend = struct.unpack_from('<IIi', section.data, off)
                self.relocations[section.info].append(Relocation(where, info >> 8, info & 255, addend))
        self.targets = defaultdict(set)
        for symbol in self.symbols:
            if 0 < symbol.section < len(self.sections):
                self.targets[symbol.section].add(symbol.value)
        for source, relocations in self.relocations.items():
            if not self.sections[source].flags & 2: continue
            for relocation in relocations:
                symbol = self.symbols[relocation.symbol]
                if 0 < symbol.section < len(self.sections):
                    self.targets[symbol.section].add(symbol.value + relocation.addend)

    def relocation_key(self, relocation):
        symbol = self.symbols[relocation.symbol]
        # Private/section references cannot be shared between different objects.
        scope = str(self.path) if symbol.info >> 4 == 0 else ''
        return relocation.kind, scope, symbol.name, symbol.section if scope else 0, relocation.addend

    def instructions(self, index):
        section = self.sections[index]
        by_offset = defaultdict(list)
        for relocation in self.relocations[index]: by_offset[relocation.offset].append(relocation)
        excluded = set()
        for relocation in self.relocations[index]:
            symbol = self.symbols[relocation.symbol]
            if relocation.kind == 18 and symbol.name in ('spy_compact_data_read', 'spy_compact_data_write'):
                excluded.update(range(relocation.offset, relocation.offset + 6))
            if relocation.kind in (5, 24): excluded.update((relocation.offset, relocation.offset + 1))
        offset = 0
        after_skip = False
        while offset < len(section.data):
            word = int.from_bytes(section.data[offset:offset+2], 'little')
            length = 4 if word & 0xfe0c == 0x940c or word & 0xfe0f in (0x9000, 0x9200) else 2
            if offset in excluded:
                yield offset, 2, None
                offset += 2
                after_skip = False
                continue
            relocs = by_offset[offset]
            ordinary = (word == 0 or word & 0xfc00 in (0x0400, 0x0800, 0x0c00, 0x1400, 0x1800,
                0x1c00, 0x2000, 0x2400, 0x2800, 0x2c00, 0x9c00) or
                word & 0xf000 in (0x3000, 0x4000, 0x5000, 0x6000, 0x7000, 0xe000) or
                word & 0xff00 in (0x0100, 0x0200, 0x0300) or
                word & 0xfe0f in (0x9400, 0x9401, 0x9402, 0x9403, 0x9405, 0x9406, 0x9407, 0x940a,
                    0x9000, 0x9200, 0x900c, 0x900d, 0x900e, 0x920c, 0x920d, 0x920e,
                    0x9009, 0x900a, 0x9209, 0x920a, 0x9001, 0x9002, 0x9201, 0x9202, 0x9004, 0x9005) or
                word & 0xd000 == 0x8000 or word & 0xfe08 in (0xf800, 0xfa00) or word == 0x95c8)
            if word & 0xfe0e == 0x940e:
                ordinary = len(relocs) == 1 and relocs[0].kind == 18
                if ordinary:
                    name = self.symbols[relocs[0].symbol].name
                    ordinary = not (name.startswith(('spy_compact_source_', 'spy_compact_enter_',
                        'spy_compact_leave_', 'spy_compact_data_')) or name == 'spy_nmi_interrupt_8066')
            safe = ordinary and not after_skip and len(section.data) >= offset + length
            if any(k in excluded for k in range(offset, offset + length)): safe = False
            # Every relocation inside an eligible instruction must start at its
            # first word, as in the assembler's LDI/LDS/STS/CALL encoding.
            if any(by_offset[k] for k in range(offset + 1, offset + length)): safe = False
            key = (section.data[offset:offset+length], tuple(self.relocation_key(r) for r in relocs)) if safe else None
            yield offset, length, key
            after_skip = (word & 0xfc00 == 0x1000 or word & 0xfc00 == 0xfc00 or word & 0xff00 == 0x9900 or
                          word & 0xff00 == 0x9b00)
            offset += length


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
                    if size >= 10:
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


def write_object(obj, target):
    """Write ELF32 preserving original section indices, symbols and flags."""
    symbol_section = obj.sections[obj.symbol_section]
    strings = bytearray(obj.sections[symbol_section.link].data)
    symbols = bytearray()
    for symbol in obj.symbols:
        name = len(strings); strings.extend(symbol.name.encode() + b'\0')
        symbols.extend(struct.pack('<IIIBBH', name, symbol.value, symbol.size,
                                   symbol.info, symbol.other, symbol.section))
    obj.sections[symbol_section.link].data = bytes(strings)
    symbol_section.data = bytes(symbols)
    section_names = bytearray(b'\0')
    offsets = []
    for section in obj.sections:
        offsets.append(len(section_names)); section_names.extend(section.name.encode() + b'\0')
    obj.sections[obj.header[13]].data = bytes(section_names)
    raw = bytearray(52)
    rows = []
    for i, section in enumerate(obj.sections):
        if not i:
            rows.append((0,) * 10); continue
        alignment = max(1, section.alignment)
        raw.extend(bytes((-len(raw)) % alignment))
        offset = len(raw)
        if section.kind != 8:
            raw.extend(section.data); section.size = len(section.data)
        rows.append((offsets[i], section.kind, section.flags, section.address, offset, section.size,
                     section.link, section.info, section.alignment, section.entry_size))
    raw.extend(bytes((-len(raw)) % 4))
    header = list(obj.header); header[6] = len(raw); header[12] = len(obj.sections)
    for row in rows: raw.extend(struct.pack('<10I', *row))
    raw[:52] = struct.pack('<16sHHIIIIIHHHHHH', *header)
    Path(target).write_bytes(raw)


def outline(paths, directory, max_instructions=12):
    directory = Path(directory).resolve(); directory.mkdir(parents=True, exist_ok=True)
    original = [Object(path) for path in paths]
    objects = copy.deepcopy(original)
    choices = select(original, max_instructions)
    replacements = defaultdict(list)
    helpers = []
    for number, choice in enumerate(choices):
        name = f'spy_native_outline_{number}'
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
        helpers=helpers, objects=records, saving_before_relaxation=sum(h['saving_before_relaxation'] for h in helpers),
        return_pc_sensitive_calls_excluded=True, branches_stack_io_excluded=True,
        runtime_incoming_targets_preserved=True, debug_input_objects_preserved=True,
        added_call_stack_bytes=2, execution_verified=False)
    (directory / 'manifest.json').write_text(json.dumps(report, indent=2) + '\n')
    return outputs, report


if __name__ == '__main__':
    import argparse
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--output'); p.add_argument('objects', nargs='+'); args = p.parse_args()
    if args.output:
        outputs, report = outline(args.objects, args.output)
        print(json.dumps(dict(objects=len(outputs), helpers=len(report['helpers']),
            saving_before_relaxation=report['saving_before_relaxation']), indent=2))
    else:
        objects = [Object(p) for p in args.objects]
        rows = select(objects)
        print(json.dumps(dict(objects=len(objects), helpers=len(rows), sites=sum(len(r['locations']) for r in rows),
            saving_before_relaxation=sum(r['saving_before_relaxation'] for r in rows)), indent=2))
