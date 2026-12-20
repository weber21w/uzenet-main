"""Factor repeated native AVR sequences for code-size experiments.

Preprocess each original source with its real build flags, then replace only
exact save/restore and address sequences. All generated sources, dependencies
and conversion counts live under data/. Timed raster/kernel/SPI sources must
be excluded by the caller. This never translates or dispatches 6502 opcodes.
"""
from hashlib import sha256
import json
from pathlib import Path
import re
import subprocess
from rom import ROOT, write_if_changed


def transform(text, implicit_context=False):
    counts = {}
    for regs, enter, leave in (
        ((10, 11, 12, 13, 14, 15, 16, 17, 28, 29), 'spy_compact_enter_10', 'spy_compact_leave_10'),
        ((12, 13, 14, 15, 16, 17, 28, 29), 'spy_compact_source_enter', 'spy_compact_source_leave'),
        ((14, 15, 16, 17, 28, 29), 'spy_compact_enter_6', 'spy_compact_leave_6'),
    ):
        before = ''.join(f'    push r{r}\n' for r in regs) + '    movw r14,r24\n'
        counts[enter] = text.count(before)
        text = text.replace(before, f'    call {enter}\n')
        before = ''.join(f'    pop r{r}\n' for r in reversed(regs)) + '    ret\n'
        counts[leave] = text.count(before)
        text = text.replace(before, f'    jmp {leave}\n')
    if implicit_context:
        # The production native graph has one source ZP (also required by
        # native_hot_state). Normalize remaining custom entries as well as
        # shared SENTER, preserving both entry flags and the original r24 base.
        counts['implicit_context_entries'] = text.count('    movw r14,r24\n')
        text = text.replace('    movw r14,r24\n', '    movw r24,r14\n')
    # Same base, same immediate subtraction, same ld/st. Pooling changes only
    # the extra CALL/RET; these leave registers and all flags unchanged.
    pointer = re.compile(r'(?m)^    movw r26,r14\n'
        r'    subi r26,lo8\(-\((\\\w+)\)\)\n'
        r'    sbci r27,hi8\(-\(\1\)\)\n')
    text, counts['pointer_macro_bodies'] = pointer.subn(r'    SPY_COMPACT_ZPTR \1\n', text)
    # The parser below operates on exact matching address expressions, not
    # on evaluated game data. The native helper returns past this address word.
    for operation in ('read', 'write'):
        pattern = re.compile(r'(?m)^    ldi r22,lo8\(([^\n]+)\)\n'
            r'    ldi r23,hi8\(\1\)\n'
            r'    call spy_data_' + operation + r'\n')
        text, counts['inline_data_' + operation] = pattern.subn(
            lambda m: f'    call spy_compact_data_{operation}\n    .word {m[1]}\n', text)
    # Decimal expansion is scoped to this one nested GAS macro. Other source
    # macros retain their original (non-altmacro) parsing rules.
    prefix = r'''
.macro SPY_COMPACT_ZPTR_VALUE value
    call spy_compact_zptr_\value
.endm
.macro SPY_COMPACT_ZPTR offset
    .if (\offset >= 0) && (\offset < 256)
    .altmacro
    SPY_COMPACT_ZPTR_VALUE %(\offset)
    .noaltmacro
    .else
    movw r26,r14
    subi r26,lo8(-(\offset))
    sbci r27,hi8(-(\offset))
    .endif
.endm
'''
    return prefix + text, counts


def pointer_helpers():
    text = '/* Generated exact native source-ZP pointer arithmetic. */\n'
    for offset in range(256):
        name = f'spy_compact_zptr_{offset}'
        text += (f'.section .text.{name},"ax",@progbits\n.global {name}\n{name}:\n'
                 f'    movw r26,r14\n    subi r26,lo8(-({offset}))\n'
                 f'    sbci r27,hi8(-({offset}))\n    ret\n')
    return text


def generate(path, args, flags, directory):
    path = Path(path).resolve()
    directory = Path(directory).resolve()
    directory.mkdir(parents=True, exist_ok=True)
    key = sha256(str(path).encode()).hexdigest()[:12] + '-' + path.stem
    target = directory / (key + '.S')
    dependencies = directory / (key + '.d')
    command = [args.avr_prefix + 'gcc', '-mmcu=atmega644', *flags,
        '-I' + str(path.parent), '-E', '-C', '-MMD', '-MF', str(dependencies),
        '-x', 'assembler-with-cpp', str(path)]
    original = subprocess.check_output(command, cwd=ROOT / 'default', text=True)
    text, counts = transform(original, '-DSPY_IMPLICIT_SOURCE_CONTEXT=1' in flags)
    write_if_changed(target, '/* Generated native size form; see adjacent provenance. */\n' + text)
    # GCC dependency files escape spaces with backslashes. This project has
    # source paths without spaces; the ROM is extracted separately by make.
    names = dependencies.read_text().replace('\\\n', ' ').split(':', 1)[1].split()
    deps = {}
    for name in names:
        p = Path(name)
        if not p.is_absolute(): p = ROOT / 'default' / p
        p = p.resolve()
        deps[str(p)] = sha256(p.read_bytes()).hexdigest()
    record = dict(source=str(path), dependencies=deps, preprocess_command=command,
        generated_sha256=sha256(target.read_bytes()).hexdigest(), replacements=counts,
        generator_sha256=sha256(Path(__file__).read_bytes()).hexdigest())
    write_if_changed(target.with_suffix('.json'), json.dumps(record, indent=2) + '\n')
    helpers = directory / 'pointers.S'
    write_if_changed(helpers, pointer_helpers())
    return target, helpers, record
