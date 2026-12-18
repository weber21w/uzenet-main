"""Collect verified local release evidence for deploy_release.py."""
import argparse
import hashlib
import json
import shutil
from pathlib import Path

p = argparse.ArgumentParser()
p.add_argument('stage', type=Path)
p.add_argument('--build', type=int, required=True)
p.add_argument('--date', required=True)
args = p.parse_args()
root = Path(__file__).resolve().parents[1]
out = root / 'build/actors'
stage = args.stage.resolve()
previous = json.loads((stage / 'previous-public.json').read_text())
published = json.loads((out / 'published.json').read_text())
validation = json.loads((out / 'validation.json').read_text())
rom = out / 'MORTALK1.UZE'
sha = hashlib.sha256(rom.read_bytes()).hexdigest()
assert published['sha256'] == validation['rom_sha256'] == sha
assert validation['passed'] and validation['complete']
assert previous['id'] == 24 and previous['room_rom_id'] == 'MKSCALE1'
assert args.build > previous['build']
for name in published['passed_checks']:
    path = out / (name + '-checks.json')
    report = json.loads(path.read_text())
    assert report['passed'] and report['rom_sha256'] == sha, name
    shutil.copy2(path, stage / path.name)
shutil.copy2(out / 'published.json', stage / 'local-published.json')
shutil.copy2(out / 'validation.json', stage / 'validation.json')
shutil.copy2(root / 'tools/deploy_release.py', stage / 'deploy_release.py')
manifest = dict(room_rom_id='MKSCALE1', build=args.build,
    previous_build=previous['build'], previous_sha256=previous['sha256'],
    title='Mortal Kombat', version=f'{args.date} build {args.build}',
    file_name=rom.name, sha256=sha, size=rom.stat().st_size,
    release_notes=(stage / 'release-notes.txt').read_text(),
    required_checks=published['passed_checks'])
(stage / 'manifest.json').write_text(json.dumps(manifest, indent=2))
print(json.dumps(dict(stage=str(stage), sha256=sha, checks=len(published['passed_checks']))))
