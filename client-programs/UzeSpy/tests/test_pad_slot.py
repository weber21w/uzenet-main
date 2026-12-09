#!/usr/bin/env python3
from pathlib import Path
import subprocess,tempfile
root=Path(__file__).resolve().parents[1]
with tempfile.TemporaryDirectory() as td:
    td=Path(td); src=td/'in.uze'; out=td/'out.uze'
    h=bytearray(512);h[:6]=b'UZEBOX';program=bytes((i*9+7)&255 for i in range(12345));h[8:12]=len(program).to_bytes(4,'little');src.write_bytes(h+program+b'OLDPAD')
    subprocess.run(['python3',str(root/'tools/pad_uze_slot.py'),str(src),str(out)],check=True,capture_output=True,text=True)
    data=out.read_bytes();assert len(data)==61952;assert data[:512+len(program)]==bytes(h)+program;assert set(data[512+len(program):])=={0xff};assert int.from_bytes(data[8:12],'little')==len(program)
print('PASS: fixed 61,952-byte UZE slot generator')
