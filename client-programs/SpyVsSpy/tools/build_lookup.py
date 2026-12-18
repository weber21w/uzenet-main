"""Isolated hot-state fixtures with original lookup bytes in cached SPI PRG.

Source roles are taken from immutable originals, even when a generated lookup
form is compiled. Timed kernel code and the lookup ABI helpers stay protected.
"""
from hashlib import sha256
import json
from pathlib import Path
import subprocess
from build_outlined import eligible
from generate_compact_native import generate as compact
from generate_rom_lookup_sources import generate as lookups
from hot_source_selection import fixed_source, flow_source
from native_hot_state import specialize
from native_outline_extended import outline
from rom import ROOT, write_if_changed


def h(path): return sha256(Path(path).read_bytes()).hexdigest()


def build(args, name, sources, extra=()):
    directory = ROOT/'data/tests'/name
    objdir = directory/'obj'; objdir.mkdir(parents=True, exist_ok=True)
    mapping, lookup_report = lookups(directory/'lookups')
    flags = ['-DSPY_SD_CONTEXT=spy_sd_context', '-DSPY_SD_BUFFER=spy_sd_buffer',
        *extra, '-I../src', '-I../tests', '-include', '../src/compact_source_abi.h']
    sources = tuple(dict.fromkeys((*sources, 'src/rom_lookups.S',
        'src/compact_source_abi.S', 'src/compact_native_helpers.S')))
    paths = []; records = []; selected = []; fixed = []; flow = []; pointers = None
    for i, source in enumerate(sources):
        original = (ROOT/source).resolve(); path = mapping.get(original, original)
        protected = original.name in ('spiram.s', 'rom_lookups.S',
            'compact_source_abi.S', 'compact_native_helpers.S')
        if protected:
            generated = path; preprocess = []
            compile_flags = ['-Wa,-mno-link-relax', *flags] if original.name == 'spiram.s' else flags
        else:
            generated, pointers, record = compact(path, args, flags, directory/'native')
            preprocess = [record]; compile_flags = []
        target = objdir/(str(i)+'-'+original.stem+'.o')
        command = [args.avr_prefix+'gcc', '-mmcu=atmega644', '-Os', '-g', *compile_flags,
            '-x', 'assembler-with-cpp', '-c', str(generated), '-o', str(target)]
        subprocess.run(command, cwd=ROOT/'default', check=True)
        paths.append(str(target))
        if eligible(original) and not protected:
            selected.append(str(target))
            if fixed_source(original): fixed.append(str(target))
        if flow_source(original): flow.append(str(target))
        records.append(dict(source=str(original), source_sha256=h(original),
            compiled_source=str(path), compiled_source_sha256=h(path),
            object=str(target), object_sha256=h(target), command=command, preprocess=preprocess))
    assert pointers is not None
    target = objdir/'pointers.o'
    subprocess.run([args.avr_prefix+'gcc', '-mmcu=atmega644', '-Os', '-g',
        '-x', 'assembler-with-cpp', '-c', str(pointers), '-o', str(target)], check=True)
    paths.append(str(target)); flow.append(str(target))
    hot, hot_report = specialize(paths, selected, flow, directory/'hot', fixed_source=fixed)
    paired = dict(zip(paths, hot)); inputs = [paired[p] for p in selected]
    outputs, outline_report = outline(inputs, directory/'outlined')
    replaced = dict(zip(inputs, outputs)); linked = [replaced.get(p, p) for p in hot]
    elf = directory/(name+'.elf')
    command = [args.avr_prefix+'gcc', '-mmcu=atmega644',
        '-Wl,--gc-sections,--undefined=__do_clear_bss,--relax',
        *(flag for flag in extra if flag.startswith('-Wl,')), *linked, '-o', str(elf)]
    subprocess.run(command, cwd=ROOT/'default', check=True)
    subprocess.run([args.avr_prefix+'objcopy', '-O', 'ihex', str(elf), str(elf.with_suffix('.hex'))], check=True)
    subprocess.run([str(Path(args.packrom).resolve()), str(elf.with_suffix('.hex')), str(elf.with_suffix('.uze')),
        '../gameinfo.properties'], cwd=ROOT/'default', check=True, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    symbols = {p[2]: int(p[0], 16) for line in subprocess.check_output(
        [args.avr_prefix+'nm', '-n', str(elf)], text=True).splitlines() if len(p := line.split()) == 3}
    needs_zp = any(s['kind'] != 'direct_constant' for s in hot_report['sites'])
    if needs_zp: assert symbols['spy_oam']&65535 >= 0x100
    write_if_changed(directory/'build.json', json.dumps(dict(tool_sha256=h(__file__),
        original_objects=records, selected_objects={p: h(p) for p in linked},
        lookup_manifest_sha256=h(directory/'lookups/manifest.json'),
        hot_manifest_sha256=h(directory/'hot/manifest.json'),
        outline_manifest_sha256=h(directory/'outlined/manifest.json'),
        elf_sha256=h(elf), link_command=command,
        tool_dependencies={p: h(ROOT/p) for p in ('tools/generate_compact_native.py',
            'tools/generate_rom_lookup_sources.py', 'tools/hot_source_selection.py',
            'tools/native_hot_state.py', 'tools/native_edits.py', 'tools/native_outline.py',
            'tools/native_outline_extended.py', 'tools/build_outlined.py')},
        hot_sites=len(hot_report['sites']), outlined_helpers=len(outline_report['helpers']),
        required_source_zp='spy_oam' if needs_zp else None,
        source_zp_address=(symbols['spy_oam']&65535) if needs_zp else None,
        duplicate_data_bytes=lookup_report['duplicate_resident_data_bytes'],
        source_routines_removed=False, production_timing_qualified=False), indent=2)+'\n')
    return elf, symbols
