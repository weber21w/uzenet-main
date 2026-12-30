"""Lower GCC's fixed foreground stack frames to interrupt-safe PUSH/POP loops.

Runs on native assembly after LTO, through a workspace-owned assembler wrapper.
Installed compiler/assembler files are never modified. Unknown CLI patterns
fail the build instead of silently removing atomicity or disabling the check.
"""
import hashlib
import json
import os
import re
import subprocess
import sys
from pathlib import Path

LIFECYCLE = {'wdt_init', 'Initialize'}


def instruction(line):
    line = line.split(';', 1)[0].strip()
    match = re.fullmatch(r'([a-z][a-z0-9]*)(?:\s+(.*))?', line)
    if not match:
        return None
    operation, arguments = match.groups()
    return operation, re.sub(r'\s+', '', arguments or '')


def lower_assembly(source):
    lines = source.splitlines()
    instructions = []
    functions = {}
    function = ''
    for index, line in enumerate(lines):
        declaration = re.match(r'\s*\.type\s+([\w.$]+),\s*@function', line)
        if declaration:
            function = declaration[1]
        parsed = instruction(line)
        if parsed:
            item = (index, function, *parsed)
            instructions.append(item)
            functions.setdefault(function, []).append(item)
    replacements = {}
    removed = set()
    records = []
    # Calls may use a private interprocedural register-clobber summary. A
    # transformed function must already clobber Z; introducing a new clobber
    # after allocation would otherwise invalidate that summary.
    writes = {'mov', 'movw', 'ldi', 'lds', 'ld', 'ldd', 'lpm', 'adiw', 'sbiw',
              'add', 'adc', 'sub', 'subi', 'sbc', 'sbci', 'andi', 'ori', 'eor',
              'or', 'and', 'com', 'inc', 'dec', 'neg', 'asr', 'lsr', 'rol',
              'ror', 'swap', 'pop', 'in'}

    def counter_clobber_evidence(name, seen=()):
        if name in seen:
            return None
        for _, _, operation, arguments in functions[name]:
            if operation in writes and arguments.split(',')[0] == 'r30':
                return [name, 'writes r30']
            if operation in ('ld', 'st', 'lpm') and ('Z+' in arguments or '-Z' in arguments):
                return [name, 'updates Z']
        for _, _, operation, arguments in functions[name]:
            if operation not in ('call', 'rcall', 'jmp', 'rjmp'):
                continue
            target = re.match(r'^[A-Za-z_$][\w.$]*', arguments)
            if not target:
                continue
            target = target[0]
            if target in functions:
                path = counter_clobber_evidence(target, (*seen, name))
                if path:
                    return [name, *path]
            elif not target.startswith('__'):
                # An opaque ordinary C/assembly call uses the standard AVR
                # caller-clobbered set. Compiler-internal libcalls have custom
                # register contracts and are deliberately not assumed here.
                return [name, target, 'external C ABI clobbers r30']
        return None

    for position, (line, function, operation, arguments) in enumerate(instructions):
        if operation != 'cli':
            continue
        nearby = instructions[max(0, position - 4):position + 4]
        signature = [(op, args) for _, _, op, args in nearby]
        save_r0 = signature[3] if len(signature) == 8 else None
        temporary = '__tmp_reg__' if save_r0 == ('in', '__tmp_reg__,__SREG__') else 'r0'
        expected_tail = [('in', temporary + ',__SREG__'), ('cli', ''),
                         ('out', '__SP_H__,r29'), ('out', '__SREG__,' + temporary),
                         ('out', '__SP_L__,r28')]
        if len(signature) != 8 or signature[3:] != expected_tail:
            assert function.split('.')[0] in LIFECYCLE, ('Unrecognized foreground CLI', function, line + 1, signature)
            continue
        assert all(name == function for _, name, _, _ in nearby)
        assert not function.startswith('__vector'), (function, 'ISR stack timing requires a separate audit')
        adjustment, operands = signature[2]
        match = re.fullmatch(r'r28,(\d+)', operands)
        assert match and adjustment in ('sbiw', 'adiw'), ('Unknown stack adjustment', function, signature)
        count = int(match[1])
        assert 1 <= count <= 63, (function, 'unsupported fixed frame size', count)
        clobber = counter_clobber_evidence(function)
        assert clobber, (function, 'r30 clobber not established before lowering')
        serial = len(records)
        label = f'.Lprimal_stack_frame_{serial}'
        if adjustment == 'sbiw':
            assert signature[:2] == [('in', 'r28,__SP_L__'), ('in', 'r29,__SP_H__')], (function, signature)
            start = nearby[0][0]
            emit = [f'\tldi r30,{count}', label + ':', '\tpush __zero_reg__',
                    '\tdec r30', '\tbrne ' + label, '\tin r28,__SP_L__', '\tin r29,__SP_H__']
            kind = 'allocate'
            erased = nearby
        else:
            # Y must not be needed by a shared epilogue or indirect tail jump
            # after this block. GCC's direct epilogues restore it with POPs.
            tail = functions[function]
            tail = [item for item in tail if item[0] > nearby[-1][0]]
            ending = []
            for item in tail:
                ending.append(item)
                if item[2] in ('ret', 'reti'):
                    break
                assert item[2] == 'pop', (function, 'unsupported direct epilogue', ending)
            # GCC can lay out cold blocks after RET. They remain unchanged;
            # only the contiguous POP/RET epilogue belongs to this frame.
            assert ending and ending[-1][2] in ('ret', 'reti'), (function, 'missing return after stack release')
            assert [(item[2], item[3]) for item in ending[:2]] == [('pop', 'r29'), ('pop', 'r28')], (function, 'frame pointer is not restored with POP')
            start = nearby[2][0]
            emit = [f'\tldi r30,{count}', label + ':', '\tpop __tmp_reg__',
                    '\tdec r30', '\tbrne ' + label]
            kind = 'release'
            erased = nearby[2:]
        replacements[start] = emit
        removed.update(index for index, _, _, _ in erased)
        records.append(dict(function=function, kind=kind, bytes=count, source_line=start + 1,
                            existing_z_clobber=True, counter_clobber_evidence=clobber))
    result = []
    for index, line in enumerate(lines):
        if index in replacements:
            result.extend(replacements[index])
        if index not in removed:
            result.append(line)
    return '\n'.join(result) + '\n', records


