"""Shrink native BRcc-over-RJMP pairs to an inverted local BRcc.

Only same-section signed-seven-bit targets are admitted. Timed sources must be
excluded by the caller. Each path becomes one AVR clock shorter; flags, GPRs
and stack are unchanged. This does not account for original source work time.
"""
from collections import defaultdict
from hashlib import sha256
import json
from pathlib import Path
import struct
from native_edits import rewrite
from native_outline import Object, Relocation


def h(path): return sha256(Path(path).read_bytes()).hexdigest()


def sites(objects, selected):
    found = []
    for number, obj in enumerate(objects):
        if str(obj.path) not in selected: continue
        for index, section in enumerate(obj.sections):
            if not section.flags&4: continue
            relocs = defaultdict(list)
            excluded = set()
            for r in obj.relocations[index]:
                relocs[r.offset].append(r)
                if r.kind == 18 and obj.symbols[r.symbol].name in ('spy_compact_data_read', 'spy_compact_data_write'):
                    excluded.update(range(r.offset, r.offset+6))
            previous_skip = False
            for offset, length, _ in obj.instructions(index):
                word = int.from_bytes(section.data[offset:offset+2], 'little')
                skip = word&0xfc00 in (0x1000, 0xfc00) or word&0xff00 in (0x9900, 0x9b00)
                blocked = previous_skip; previous_skip = skip
                if blocked or offset in excluded or offset+2 in excluded: continue
                if length != 2 or word&0xfc00 not in (0xf000, 0xf400): continue
                if offset+4 > len(section.data) or offset+2 in obj.targets[index]: continue
                jump = int.from_bytes(section.data[offset+2:offset+4], 'little')
                if jump&0xf000 != 0xc000: continue
                if any(relocs[p] for p in (offset+1, offset+3)): continue
                if len(relocs[offset]) != 1 or len(relocs[offset+2]) != 1: continue
                branch, target = relocs[offset][0], relocs[offset+2][0]
                if branch.kind != 2 or target.kind != 3: continue
                bs, ts = obj.symbols[branch.symbol], obj.symbols[target.symbol]
                if bs.section != index or bs.value+branch.addend != offset+4 or ts.section != index: continue
                address = ts.value+target.addend
                delta = address-(offset+2)
                if delta&1 or not -128 <= delta <= 126: continue
                if offset < address < offset+4: continue
                found.append(dict(object=number, section=index, begin=offset, end=offset+4,
                    condition_word=word, target=address, symbol=target.symbol, addend=target.addend))
    return found


def shorten(paths, selected, directory):
    directory = Path(directory).resolve(); directory.mkdir(parents=True, exist_ok=True)
    objects = [Object(p) for p in paths]; selected = sorted(str(Path(p).resolve()) for p in selected)
    calculated = sites(objects, set(selected)); edits = defaultdict(list)
    for site in calculated:
        word = (site['condition_word']&0xfc07)^0x0400
        edits[site['object'], site['section']].append((site['begin'], site['end'],
            struct.pack('<H', word), [Relocation(0, site['symbol'], 2, site['addend'])]))
    outputs = rewrite(objects, edits, directory/'obj')
    report = dict(tool_sha256=h(__file__), rewrite_tool_sha256=h(Path(__file__).with_name('native_edits.py')),
        selected=selected, sites=calculated, saving_before_relaxation=2*len(calculated),
        objects=[dict(source=str(o.path), source_sha256=h(o.path), output=p, output_sha256=h(p))
            for o, p in zip(objects, outputs)], added_stack_bytes=0,
        cycles_removed_on_each_path=1, production_timing_qualified=False)
    (directory/'manifest.json').write_text(json.dumps(report, indent=2)+'\n')
    return outputs, report


