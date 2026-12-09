"""Stage reproducible Room/module/game sources and built-in assets, no provisioning."""
from pathlib import Path
import hashlib,json,tarfile,sys
fw=Path(__file__).resolve().parents[1];root=fw.parent;game=root/'client-programs/RCF1';out=fw/'build/reconnect'
files=set()
text={'.c','.h','.inc','.s','.S','.py','.js','.md','.json','.ld','.properties','.defaults'}
for folder in ['include','src','firmware','client','server','tests','tools']:
    files.update(p for p in (fw/folder).rglob('*') if p.is_file() and (p.suffix in text or p.name in ['Makefile','Kconfig']))
files.update(fw.glob('*.md'));files.update(fw.glob('*.json'))
for folder in ['uzenet-browser','uzenet-room','uzenet-identity','uzenet-audit']:
    files.update(p for p in (root/folder).glob('*') if p.is_file() and (p.suffix in text or p.name=='Makefile'))
files.update((root/'uzenet-api').glob('*.py'))
files.add(root/'uzenet-api/schema.sql');files.add(root/'uzenet-api/tests/test_registration.py')
files.add(root/'uzenet-common/uzenet_preferences.py')
files.update(p for p in game.glob('*') if p.is_file() and p.suffix in text)
files.add(game/'default/Makefile')
files.add(root/'uzenet-site/try/uzenet.js')
for folder in ['assets','audio','videoModeRcProAm','scanlineMixer','tools']:
    files.update(p for p in (game/folder).rglob('*') if p.is_file() and (p.suffix in text or p.suffix in {'.bin','.ad4'}))
kernel=root.parent/'uzebox-master/kernel'
files.update(p for p in kernel.rglob('*') if p.is_file() and p.suffix in {'.c','.h','.s','.inc'})
files.add(root.parent/'uzebox-master/bin/packrom')
files.add(root/'uzenet-uzebox-client/tools/uzenet_rom_metadata.py');files.add(root/'uzenet-uzebox-client/uzenet_rom_identity.h')
manifest={p.relative_to(root.parent).as_posix():hashlib.sha256(p.read_bytes()).hexdigest() for p in sorted(files)}
delta='--delta' in sys.argv
baseline=json.loads((out/'source-manifest.json').read_text()) if delta else {}
selected=[p for p in sorted(files) if not delta or baseline.get(p.relative_to(root.parent).as_posix())!=manifest[p.relative_to(root.parent).as_posix()]]
archive_path=out/('source-updates.tar.gz' if delta else 'source.tar.gz')
with tarfile.open(archive_path,'w:gz') as archive:
    for p in selected:
        def mode(info):
            if p==root.parent/'uzebox-master/bin/packrom':info.mode=0o755
            return info
        archive.add(p,arcname=p.relative_to(root.parent).as_posix(),recursive=False,filter=mode)
(out/('current-source-manifest.json' if delta else 'source-manifest.json')).write_text(json.dumps(manifest,indent=2)+'\n')
print(len(selected),'files;',archive_path.stat().st_size,'bytes')
