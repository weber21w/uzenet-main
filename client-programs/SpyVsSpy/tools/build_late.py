"""Optional second outlining pass after the native short-branch fixture build."""
from hashlib import sha256
import json
from pathlib import Path
import subprocess
from build_short import build as initial_build
from native_outline_late import outline
from verify_native_outline_late import verify
from rom import ROOT, write_if_changed


def h(path): return sha256(Path(path).read_bytes()).hexdigest()


def build(args, name, sources, extra=()):
    elf, _ = initial_build(args, name, sources, extra)
    directory = elf.parent; metadata = directory/'build.json'
    initial = json.loads(metadata.read_text())
    write_if_changed(directory/'short-build.json', json.dumps(initial, indent=2)+'\n')
    branches = json.loads((directory/'branches/manifest.json').read_text())
    paths = list(initial['selected_objects'])
    selected = [r['output'] for r in branches['objects'] if r['source'] in branches['selected']]
    assert set(selected) <= set(paths)
    outputs, _ = outline(selected, directory/'late'); verify(directory/'late/manifest.json')
    mapping = dict(zip(selected, outputs)); linked = [mapping.get(p, p) for p in paths]
    mapping = dict(zip(paths, linked)); command = [mapping.get(p, p) for p in initial['link_command']]
    subprocess.run(command, cwd=ROOT/'default', check=True)
    subprocess.run([args.avr_prefix+'objcopy', '-O', 'ihex', str(elf), str(elf.with_suffix('.hex'))], check=True)
    subprocess.run([str(Path(args.packrom).resolve()), str(elf.with_suffix('.hex')), str(elf.with_suffix('.uze')),
        '../gameinfo.properties'], cwd=ROOT/'default', check=True, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    symbols = {p[2]: int(p[0], 16) for line in subprocess.check_output(
        [args.avr_prefix+'nm', '-n', str(elf)], text=True).splitlines() if len(p := line.split()) == 3}
    write_if_changed(metadata, json.dumps(dict(tool_sha256=h(__file__),
        short_build_sha256=h(directory/'short-build.json'),
        late_manifest_sha256=h(directory/'late/manifest.json'), late_verification_sha256=h(directory/'late/verification.json'),
        selected_objects={p: h(p) for p in linked}, elf_sha256=h(elf), link_command=command,
        source_routines_removed=False, production_timing_qualified=False), indent=2)+'\n')
    return elf, symbols
