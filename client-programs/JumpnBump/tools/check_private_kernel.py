"""Verify archived pruning, upstream isolation and current native dependencies."""
from pathlib import Path
import hashlib,json,shlex,tarfile
root=Path(__file__).resolve().parents[1];kernel=root/'kernel'
manifest=json.loads((kernel/'UPSTREAM_MANIFEST.json').read_text())
pruned=json.loads((root/'kernel-reference/PRUNED.json').read_text())
shared=(root/'../../../uzebox-master/kernel').resolve()
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
archive=root/'kernel-reference/unused-upstream.tar.gz'
assert sha(archive)==pruned['archive_sha256']
removed=pruned['removed_files'];modified=[];shared_drift=[]
with tarfile.open(archive,'r:gz') as source:
 assert {v.name for v in source}==set(removed)
 for name,entry in manifest['files'].items():
  if not (shared/name).is_file() or sha(shared/name)!=entry['sha256']:shared_drift.append(name)
  if name in removed:
   assert not (kernel/name).exists(),name
   assert hashlib.sha256(source.extractfile(name).read()).hexdigest()==entry['sha256'],name
  elif sha(kernel/name)!=entry['sha256']:modified.append(name)
assert set(modified)=={'defines.h','uzebox.h','uzeboxCore.c','uzeboxVideoEngineCore.s'},modified
assert {p.relative_to(kernel).as_posix() for p in kernel.rglob('*') if p.is_file()}==set(pruned['retained_files'])
build=json.loads((root/'official-rom.json').read_text())['build']
log=(root/f'tests/build/assembly{build}-build.log').read_text()
links=[l for l in log.splitlines() if ' -o JumpnBump.elf' in l];assert links
objects=[v for v in shlex.split(links[-1]) if v.endswith('.o')]
assert {'controllers8.o','asm_support.o','uzeboxVideoEngineCore.o','spiram.o'}<=set(objects)
assert not any('avr-gcc ' in line and ' -c ' in line and '.c ' in line for line in log.splitlines())
for name in objects:
 dep=root/'default/dep'/(Path(name).name+'.d')
 if dep.exists():assert 'uzebox-master/kernel' not in dep.read_text().replace('\\','/'),name
for name in ['controllers8.o','uzeboxVideoEngineCore.o']:
 assert '../kernel/' in (root/'default/dep'/(name+'.d')).read_text(),name
support=(root/'assembly/support.s').read_text()
for name in ['startup.s','io_table.inc','uart_tx.s']:
 assert f'.include "../kernel/{name}"' in support
 assert f'../kernel/{name}' in (root/'assembly/production.mk').read_text()
report={'passed':True,'build':build,'original_upstream_files':len(manifest['files']),
        'archived_files':len(removed),'archived_source_bytes':pruned['removed_bytes'],
        'retained_private_files':len(pruned['retained_files']),
        'shared_kernel_unchanged':not shared_drift,'shared_kernel_drift_from_original_snapshot':shared_drift,
        'uses_shared_kernel_sources':False,'modified_upstream_files':sorted(modified),
        'linked_objects_checked':len(objects),'project_c_compilations':0,
        'archive_sha256':sha(archive),'rom_sha256':sha(root/'default/JUMPNBMP.UZE')}
(root/f'tests/build/kernel{build}-private-audit.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps(report,indent=2))
