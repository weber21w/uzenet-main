#!/usr/bin/env python3
"""Stage current shared client copies in a clean Uzenet source snapshot.

Only vendored transport/helper files are changed. Production folders and release
catalogs are untouched. A patch and exact provenance manifest make review easy.
"""
import argparse
import difflib
import hashlib
import json
from pathlib import Path
import sys
sys.path.insert(0,str(Path(__file__).parent))
from audit_uzenet_catalog import CANON,source_files

def sha(b):return hashlib.sha256(b).hexdigest()
def main():
 p=argparse.ArgumentParser(description=__doc__)
 p.add_argument('--source',type=Path,required=True)
 p.add_argument('--commit',required=True)
 p.add_argument('--output',type=Path,required=True)
 a=p.parse_args();root=a.source.resolve();changes=[];patch=[]
 for project in sorted((root/'client-programs').iterdir()):
  if not project.is_dir():continue
  for f in source_files(project):
   if f.name not in CANON:continue
   source=root/CANON[f.name]
   if not source.is_file():continue
   before=f.read_bytes();after=source.read_bytes()
   if before.replace(b'\r\n',b'\n')==after.replace(b'\r\n',b'\n'):continue
   rel=str(f.relative_to(root));f.write_bytes(after)
   changes.append({'path':rel,'canonical':CANON[f.name],'old_sha256':sha(before),'new_sha256':sha(after)})
   patch.extend(difflib.unified_diff(before.decode().splitlines(True),after.decode().splitlines(True),fromfile='a/'+rel,tofile='b/'+rel))
 # The coordinated billiards pair pins source hashes, while keeping its
 # established simulation and wire compatibility ID. Refresh changed helper
 # hashes in that contract together for both clients.
 for project in ('3dBilliards','Uze8Ball'):
  f=root/'client-programs'/project/'shared-core.json'
  if not f.exists():continue
  before=f.read_bytes();m=json.loads(before);dirty=False
  for c in changes:
   prefix='client-programs/'+project+'/'
   if c['path'].startswith(prefix):
    rel=c['path'][len(prefix):]
    if rel in m.get('sources',{}):m['sources'][rel]=c['new_sha256'];dirty=True
  if dirty:
   after=(json.dumps(m,indent=2)+'\n').encode();f.write_bytes(after);rel=str(f.relative_to(root))
   changes.append({'path':rel,'canonical':None,'old_sha256':sha(before),'new_sha256':sha(after)})
   patch.extend(difflib.unified_diff(before.decode().splitlines(True),after.decode().splitlines(True),fromfile='a/'+rel,tofile='b/'+rel))
 a.output.mkdir(parents=True,exist_ok=True)
 (a.output/'shared-clients.patch').write_text(''.join(patch))
 (a.output/'shared-clients.json').write_text(json.dumps({'base_commit':a.commit,'staged_source':str(root),'scope':'Shared client synchronization only; game build/runtime/publication checks remain separate.','changes':changes},indent=2)+'\n')
 print(json.dumps({'changed_files':len(changes),'projects':sorted({c['path'].split('/')[1] for c in changes})}))
if __name__=='__main__':main()
