#!/usr/bin/env python3
"""Per-function facts about the closed ESP8266 archives, straight from the objects.

Reads the pinned SDK's .a files with the Xtensa binutils and reports, for each
function: size, direct calls, callers, peripheral registers read and written,
interrupt locks, busy-wait delays and indirect calls. It writes no disassembly,
so its output can be published next to docs/esp8266-blobs.

  blob_facts.py LIBDIR [--json out.json]        all archives, summary to stdout
  blob_facts.py LIBDIR --function NAME          everything known about one function
  blob_facts.py LIBDIR --registers libpp        register -> functions

Register addresses come from constant propagation over each function's control
flow graph. An access through a pointer the function was given is not resolved,
so an absent register means "not seen", not "never touched".
"""
import argparse
import collections
import json
import os
import re
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

# libhal members the firmware links; the rest of that archive is the generic HAL.
HAL_OBJECTS = {'clock.o', 'int_asm--set_intset.o'}
ARCHIVES = ('libhal', 'librtc', 'libcore', 'libespnow', 'libpp', 'libphy',
            'libnet80211', 'libesp8266_at_core')
LOCKS = {'vPortETSIntrLock': 'ets', 'vPortEnterCritical': 'critical',
         '__wifi_task_suspend_all': 'scheduler', 'vTaskSuspendAll': 'scheduler'}
DELAYS = {'ets_delay_us', 'os_delay_us'}
BRANCH = re.compile(r'^(b[a-z0-9]+(\.n)?|j|loop[a-z]*)$')
MMIO = ((0x3FF00000, 0x3FF60000), (0x60000000, 0x60010000))


def tool(name):
    path = os.environ.get('XTENSA_PREFIX', 'xtensa-lx106-elf-') + name
    if not shutil.which(path):
        sys.exit(f'{path} not found: put the ESP8266 toolchain on PATH or set XTENSA_PREFIX')
    return path


def run(*args):
    return subprocess.run(args, check=True, capture_output=True, text=True).stdout


def is_mmio(value):
    return value is not None and any(a <= value < b for a, b in MMIO)


class Section:
    def __init__(self, name):
        self.name, self.code, self.words, self.relocs = name, {}, {}, {}


