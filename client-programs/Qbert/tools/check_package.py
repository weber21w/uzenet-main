#!/usr/bin/env python3
"""Validate the one-file packrom dependency layout and normalize its old EOF bug."""
import hashlib, json, struct, zlib
from pathlib import Path
root=Path(__file__).resolve().parents[1]
p=root/'default/Qbert.uze';b=p.read_bytes()
assert b[:6]==b'UZEBOX'
n=struct.unpack_from('<I',b,8)[0]
crc=struct.unpack_from('<I',b,334)[0]
dep=struct.unpack_from('<I',b,405)[0]
end=512+61440+dep
if len(b)==end+1 and b[-1:]==b'\xff':
    b=b[:end];p.write_bytes(b)  # Old packrom loops once past dependency EOF.
assert len(b)==end,(len(b),end)
assert n<=61440 and zlib.crc32(b[512:512+n])==crc
assert b'UZROMID1QBERTCP1' in b[512:512+n]
assert b[512+n:512+61440]==b'\xff'*(61440-n)
assert b[512+61440:]==(root/'default/assets.dat').read_bytes()
report=dict(bytes=len(b),program_bytes=n,dependency_bytes=dep,sha256=hashlib.sha256(b).hexdigest(),runtime_files=['Qbert.uze'])
(root/'verification/package.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps(report))
