"""Build an isolated AVR oracle fixture with optional native outlining."""
from hashlib import sha256
import json
from pathlib import Path
import subprocess
from generate_compact_native import generate
from native_outline import outline
from rom import ROOT, write_if_changed


def h(path): return sha256(Path(path).read_bytes()).hexdigest()


def eligible(path):
    path = Path(path).resolve()
    return (path.parent == ROOT / 'src' and path.suffix == '.S' and
        not path.name.startswith('storage_') and path.name not in
        ('source_data.S', 'state_cache.S', 'compact_source_abi.S', 'compact_native_helpers.S',
         'packed_mixer.S', 'platform.S', 'apu_inline.S', 'sparse_prefetch.S'))


def build(args, name, sources, extra=()):
    directory = ROOT / 'data/tests' / name
    objdir = directory / 'obj'; objdir.mkdir(parents=True, exist_ok=True)
    flags = ['-DSPY_SD_CONTEXT=spy_sd_context', '-DSPY_SD_BUFFER=spy_sd_buffer',
        *extra, '-I../src', '-I../tests', '-include', '../src/compact_source_abi.h']
    compiled = []; records = []; inputs = []; eligible_objects = []
    pointers = None
    sources = tuple(dict.fromkeys((*sources, 'src/compact_source_abi.S', 'src/compact_native_helpers.S')))
    for i, source in enumerate(sources):
        path = (ROOT / source).resolve()
        # Kernel SPI is a protected timing dependency, not a candidate.
        fixed = path.name == 'spiram.s'
        if fixed or path.name in ('compact_source_abi.S', 'compact_native_helpers.S'):
            generated = path; preprocess = []
            compile_flags = [] if not fixed else ['-Wa,-mno-link-relax']
            if fixed: compile_flags += flags
        else:
            generated, pointers, record = generate(path, args, flags, directory / 'native')
            inputs += [str(generated.relative_to(ROOT)), str(generated.with_suffix('.json').relative_to(ROOT))]
            preprocess = [record]; compile_flags = []
        target = objdir / (str(i) + '-' + path.stem + '.o')
        command = [args.avr_prefix+'gcc', '-mmcu=atmega644', '-Os', '-g', *compile_flags,
                   '-x', 'assembler-with-cpp', '-c', str(generated), '-o', str(target)]
        subprocess.run(command, cwd=ROOT / 'default', check=True)
        compiled.append(str(target))
        if eligible(path): eligible_objects.append(str(target))
        records.append(dict(source=str(path), source_sha256=h(path), object=str(target), object_sha256=h(target),
            command=command, preprocess=preprocess, timed_object=fixed))
    assert pointers is not None
    target = objdir / 'pointers.o'
    subprocess.run([args.avr_prefix+'gcc', '-mmcu=atmega644', '-Os', '-g',
        '-x', 'assembler-with-cpp', '-c', str(pointers), '-o', str(target)], check=True)
    compiled.append(str(target)); inputs.append(str(pointers.relative_to(ROOT)))
    outputs, manifest = outline(eligible_objects, directory / 'outlined')
    replacements = dict(zip(eligible_objects, outputs))
    selected = [replacements.get(path, path) for path in compiled]
    elf = directory / (name + '.elf')
    link_flags = [flag for flag in extra if flag.startswith('-Wl,')]
    command = [args.avr_prefix+'gcc', '-mmcu=atmega644',
        '-Wl,--gc-sections,--undefined=__do_clear_bss,--relax', *link_flags,
        *selected, '-o', str(elf)]
    subprocess.run(command, cwd=ROOT / 'default', check=True)
    subprocess.run([args.avr_prefix+'objcopy', '-O', 'ihex', str(elf), str(elf.with_suffix('.hex'))], check=True)
    subprocess.run([str(Path(args.packrom).resolve()), str(elf.with_suffix('.hex')), str(elf.with_suffix('.uze')),
        '../gameinfo.properties'], cwd=ROOT / 'default', check=True, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    symbols = {p[2]: int(p[0], 16) for line in subprocess.check_output(
        [args.avr_prefix+'nm', '-n', str(elf)], text=True).splitlines() if len(p := line.split()) == 3}
    metadata = directory / 'build.json'
    write_if_changed(metadata, json.dumps(dict(tool_sha256=h(Path(__file__)),
        outliner_sha256=h(ROOT/'tools/native_outline.py'), original_objects=records,
        selected_objects={p:h(p) for p in selected}, inputs={p:h(ROOT/p) for p in inputs},
        manifest_sha256=h(directory/'outlined/manifest.json'), elf_sha256=h(elf), link_command=command,
        outlined_helpers=len(manifest['helpers']), source_routines_removed=False,
        timing_qualified=False), indent=2)+'\n')
    return elf, symbols
