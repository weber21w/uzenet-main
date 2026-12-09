#!/usr/bin/env python3
from pathlib import Path
import json, subprocess, tempfile
root=Path(__file__).resolve().parents[1]
header=(root/'uzenet_rom_identity.h').read_text()
assert '#define UZENET_ROM_IDENTITY_MAGIC "UZROMID1"' in header
assert '#define UZENET_ROM_IDENTITY_BYTES 20u' in header
assert 'build_le[4]' in header
assert 'UZENET_ROM_IDENTITY_DEFINE' in header
assert 'UZENET_ROM_IDENTITY_KEEP' in header
script=root/'tools/uzenet_rom_metadata.py'
with tempfile.TemporaryDirectory() as td:
    meta=Path(td)/'official-rom.json'
    meta.write_text(json.dumps({'room_rom_id':'GAME0001','title':'Game','file_name':'GAME.UZE','build':123}))
    out=subprocess.check_output(['python3',str(script),str(meta),'--field','build'],text=True).strip()
    assert out=='123'
    meta.write_text(json.dumps({'room_rom_id':'SHORT','title':'Game','file_name':'GAME.UZE','build':1}))
    bad=subprocess.run(['python3',str(script),str(meta),'--field','build'],capture_output=True,text=True)
    assert bad.returncode != 0 and '8 printable ASCII bytes' in (bad.stderr+bad.stdout)
print('PASS: shared 20-byte UZROMID1 marker and official-rom.json validator contract')
