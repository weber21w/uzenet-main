"""Compact local review snapshot: sources/evidence, no emulator trees or SD copies."""
from pathlib import Path
import hashlib,json,zipfile
root=Path(__file__).resolve().parents[1];base=root/'tests/build'
report=json.loads((root/'tests/spi_pacing_measurement.json').read_text())
assert not report.get('withdrawn'), 'Build 56 is withdrawn: its 16-clock pacing violates the hardware requirement'
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
assert sha(root/'default/JUMPNBMP.UZE')==report['rom_sha256']
files=set()
def add(path):
 p=(root/path).resolve();assert p.is_relative_to(root) and p.is_file(),path
 files.add(p.relative_to(root).as_posix())
for directory in ['assembly','kernel','gameplay','network','audio','scanlineMixer','videoModeRcProAm','data']:
 for p in (root/directory).rglob('*'):
  if p.is_file() and '__pycache__' not in p.parts:add(p)
for p in root.iterdir():
 if p.is_file() and p.suffix in ['.c','.h','.properties']:add(p)
for name in ['README.md','ASSEMBLY_MIGRATION.md','official-rom.json','default/Makefile','default/JUMPNBMP.UZE','default/JumpnBump.elf','default/JumpnBump.map','tests/spi_pacing_measurement.json','tests/avr_spi_bulk_test.c','tests/avr_spi_bulk_abi.S','tests/avr_core_runner.c','tests/run_avr_spi_bulk.py','tests/check_memory.py','tools/build_spi_bulk.py','tools/build_transport.py','tools/audit_assembly_link.py','tools/check_assembly_profile.py','tools/summarize_spi_pacing.py','tools/package_spi_pacing.py']:
 add(name)
for suffix in ['local','seed7','capacity','host','client','host-search','host-seed7']:
 for prefix in ['assembly55','spi56']:
  for name in ['results.json','attempts.csv']:add(f'tests/build/{prefix}-{suffix}/{name}')
for folder in ['spi56-client','assembly55-client']:
 add(f'tests/build/{folder}/attempts.csv.input.csv')
for folder in ['spi56-unit2','spi56-unit64','spi56-unit2-before','spi56-unit64-before','spi56-unit2-irq','spi56-unit64-irq','assembly56-audit']:
 add(f'tests/build/{folder}/results.json')
 if folder!='assembly56-audit':
  for name in ['runner.c','test.elf','spiram.s']:add(f'tests/build/{folder}/{name}')
for name in ['JUMPNBMP.UZE','JumpnBump.elf','spiram.o','build_spi_bulk.py']:add(f'tests/build/spi56-reference55/{name}')
for name in ['JUMPNBMP.UZE','JumpnBump.elf','audio.s']:add(f'tests/build/assembly55-reference54/{name}')
for pattern in ['spi56-*.log','assembly56-build.log']:
 for p in base.glob(pattern):add(p)
for name in ['pipelined_reads.py','host-native.log','irq-rejection.log','no-irq-unit.json']:add(f'tests/build/spi56-rejected/{name}')
for name in ['motion-browser.json','respawn-browser.json','live-release.json','release-symbols.txt']:add(f'tests/build/{name}')
manifest={'build':56,'rom_sha256':report['rom_sha256'],'purpose':'Local review snapshot, not a publication or a self-contained toolchain/runtime distribution. Emulator checkout and external Uzenet firmware remain dependencies. Historical incomplete assembly55-candidate directory is not included.','files':{name:sha(root/name) for name in sorted(files)}}
target=base/'JumpnBump-build56-review.zip'
with zipfile.ZipFile(target,'x',compression=zipfile.ZIP_DEFLATED,compresslevel=6) as archive:
 for name in sorted(files):archive.write(root/name,name)
 archive.writestr('ARCHIVE_MANIFEST.json',json.dumps(manifest,indent=2)+'\n')
with zipfile.ZipFile(target) as archive:
 assert archive.testzip() is None
 for name,expected in manifest['files'].items():assert hashlib.sha256(archive.read(name)).hexdigest()==expected,name
print(f'PASS {len(files)} files, {target.stat().st_size} bytes; source/ROM/evidence CRC and SHA verified: {target}')
