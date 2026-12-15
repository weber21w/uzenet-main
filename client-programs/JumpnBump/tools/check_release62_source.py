"""Clean-build the downloadable source archive, then bind that result to staging."""
from pathlib import Path
import hashlib,json,subprocess,tarfile,tempfile
root=Path(__file__).resolve().parents[1];release=root/'tests/build/release62'
archive=release/'downloads/source.tar.gz'
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
expected='a2cbeec1558e242365d871e0d00b1dae1543d5b06e2d430c28d7d735cfa2ad74'
manifest=json.loads((release/'manifest.json').read_text())
assert sha(archive)==manifest['downloads/source.tar.gz']
inputs=json.loads((release/'source-manifest.json').read_text())
with tempfile.TemporaryDirectory(prefix='jnb-release62-clean-') as tmp:
    workspace=Path(tmp)
    with tarfile.open(archive,'r:gz') as source:
        assert {entry.name for entry in source}==set(inputs)
        for entry in source:
            assert entry.isfile() and not entry.name.startswith('/') and '..' not in Path(entry.name).parts
            assert hashlib.sha256(source.extractfile(entry).read()).hexdigest()==inputs[entry.name]
        source.extractall(workspace)
    uzebox=workspace/'uzebox-master';(uzebox/'bin').mkdir()
    subprocess.run(['g++','-O2','-DLINUX',uzebox/'tools/packrom/packrom.cpp','-o',uzebox/'bin/packrom'],check=True)
    game=workspace/'uzenet-master/client-programs/JumpnBump'
    with (release/'source-rebuild.log').open('w') as log:
        subprocess.run(['make','-C',str(game/'default'),'all'],stdout=log,stderr=subprocess.STDOUT,check=True)
    assert sha(game/'default/JUMPNBMP.UZE')==expected,'Clean source archive produced a different cartridge'
report={'passed':True,'build':62,'source_sha256':sha(archive),'rom_sha256':expected,
        'clean_archive_build_byte_identical':True,'source_files_verified':len(inputs)}
(release/'source-reproduction.json').write_text(json.dumps(report,indent=2)+'\n')
validation=json.loads((release/'validation.json').read_text())
validation['source_archive_reproduces_rom']=True
(release/'validation.json').write_text(json.dumps(validation,indent=2)+'\n')
manifest={p.relative_to(release).as_posix():sha(p) for p in release.rglob('*') if p.is_file() and p.name!='manifest.json'}
(release/'manifest.json').write_text(json.dumps(manifest,indent=2)+'\n')
print('PASS clean downloadable-source rebuild produces byte-identical build-62 cartridge:',expected)
