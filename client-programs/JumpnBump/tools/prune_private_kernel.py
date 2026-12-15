"""Prune only unchanged, unused private upstream files, retaining a verified archive.

Dependency closure covers both native production and the Mode-18 C reference.
Never modifies the shared kernel. Run from WSL with the AVR toolchain on PATH.
"""
from pathlib import Path
import argparse, hashlib, io, json, shlex, subprocess, tarfile

root = Path(__file__).resolve().parents[1]
kernel = (root / 'kernel').resolve()
parser = argparse.ArgumentParser()
parser.add_argument('--apply', action='store_true')
args = parser.parse_args()
sha = lambda data: hashlib.sha256(data).hexdigest()
upstream = json.loads((kernel / 'UPSTREAM_MANIFEST.json').read_text())
keep = {'UPSTREAM_MANIFEST.json', 'README-JUMPNBUMP.md', 'startup.s', 'io_table.inc', 'uart_tx.s'}
profiles = {}
for name, flags in [('native', []), ('reference', ['JNB_ALL_ASM=0', 'JNB_BUTTERFLIES=0', 'JNB_GAME_SPRITES_ONLY=0'])]:
    commands = subprocess.check_output(['make', '-n', '-W', 'Makefile', 'all', *flags], cwd=root / 'default', text=True)
    dependencies = set()
    for line in commands.splitlines():
        command = shlex.split(line)
        if not command or not command[0].endswith('avr-gcc') or '-c' not in command:
            continue
        source = next(v for v in command if not v.startswith('-') and v.lower().endswith(('.s', '.c')))
        # spiram_bulk.s/jnb_transport.S are generated overlays; the sources
        # and overlay generator inputs are added explicitly below.
        if not (root / 'default' / source).is_file():
            continue
        for flag in ['-MF', '-MT', '-o']:
            if flag in command:
                i = command.index(flag)
                del command[i:i+2]
        command = [v for v in command if v not in ['-c', '-MD', '-MP']]
        if '-x' in command and command[command.index('-x')+1] == 'assembler':
            continue  # Raw native units have no CPP includes.
        output = subprocess.check_output([*command, '-MM', '-MT', 'closure'], cwd=root / 'default', text=True)
        for value in shlex.split(output.replace('\\\n', ' ')):
            path = (root / 'default' / value).resolve()
            if path.is_relative_to(kernel) and path.is_file():
                dependencies.add(path.relative_to(kernel).as_posix())
    profiles[name] = sorted(dependencies)
    keep.update(dependencies)
keep.update(p.removeprefix('kernel/') for p in json.loads((root/'assembly/BASELINE.json').read_text())['resource_inputs'] if p.startswith('kernel/'))
keep.update(['spiram.s', 'controllers8.S', 'uzeboxCore.c'])
files = {p.relative_to(kernel).as_posix(): p for p in kernel.rglob('*') if p.is_file()}
removed = {}
for name in sorted(files.keys() - keep):
    data = files[name].read_bytes()
    assert name in upstream['files'], 'Unrecognized private file; retain/review: ' + name
    assert sha(data) == upstream['files'][name]['sha256'], 'Modified source; retain/review: ' + name
    removed[name] = {'sha256': sha(data), 'bytes': len(data)}
report = {'original_upstream_files': len(upstream['files']), 'removed_files': removed,
          'retained_files': sorted(keep), 'dependency_profiles': profiles,
          'removed_bytes': sum(v['bytes'] for v in removed.values()),
          'scope': 'Mode-18 native production and scalar reference; other upstream video modes archived.'}
if args.apply:
    destination = root / 'kernel-reference'
    destination.mkdir(exist_ok=True)
    archive = destination / 'unused-upstream.tar.gz'
    assert removed and not archive.exists(), 'Refusing to overwrite an earlier archive'
    with tarfile.open(archive, 'w:gz', compresslevel=9) as output:
        for name in removed:
            data = files[name].read_bytes()
            item = tarfile.TarInfo(name)
            item.size = len(data)
            item.mode = 0o644
            output.addfile(item, io.BytesIO(data))
    with tarfile.open(archive, 'r:gz') as source:
        assert {v.name for v in source} == set(removed)
        for name, record in removed.items():
            assert sha(source.extractfile(name).read()) == record['sha256'], name
    report['archive_sha256'] = sha(archive.read_bytes())
    (destination / 'PRUNED.json').write_text(json.dumps(report, indent=2) + '\n')
    # Absolute targets are checked before individual unlinks; no recursive delete.
    for name in removed:
        target = files[name].resolve()
        assert target.is_relative_to(kernel) and target != kernel
        assert sha(target.read_bytes()) == removed[name]['sha256']
        target.unlink()
    for directory in sorted((p for p in kernel.rglob('*') if p.is_dir()), key=lambda p: len(p.parts), reverse=True):
        assert directory.resolve().is_relative_to(kernel)
        if not any(directory.iterdir()):
            directory.rmdir()
print(json.dumps({'removed_files': len(removed), 'removed_bytes': report['removed_bytes'], 'retained_files': sorted(keep), 'applied': args.apply}, indent=2))