def verify(path):
    """Check exhaustive flag outcomes, target remapping and all retained code."""
    path = Path(path).resolve(); manifest = json.loads(path.read_text())
    assert manifest['tool_sha256'] == h(__file__)
    assert manifest['rewrite_tool_sha256'] == h(Path(__file__).with_name('native_edits.py'))
    before = []; after = []
    for record in manifest['objects']:
        assert h(record['source']) == record['source_sha256'] and h(record['output']) == record['output_sha256']
        before.append(Object(record['source'])); after.append(Object(record['output']))
    spans = defaultdict(list)
    for site in manifest['sites']: spans[site['object'], site['section']].append(site)
    for rows in spans.values(): rows.sort(key=lambda s: s['begin'])
    def mapped(number, index, value):
        delta = 0
        for site in spans.get((number, index), ()):
            if value <= site['begin']: break
            assert value >= site['end'], ('Interior runtime target', number, index, value)
            delta += 2
        return value-delta
    definitions = {s.name: (n, s) for n, o in enumerate(before) for s in o.symbols
        if s.info>>4 and 0 < s.section < len(o.sections)}
    def canonical(number, r, original=False):
        obj = before[number] if original else after[number]; s = obj.symbols[r.symbol]; addend = r.addend
        if s.info>>4:
            if original and 0 < s.section < len(obj.sections) and obj.sections[s.section].flags&2:
                addend = mapped(number, s.section, s.value+addend)-mapped(number, s.section, s.value)
            elif original and s.section == 0 and s.name in definitions:
                owner, d = definitions[s.name]
                addend = mapped(owner, d.section, d.value+addend)-mapped(owner, d.section, d.value)
            return r.kind, 'global', s.name, addend
        value = s.value+addend
        if original and 0 < s.section < len(obj.sections) and obj.sections[s.section].flags&2:
            value = mapped(number, s.section, value)
        return r.kind, number, s.section, value
    checked = kept = outcomes = 0
    for number, old in enumerate(before):
        new = after[number]
        for index, section in enumerate(old.sections):
            if not section.flags&2: continue
            if section.kind == 8:
                assert section.size == new.sections[index].size; continue
            rows = spans.get((number, index), ()); cursor = 0; expanded = bytearray(); inserted = set()
            for site in rows:
                begin, end = site['begin'], site['end']; where = mapped(number, index, begin)
                expanded.extend(new.sections[index].data[cursor:where])
                original_word, jump = struct.unpack('<HH', section.data[begin:end])
                replacement = int.from_bytes(new.sections[index].data[where:where+2], 'little')
                assert original_word&0xfc00 in (0xf000, 0xf400) and jump&0xf000 == 0xc000
                assert replacement&0xfc00 in (0xf000, 0xf400)
                assert replacement&7 == original_word&7
                assert (replacement^original_word)&0x0400
                old_relocs = [r for r in old.relocations[index] if begin <= r.offset < end]
                new_relocs = [r for r in new.relocations[index] if where <= r.offset < where+2]
                assert len(old_relocs) == 2 and len(new_relocs) == 1
                br, jr = sorted(old_relocs, key=lambda r: r.offset); nr = new_relocs[0]
                assert (br.offset, br.kind, jr.offset, jr.kind, nr.offset, nr.kind) == (begin, 2, begin+2, 3, where, 2)
                bs, js, ns = old.symbols[br.symbol], old.symbols[jr.symbol], new.symbols[nr.symbol]
                assert bs.section == js.section == ns.section == index
                assert bs.value+br.addend == end
                target = mapped(number, index, js.value+jr.addend)
                assert ns.value+nr.addend == target
                delta = target-(where+2); assert delta%2 == 0 and -128 <= delta <= 126
                # Interpret the two actual AVR branch predicates for every SREG.
                # Branches/RJMP have no GPR/SREG/stack writes; only PC differs.
                for flags in range(256):
                    bit = (flags>>(original_word&7))&1
                    old_pc = mapped(number, index, end) if bit == (0 if original_word&0x0400 else 1) else target
                    bit = (flags>>(replacement&7))&1
                    new_pc = target if bit == (0 if replacement&0x0400 else 1) else where+2
                    assert old_pc == new_pc, (number, index, begin, flags)
                    outcomes += 1
                assert begin+2 not in old.targets[index]
                previous = [p for p in old.instructions(index) if p[0]+p[1] == begin]
                if previous:
                    pw = int.from_bytes(section.data[previous[0][0]:previous[0][0]+2], 'little')
                    assert pw&0xfc00 not in (0x1000, 0xfc00) and pw&0xff00 not in (0x9900, 0x9b00)
                inserted.add(where); expanded.extend(section.data[begin:end]); cursor = where+2; checked += 1
            expanded.extend(new.sections[index].data[cursor:]); assert bytes(expanded) == section.data
            expected = [(mapped(number, index, r.offset), canonical(number, r, True)) for r in old.relocations[index]
                if not any(s['begin'] <= r.offset < s['end'] for s in rows)]
            actual = [(r.offset, canonical(number, r)) for r in new.relocations[index] if r.offset not in inserted]
            assert sorted(expected) == sorted(actual), (number, index, 'Retained relocations')
            kept += len(expected)
        for i, s in enumerate(old.symbols):
            if 0 < s.section < len(old.sections) and old.sections[s.section].flags&2:
                assert new.symbols[i].value == mapped(number, s.section, s.value)
                if s.size: assert new.symbols[i].size == mapped(number, s.section, s.value+s.size)-mapped(number, s.section, s.value)
    report = dict(passed=True, tool_sha256=h(__file__), manifest_sha256=h(path),
        branch_pairs=checked, exhaustive_sreg_outcomes=outcomes, retained_relocations_checked=kept,
        added_stack_bytes=0, production_timing_qualified=False)
    path.with_name('verification.json').write_text(json.dumps(report, indent=2)+'\n')
    print(f'PASS: {checked} short branches, {outcomes} SREG outcomes, {kept} retained relocations', flush=True)
    return report


if __name__ == '__main__':
    import argparse
    p = argparse.ArgumentParser(description=__doc__); p.add_argument('manifest'); verify(p.parse_args().manifest)
