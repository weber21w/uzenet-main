from pathlib import Path
import hashlib,json,struct,zlib
root=Path(__file__).resolve().parents[2];p=root/'native/Qbert-native.uze';b=p.read_bytes()
n=struct.unpack_from('<I',b,8)[0];dep=struct.unpack_from('<I',b,405)[0];end=512+61440+dep
if len(b)==end+1 and b[-1:]==b'\xff':b=b[:-1];p.write_bytes(b)
assert b[:6]==b'UZEBOX' and len(b)==end and n<=61440
assert zlib.crc32(b[512:512+n])==struct.unpack_from('<I',b,334)[0]
assert b'UZROMID1QBERTNT1' in b[512:512+n] and b[512+n:61952]==b'\xff'*(61440-n)
assert b[61952:]==(root/'native/assets.dat').read_bytes()
out=dict(bytes=len(b),program_bytes=n,dependency_bytes=dep,sha256=hashlib.sha256(b).hexdigest(),runtime_files=['Qbert-native.uze'])
(root/'verification/native-package.json').write_text(json.dumps(out,indent=2)+'\n');print(json.dumps(out))
