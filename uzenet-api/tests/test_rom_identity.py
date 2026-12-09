#!/usr/bin/env python3
from pathlib import Path
import re, sys
PROJECT=Path(__file__).resolve().parent.parent
ROOT=PROJECT.parent
sys.path.insert(0,str(PROJECT))
from rom_identity import MAGIC, MARKER_BYTES, RomIdentityError, extract_uze_identity, validate_uze_identity

header=(ROOT/'uzenet-uzebox-client/uzenet_rom_identity.h').read_text()
magic=re.search(r'^#define\s+UZENET_ROM_IDENTITY_MAGIC\s+"([^"]+)"',header,re.M)
size=re.search(r'^#define\s+UZENET_ROM_IDENTITY_BYTES\s+(\d+)u',header,re.M)
assert magic and magic.group(1).encode('ascii') == MAGIC
assert size and int(size.group(1)) == MARKER_BYTES == 20

def uze(payload:bytes)->bytes:
    h=bytearray(512); h[:6]=b'UZEBOX'; h[8:12]=len(payload).to_bytes(4,'little'); return bytes(h)+payload

marker=MAGIC+b'GAME0001'+(0x12345678).to_bytes(4,'little')
identity=extract_uze_identity(uze(b'abc'+marker+b'def'))
assert identity and identity.room_rom_id=='GAME0001' and identity.build==0x12345678
assert validate_uze_identity(uze(marker),'GAME0001',0x12345678) is True
assert extract_uze_identity(uze(b'legacy')) is None
try: validate_uze_identity(uze(marker),'OTHER001',0x12345678)
except RomIdentityError as exc: assert 'Room ROM ID' in str(exc)
else: raise AssertionError('wrong ID accepted')
try: validate_uze_identity(uze(marker),'GAME0001',2)
except RomIdentityError as exc: assert 'ROM build' in str(exc)
else: raise AssertionError('wrong build accepted')
try: extract_uze_identity(uze(MAGIC+b'123'))
except RomIdentityError as exc: assert 'truncated' in str(exc)
else: raise AssertionError('truncated marker accepted')
try: extract_uze_identity(uze(marker+MAGIC+b'GAME0002'+(2).to_bytes(4,'little')))
except RomIdentityError as exc: assert 'conflicting' in str(exc)
else: raise AssertionError('conflicting markers accepted')
print('PASS: C/AVR and Python UZROMID1 contracts stay byte-for-byte synchronized')
