#!/usr/bin/env python3
"""Round-trip all three deployment patches against the updated local Room source."""
from pathlib import Path
import difflib, shutil, subprocess, sys, tempfile
ROOT=Path(__file__).resolve().parents[1]
source=Path(sys.argv[1]).read_bytes().decode('utf-8').replace('\r\n','\n').encode()
patches=[ROOT/'tools'/('uzenet_rcproam_'+name+'.patch') for name in ['profile','server_fixes','disconnect']]
git=shutil.which('git'); assert git
with tempfile.TemporaryDirectory(prefix='room-patch-check-',dir=ROOT/'default') as td:
    directory=Path(td).resolve(); assert directory.is_relative_to((ROOT/'default').resolve())
    target=directory/'uzenet-room/uzenet-room-server.c'; target.parent.mkdir()
    target.write_bytes(source)
    for patch in reversed(patches):
        subprocess.run([git,'-c','core.autocrlf=false','apply','--reverse','--whitespace=nowarn',str(patch)],cwd=directory,check=True)
    assert b"{'R','C','P','R','O','A','M','1'}" not in target.read_bytes()
    for patch in patches:
        subprocess.run([git,'-c','core.autocrlf=false','apply','--whitespace=nowarn',str(patch)],cwd=directory,check=True)
    if target.read_bytes()!=source:
        print(''.join(difflib.unified_diff(source.decode().splitlines(True),
              target.read_text(encoding='utf-8').splitlines(True),n=1)))
        raise AssertionError('Patch round trip differs')
print('PASS profile, TLS/leave and disconnect patches apply in documented order and reproduce tested source')
