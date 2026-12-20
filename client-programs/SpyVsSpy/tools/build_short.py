"""Optional native short branches over the cached-PRG lookup fixture build."""
from hashlib import sha256
import json
from pathlib import Path
import subprocess
from build_lookup import build as initial_build
from native_short_branches import shorten, verify
from rom import ROOT, write_if_changed


def h(path): return sha256(Path(path).read_bytes()).hexdigest()


def build(args, name, sources, extra=()):
    elf, _ = initial_build(args, name, sources, extra)
    directory = elf.parent; metadata = directory/'build.json'
    initial = json.loads(metadata.read_text())
    write_if_changed(directory/'base-build.json', json.dumps(initial, indent=2)+'\n')
    outline = json.loads((directory/'outlined/manifest.json').read_text())
    paths = list(initial['selected_objects'])
    selected = [r['output'] for r in outline['objects']]
    assert set(selected) <= set(paths)
    linked, _ = shorten(paths, selected, directory/'branches')
    verify(directory/'branches/manifest.json')
    mapping = dict(zip(paths, linked))
    command = [mapping.get(p, p) for p in initial['link_command']]
    subprocess.run(command, cwd=ROOT/'default', check=True)
    subprocess.run([args.avr_prefix+'objcopy', '-O', 'ihex', str(elf), str(elf.with_suffix('.hex'))], check=True)
    subprocess.run([str(Path(args.packrom).resolve()), str(elf.with_suffix('.hex')), str(elf.with_suffix('.uze')),
        '../gameinfo.properties'], cwd=ROOT/'default', check=True, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    symbols = {p[2]: int(p[0], 16) for line in subprocess.check_output(
        [args.avr_prefix+'nm', '-n', str(elf)], text=True).splitlines() if len(p := line.split()) == 3}
    write_if_changed(metadata, json.dumps(dict(tool_sha256=h(__file__),
        base_build_sha256=h(directory/'base-build.json'),
        branch_manifest_sha256=h(directory/'branches/manifest.json'),
        branch_verification_sha256=h(directory/'branches/verification.json'),
        selected_objects={p: h(p) for p in linked}, elf_sha256=h(elf), link_command=command,
        source_routines_removed=False, production_timing_qualified=False), indent=2)+'\n')
    return elf, symbols
