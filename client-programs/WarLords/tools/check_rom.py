#!/usr/bin/env python3
from pathlib import Path
import struct,subprocess,sys
root=Path(__file__).resolve().parents[1];rom=Path(sys.argv[1]).read_bytes();payload=(root/'data/payload.bin').read_bytes()
assert rom[:6]==b'UZEBOX'
assert struct.unpack_from('<I',rom,405)[0]==len(payload)
assert rom[512+61440:]==payload
sections=subprocess.check_output(['avr-size','-A',sys.argv[2]],text=True)
sizes={line.split()[0]:int(line.split()[1]) for line in sections.splitlines() if line.startswith('.')}
flash=sum(sizes.get(s,0) for s in ('.text','.data'));ram=sum(sizes.get(s,0) for s in ('.data','.bss','.noinit'))
assert flash<=61440 and ram<=3712,(flash,ram)
print(f'Verified single padded UZE: {len(rom)} bytes; flash {flash}/61440; static SRAM {ram}/4096')
