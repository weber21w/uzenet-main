"""Check the actual self-contained UZE's identity and dependency boundaries."""
from pathlib import Path
import json,struct
r=Path(__file__).resolve().parents[1]
meta=json.loads((r/'official-rom.json').read_text())
p=(r/'default/RcProAm.uze').read_bytes()
assert p[:6]==b'UZEBOX'
size=struct.unpack_from('<I',p,8)[0];assert 0<size<=61440
base=512+61440
assert p[512+size:base]==b'\xff'*(61440-size)
assert struct.unpack_from('<I',p,0x195)[0]==len(p)-base
marker=b'UZROMID1'+meta['room_rom_id'].encode()+struct.pack('<I',meta['build'])
assert p[512:512+size].count(marker)==1
payload=(r/'audio/title.ad4').read_bytes()+b''.join((r/'assets'/name).read_bytes() for name in ('gui_bank.bin','track_catalog.bin','results_bank.bin'))
assert p[base:]==payload
print('PASS official identity, flash limit, FF padding, declared dependency and complete SD payload')
