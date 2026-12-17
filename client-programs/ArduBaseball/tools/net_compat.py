#!/usr/bin/env python3
"""Separate network rooms for incompatible program or protocol builds."""
from pathlib import Path
import hashlib,sys
root=Path(__file__).resolve().parents[1]
files=[p for folder in ('Soccer','Uzebox','Baseball') for p in (root/folder).rglob('*')
       if p.suffix in ('.cpp','.c','.h','.S','.s','.inc') and p.name!='SoccerNetCompat.h']
files += [root/'Makefile',Path(__file__),root/'tools/patch_audio_boot.py']
h=hashlib.sha256()
h.update((sys.argv[1] if len(sys.argv)>1 else "57600").encode())
for p in sorted(files):
    h.update(p.relative_to(root).as_posix().encode()+b'\0'+p.read_bytes().replace(b'\r\n',b'\n'))
value=int.from_bytes(h.digest()[:4],'little')
text=f'#ifndef SOCCER_NET_COMPAT_H\n#define SOCCER_NET_COMPAT_H\n#define SOCCER_NET_COMPAT 0x{value:08x}UL\n#define SOCCER_ROM_BUILD 2UL\n#endif\n'
p=root/'Uzebox/SoccerNetCompat.h'
if not p.exists() or p.read_text()!=text:p.write_text(text)
