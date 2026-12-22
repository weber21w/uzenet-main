"""Emit linked AVR data from the generated title and sprite-bank tables."""
import re


def emit_assets(header):
    sections = []
    for name, value in re.findall(r'^#define (\w+) (\([^\n]+\))$', header, re.M):
        # The row and partition packers emit simple aliases, with a cast
        # around the partition records when compiling the C reference.
        value = value.removeprefix('((const unsigned char *)&')
        if value.startswith('('):
            value = value[1:]
        value = value.removesuffix(')')
        assert re.fullmatch(r'\w+(?:\+\d+)?', value), (name, value)
        sections.extend((f'.global {name}', f'.set {name},{value}'))

    for match in re.finditer(r'^(?:static )?const (.+?)\s*=\s*(\{.*?\});', header, re.M | re.S):
        declaration, body = match.groups()
        record = re.match(r'struct \{const unsigned char \*pairs;unsigned char indices\[(\d+)\];\} (\w+) PROGMEM$', declaration)
        pointers = re.match(r'unsigned char \*const (\w+)\[\]', declaration)
        array = re.match(r'(?:unsigned char|u8) (\w+)\[\](?:\[4\])?', declaration)
        assert record or pointers or array, declaration
        name = record[2] if record else (pointers or array)[1]
        placement = re.search(r'section\("([^"]+)"\)', declaration)
        section = placement[1] if placement else '.progmem.data.' + name
        values = [item.strip() for item in body.replace('{','').replace('}','').split(',') if item.strip()]
        sections.extend((f'.section {section},"a",@progbits',
                         f'.global {name}', f'.type {name},@object', name + ':'))
        address_count = 1 if record else len(values) if pointers else 0
        addresses = values[:address_count]
        if addresses:
            assert all(re.fullmatch(r'\w+(?:\+\d+)?', value) for value in addresses), name
            sections.append('    .word ' + ','.join(addresses))
        data = [int(value,0) for value in values[address_count:]]
        assert all(0 <= value <= 255 for value in data), name
        if record:
            assert len(data) == int(record[1]), name
        for start in range(0,len(data),16):
            sections.append('    .byte ' + ','.join(map(str,data[start:start+16])))
        sections.append(f'.size {name},.-{name}')
    return '\n'.join(sections) + '\n'