def assembler_main(arguments, real_assembler, output):
    candidates = []
    for index, argument in enumerate(arguments):
        path = Path(argument)
        if not argument.endswith('.s') or not path.is_file():
            continue
        # Without -save-temps GCC may use an ordinary ccXXXX.s basename for
        # the LTO assembler input. The artificial source marker is stable.
        if re.search(r'(?m)^\s*\.file\s+"<artificial>"', path.read_text()):
            candidates.append(index)
    if not candidates:
        return subprocess.call([real_assembler, *arguments])
    assert len(candidates) == 1, arguments
    index = candidates[0]
    original = Path(arguments[index]).read_text()
    lowered, records = lower_assembly(original)
    directory = Path(output) / 'stack-assembly'
    directory.mkdir(exist_ok=True)
    identity = hashlib.sha256(original.encode()).hexdigest()[:16]
    native_path, safe_path = directory / (identity + '.native.s'), directory / (identity + '.safe.s')
    native_path.write_text(original)
    safe_path.write_text(lowered)
    arguments = list(arguments)
    arguments[index] = str(safe_path)
    result = subprocess.call([real_assembler, *arguments])
    manifest = Path(output) / 'stack-lowering.json'
    rows = json.loads(manifest.read_text()) if manifest.exists() else []
    rows.append(dict(native_file=str(native_path), safe_file=str(safe_path),
                     native_sha256=hashlib.sha256(original.encode()).hexdigest(),
                     safe_sha256=hashlib.sha256(lowered.encode()).hexdigest(),
                     assembler_exit_code=result, frames=records))
    manifest.write_text(json.dumps(rows, indent=2) + '\n')
    return result


def assembler_prefix(toolchain, output, root):
    if os.name == 'nt':
        raise RuntimeError('The interrupt-safe AVR assembler wrapper requires a POSIX executable host.')
    output = Path(output).resolve()
    prefix = output / 'stack-as-wrapper'
    prefix.mkdir(exist_ok=True)
    real = subprocess.check_output([str(Path(toolchain) / 'avr-gcc'), '-print-prog-name=as'], text=True).strip()
    real = str(Path(real).resolve())
    executable = prefix / 'as'
    executable.write_text('#!' + sys.executable + '\nimport sys\n'
                          'sys.path.insert(0,' + repr(str(Path(root) / 'tools')) + ')\n'
                          'from primalrage_stack import assembler_main\n'
                          'sys.exit(assembler_main(sys.argv[1:],' + repr(real) + ',' + repr(str(output)) + '))\n')
    executable.chmod(0o755)
    (output / 'stack-lowering.json').write_text('[]\n')
    return prefix
