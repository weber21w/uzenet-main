#!/usr/bin/env python3
"""Measure contiguous helper return frames in a linked AVR program.

CALL/RCALL adds two bytes; tail JMP/RJMP reuses the current return frame.
Source/kernel calls leave this subgraph and may reenter helpers while earlier
frames remain active. This is therefore NOT a whole-program stack bound.
"""
import argparse
from bisect import bisect_right
from hashlib import sha256
import json
from pathlib import Path
import re
import subprocess
from rom import write_if_changed


def h(path): return sha256(Path(path).read_bytes()).hexdigest()


def audit(elf, output, avr_prefix='avr-'):
    elf = Path(elf).resolve(); helpers = {}
    for line in subprocess.check_output([avr_prefix+'nm', '-S', '-n', str(elf)], text=True).splitlines():
        p = line.split()
        if len(p) == 4 and p[3].startswith(('spy_native_outline_', 'spy_native_late_outline_')):
            address, size = int(p[0], 16), int(p[1], 16)
            assert size > 0 and address not in helpers
            helpers[address] = dict(name=p[3], bytes=size, disassembled_bytes=0, edges=[], other_calls=[])
    assert helpers, 'No linked native helpers'
    starts = sorted(helpers)
    for line in subprocess.check_output([avr_prefix+'objdump', '-dz', str(elf)], text=True).splitlines():
        match = re.match(r'\s*([0-9a-f]+):\s+((?:[0-9a-f]{2}\s+)+)\s*([a-z.]+)\s*(.*)', line)
        if not match: continue
        address, op, argument = int(match[1], 16), match[3], match[4]
        i = bisect_right(starts, address)-1
        if i < 0 or address >= starts[i]+helpers[starts[i]]['bytes']: continue
        owner = helpers[starts[i]]
        owner['disassembled_bytes'] += len(match[2].split())
        assert op not in ('icall', 'eicall', 'ijmp', 'eijmp'), (owner['name'], 'Unknown helper control flow')
        assert not op.startswith('br') and op not in ('cpse', 'sbrc', 'sbrs', 'sbic', 'sbis'), (owner['name'], op)
        if op not in ('call', 'rcall', 'jmp', 'rjmp'): continue
        target = re.search(r'(0x[0-9a-f]+)\s*<', argument); assert target, line
        destination = int(target[1], 16)
        if destination in helpers:
            owner['edges'].append(dict(target=helpers[destination]['name'],
                instruction_address=address, instruction=op, additional_frame_bytes=2 if op in ('call', 'rcall') else 0))
        else:
            target_index = bisect_right(starts, destination)-1
            assert target_index < 0 or destination >= starts[target_index]+helpers[starts[target_index]]['bytes'], ('Interior helper target', line)
            owner['other_calls'].append(dict(instruction_address=address, instruction=op, target_address=destination))
    assert all(n['bytes'] == n['disassembled_bytes'] for n in helpers.values()), 'Helper symbol/disassembly bounds'
    nodes = {r['name']: r for r in helpers.values()}; active = set(); memo = {}
    def longest(name):
        assert name not in active, ('Direct helper cycle', name)
        if name in memo: return memo[name]
        active.add(name); best = (2, [name])
        for edge in nodes[name]['edges']:
            amount, path = longest(edge['target']); amount += edge['additional_frame_bytes']
            if amount > best[0]: best = (amount, [name, *path])
        active.remove(name); memo[name] = best; return best
    amount, path = max(longest(name) for name in nodes)
    report = dict(passed=True, scope=__doc__, tool_sha256=h(__file__), elf=str(elf), elf_sha256=h(elf),
        linked_helpers=len(nodes), contiguous_helper_return_bytes_upper_bound=amount,
        witness=path, helper_edges=sum(len(n['edges']) for n in nodes.values()),
        calls_leaving_helper_subgraph=sum(len(n['other_calls']) for n in nodes.values()),
        helpers=nodes, complete_stack_bound_qualified=False, physical_irq_qualified=False)
    write_if_changed(output, json.dumps(report, indent=2)+'\n')
    print(f'PASS: {len(nodes)} linked helpers, <= {amount} contiguous helper return bytes; whole-program stack unqualified', flush=True)
    return report


if __name__ == '__main__':
    p = argparse.ArgumentParser(description=__doc__); p.add_argument('elf', type=Path)
    p.add_argument('--output', type=Path); p.add_argument('--avr-prefix', default='avr-'); args = p.parse_args()
    audit(args.elf, args.output or args.elf.parent/'helper-stack.json', args.avr_prefix)