def load(obj):
    """Sections with instructions {addr: (op, args)}, literal words and relocations."""
    sections, cur = {}, None
    for line in run(tool('objdump'), '-dr', str(obj)).splitlines():
        m = re.match(r'Disassembly of section (.*):$', line)
        if m:
            cur = sections[m[1]] = Section(m[1])
            continue
        m = re.match(r'\s+([0-9a-f]+): (R_XTENSA_\S+)\s+(\S+)', line)
        if m and cur:
            cur.relocs.setdefault(int(m[1], 16), []).append((m[2], m[3]))
            continue
        m = re.match(r'\s*([0-9a-f]+):\t([0-9a-f ]+)\t(\S*)\s*(.*)$', line)
        if not m or not cur:
            continue
        at, raw, op, args = int(m[1], 16), m[2].split(), m[3], m[4]
        if op and not op.startswith('.'):
            cur.code[at] = (op, re.sub(r'\s*<.*', '', args).strip(), len(raw[0]) // 2)
        elif len(raw) >= 4 and all(len(x) == 2 for x in raw):
            for i in range(0, len(raw) - 3, 4):
                cur.words[at + i] = int(''.join(reversed(raw[i:i + 4])), 16)
    # Separate literal sections are data to objdump.
    for line in run(tool('objdump'), '-sr', str(obj)).splitlines():
        m = re.match(r'Contents of section (\.literal.*):$', line)
        if m:
            cur = sections.setdefault(m[1], Section(m[1]))
            continue
        if line.startswith(('Contents of', 'RELOCATION')):
            m = re.match(r'RELOCATION RECORDS FOR \[(\.literal.*)\]', line)
            cur = sections.setdefault(m[1], Section(m[1])) if m else None
            continue
        if cur is None:
            continue
        m = re.match(r' ([0-9a-f]+) ((?:[0-9a-f]{1,8} ){1,4})', line)
        if m:
            data = bytes.fromhex(m[2].replace(' ', ''))
            for i in range(0, len(data) - 3, 4):
                cur.words[int(m[1], 16) + i] = int.from_bytes(data[i:i + 4], 'little')
        m = re.match(r'([0-9a-f]{8}) (R_XTENSA_\S+)\s+(\S+)', line)
        if m:
            cur.relocs.setdefault(int(m[1], 16), []).append((m[2], m[3]))
    return sections


def functions(obj, sections):
    """(section, start, end, name) from symbols, or from the section when stripped."""
    starts = collections.defaultdict(dict)
    for line in run(tool('objdump'), '-t', str(obj)).splitlines():
        m = re.match(r'([0-9a-f]{8}) (.{7}) (\S+)\s+([0-9a-f]{8}) (?:\.hidden )?(\S+)$', line)
        if m and m[3] in sections and 'd' not in m[2] and not m[5].startswith('.L'):
            if 'F' in m[2] or m[2].startswith('g'):
                starts[m[3]].setdefault(int(m[1], 16), m[5])
    for name, sec in sections.items():
        if not sec.code:
            continue
        found = starts.get(name, {})
        first = min(sec.code)
        if not any(a <= first for a in found):
            m = re.match(r'\.(?:text|iram1)\.(?:[0-9]+$)?(.*)', name)
            found = {first: (m[1] if m and m[1] else name), **found}
        order = sorted(found)
        for i, at in enumerate(order):
            end = order[i + 1] if i + 1 < len(order) else max(sec.code) + 3
            yield sec, at, end, found[at]


def split(target):
    m = re.match(r'(.*?)(?:([+-])0x([0-9a-f]+))?$', target)
    return m[1], int(m[3] or '0', 16) * (-1 if m[2] == '-' else 1)


def literal(sections, target):
    """What an l32r loads: ('sym', name, offset) or an integer."""
    name, off = split(target)
    sec = sections.get(name)
    if sec is None:
        return None
    base = sec.words.get(off)
    for kind, sym in sec.relocs.get(off, ()):
        if kind == 'R_XTENSA_32':
            s, o = split(sym)
            return ('sym', s, o + (base or 0))
    return base


def analyse(sections, sec, start, end):
    code = {a: c for a, c in sec.code.items() if start <= a < end}
    order = sorted(code)
    nxt = {a: b for a, b in zip(order, order[1:])}
    def target(at):
        for kind, t in sec.relocs.get(at, ()):
            if kind == 'R_XTENSA_SLOT0_OP':
                name, off = split(t)
                if name == sec.name:
                    return off
        return None
    fact = dict(calls=collections.Counter(), tail=collections.Counter(), indirect=collections.Counter(),
                reads=set(), writes=set(), delays=[], locks=collections.Counter(), refs=set())
    states = {order[0]: {}} if order else {}
    work = [order[0]] if order else []
    def push(at, st):
        if at not in code:
            return
        old = states.get(at)
        new = dict(st) if old is None else {k: v for k, v in old.items() if st.get(k) == v}
        if old is None or new != old:
            states[at] = new
            work.append(at)
    result = {}
    tables = 0
    while True:
        if not work:
            # Switch cases are only reachable through a jump table: start each
            # one knowing nothing about the registers.
            rest = [x for x in order if x not in result]
            if not rest:
                break
            tables += 1
            states[rest[0]] = {}
            work.append(rest[0])
        at = work.pop()
        st = dict(states[at])
        op, args, _ = code[at]
        a = [x.strip() for x in args.split(',')] if args else []
        val = lambda r: st.get(r)
        event = None
        falls = True
        if op == 'l32r':
            t = next((t for k, t in sec.relocs.get(at, ()) if k == 'R_XTENSA_SLOT0_OP'), None)
            v = literal(sections, t) if t else None
            st[a[0]] = v
            if isinstance(v, tuple):
                event = ('ref', v[1])
        elif op in ('movi', 'movi.n'):
            st[a[0]] = int(a[1], 0) & 0xFFFFFFFF
        elif op in ('mov', 'mov.n') or (op == 'or' and a[1] == a[2]):
            st[a[0]] = val(a[1])
        elif op in ('addi', 'addi.n', 'addmi'):
            v = val(a[1])
            st[a[0]] = (v + int(a[2], 0)) & 0xFFFFFFFF if isinstance(v, int) else \
                ('sym', v[1], v[2] + int(a[2], 0)) if isinstance(v, tuple) and v[0] == 'sym' else None
        elif op == 'slli' and isinstance(val(a[1]), int):
            st[a[0]] = val(a[1]) << int(a[2], 0) & 0xFFFFFFFF
        elif op in ('add', 'add.n', 'sub', 'or', 'and') and isinstance(val(a[1]), int) and isinstance(val(a[2]), int):
            x, y = val(a[1]), val(a[2])
            st[a[0]] = {'a': x + y if op.startswith('add') else x & y, 's': x - y, 'o': x | y}[op[0]] & 0xFFFFFFFF
        elif re.match(r'(l32i|s32i|l16ui|l16si|s16i|l8ui|s8i)(\.n)?$', op):
            base = val(a[1])
            if isinstance(base, int):
                event = ('read' if op[0] == 'l' else 'write', base + int(a[2], 0) & 0xFFFFFFFF)
            if op[0] == 'l':
                st[a[0]] = ('mem', base, int(a[2], 0)) if isinstance(base, tuple) and op.startswith('l32i') else None
        elif op in ('call0', 'callx0', 'jx'):
            v = None
            if op == 'call0':
                t = next((t for k, t in sec.relocs.get(at, ()) if k == 'R_XTENSA_SLOT0_OP'), None)
                v = ('sym', *split(t)) if t else None
            else:
                v = val(a[0])
            arg = val('a2')
            event = ('tail' if op == 'jx' else 'call', v, arg if isinstance(arg, int) else None)
            if op == 'jx':
                falls = False
            for r in ['a0'] + ['a%d' % i for i in range(2, 12)]:
                st.pop(r, None)
        elif op in ('ret', 'ret.n'):
            falls = False
        elif op == 'rsil':
            event = ('rsil', int(a[1], 0))
            st.pop(a[0], None)
        elif op == 'j':
            falls = False
        elif not BRANCH.match(op) and not op.startswith(('s32', 's16', 's8', 'w', 'nop', 'memw', 'isync', 'esync', 'rsync', 'dsync', 'extw', 'ss', 'break')):
            if a:
                st.pop(a[0], None)
        result[at] = event
        st = {k: v for k, v in st.items() if v is not None}
        if BRANCH.match(op):
            t = target(at)
            if t is None and a:
                m = re.match(r'([0-9a-f]+)$', a[-1])
                t = int(m[1], 16) if m else None
            if t is not None:
                push(t, st)
        if falls and at in nxt:
            push(nxt[at], st)
    for at, event in result.items():
        if not event:
            continue
        kind = event[0]
        if kind == 'ref':
            fact['refs'].add(event[1])
        elif kind in ('read', 'write'):
            if is_mmio(event[1]):
                fact[kind + 's'].add(event[1])
        elif kind == 'rsil':
            fact['locks']['rsil %d' % event[1]] += 1
        else:
            v, arg = event[1], event[2]
            if isinstance(v, tuple) and v[0] == 'sym':
                name = v[1]
                if name == sec.name or name.startswith(('.text', '.iram')):
                    name = name + ('+0x%x' % v[2] if v[2] else '')
                fact['calls' if kind == 'call' else 'tail'][name] += 1
                if name in LOCKS:
                    fact['locks'][LOCKS[name]] += 1
                if name in DELAYS:
                    fact['delays'].append(arg)
            elif isinstance(v, tuple) and v[0] == 'mem':
                base, off = v[1], v[2]
                while isinstance(base, tuple) and base[0] == 'mem':
                    base = base[1]
                fact['indirect']['%s+0x%x' % (base[1] if isinstance(base, tuple) else '?', off)] += 1
            elif isinstance(v, int):
                fact['calls']['0x%08x' % v] += 1
            else:
                fact['indirect']['?'] += 1
    fact['instructions'] = len(code)
    fact['switch_blocks'] = tables
    return fact


def scan(libdir, archives):
    facts = {}
    for lib in archives:
        path = libdir / (lib + '.a')
        if not path.exists():
            continue
        with tempfile.TemporaryDirectory() as tmp:
            subprocess.run([tool('ar'), 'x', str(path.resolve())], cwd=tmp, check=True)
            for obj in sorted(Path(tmp).iterdir()):
                if lib == 'libhal' and obj.name not in HAL_OBJECTS:
                    continue
                sections = load(obj)
                alias = {}
                rows = []
                for sec, start, end, name in functions(obj, sections):
                    alias[sec.name + ('+0x%x' % start if start else '')] = name
                    alias.setdefault(sec.name, name)
                    fact = analyse(sections, sec, start, end)
                    fact.update(lib=lib, obj=obj.name, section=sec.name, offset=start, size=end - start,
                                iram=sec.name.startswith('.iram'))
                    rows.append((name, fact))
                for name, fact in rows:
                    for k in ('calls', 'tail'):
                        fact[k] = collections.Counter({alias.get(n, n): c for n, c in fact[k].items()})
                    key = name if name not in facts else f'{obj.name}:{name}'
                    facts[key] = fact
    callers = collections.defaultdict(set)
    for name, fact in facts.items():
        for other in list(fact['calls']) + list(fact['tail']) + [r for r in fact['refs'] if r in facts]:
            callers[other].add(name)
    for name, fact in facts.items():
        fact['callers'] = sorted(callers.get(name, ()))
    return facts


def plain(fact):
    out = {}
    for k, v in fact.items():
        out[k] = ['0x%08x' % x for x in sorted(v)] if k in ('reads', 'writes') else \
            sorted(v) if isinstance(v, set) else dict(v) if isinstance(v, collections.Counter) else v
    return out


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument('libdir', type=Path)
    p.add_argument('--archive', action='append')
    p.add_argument('--json', type=Path)
    p.add_argument('--function')
    p.add_argument('--registers', metavar='ARCHIVE')
    args = p.parse_args()
    facts = scan(args.libdir, args.archive or ([args.registers] if args.registers else ARCHIVES))
    if args.json:
        args.json.write_text(json.dumps({k: plain(v) for k, v in facts.items()}, indent=1, sort_keys=True) + '\n')
    if args.function:
        hits = [k for k in facts if k == args.function or k.endswith(':' + args.function)]
        for k in hits:
            print(k, json.dumps(plain(facts[k]), indent=1))
        return 0 if hits else 1
    if args.registers:
        regs = collections.defaultdict(lambda: [set(), set()])
        for name, f in facts.items():
            for r in f['reads']:
                regs[r][0].add(name)
            for r in f['writes']:
                regs[r][1].add(name)
        for r in sorted(regs):
            print('0x%08x  R %s | W %s' % (r, ', '.join(sorted(regs[r][0])) or '-', ', '.join(sorted(regs[r][1])) or '-'))
        return 0
    rows = collections.defaultdict(lambda: collections.Counter())
    for f in facts.values():
        r = rows[f['lib'], f['obj']]
        r['functions'] += 1
        r['instructions'] += f['instructions']
        r['switch_blocks'] += f['switch_blocks']
        for k, n in f['locks'].items():
            r[k] += n
        r['delays'] += len(f['delays'])
    for (lib, obj), r in sorted(rows.items()):
        print(f'{lib:20} {obj:28}', ' '.join(f'{k}={v}' for k, v in r.items() if v))
    return 0


if __name__ == '__main__':
    sys.exit(main())
