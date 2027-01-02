from pathlib import Path
import hashlib,json,struct,zlib,subprocess
root=Path(__file__).resolve().parents[2];p=root/'mode74/Qbert-mode74-probe.uze';b=p.read_bytes()
n=struct.unpack_from('<I',b,8)[0];dep=struct.unpack_from('<I',b,405)[0];end=512+61440+dep
if len(b)==end+1 and b[-1:]==b'\xff':b=b[:-1];p.write_bytes(b)
assert b[:6]==b'UZEBOX' and len(b)==end and n<=61440
assert zlib.crc32(b[512:512+n])==struct.unpack_from('<I',b,334)[0]
assert b'UZROMID1QBERTM74' in b[512:512+n] and b[512+n:61952]==b'\xff'*(61440-n)
assert b[61952:]==(root/'mode74/assets.dat').read_bytes()
symbols=subprocess.check_output(['avr-nm','-n',str(root/'mode74/Qbert-mode74-probe.elf')],text=True)
end=int(next(line.split()[0] for line in symbols.splitlines() if line.endswith(' _end')),16)&65535
assert end<=0x900,('Ordinary BSS overlaps fixed VRAM',hex(end))
assets=(root/'mode74/assets.bin').read_bytes()
assert b[512+0x8000:512+0x8000+len(assets)]==assets
out=dict(bytes=len(b),program_bytes=n,dependency_bytes=dep,sha256=hashlib.sha256(b).hexdigest(),runtime_files=['Qbert-mode74-probe.uze'])
(root/'verification/mode74-package.json').write_text(json.dumps(out,indent=2)+'\n');print(json.dumps(out))
