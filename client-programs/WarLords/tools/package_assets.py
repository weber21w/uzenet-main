#!/usr/bin/env python3
"""Append one self-contained asset capsule using packrom dependency= support."""
from pathlib import Path
import hashlib,re,struct
root=Path(__file__).resolve().parents[1]
parts=[]
for name in ('field-tiles.inc','sprite-tiles.inc','title-tiles.inc'):
 data=(root/'data'/name).read_text();parts.append(bytes(int(n,16) for n in re.findall(r'0x([0-9a-fA-F]{2})',data)))
source=b''.join((root/name).read_bytes() for name in ('WarLords.c','WarLords.h','Game.c','Controls.c','Controls.h','Assets.c','Assets.h','Authority.c','Authority.h','Flight.c','Flight.h','Uzenet.c','Uzenet.h','data/fort_index.inc'))
digest=hashlib.sha256(source+b''.join(parts)).digest()
(root/'data/network_compat.h').write_text('#define WL_NETWORK_COMPAT 0x%08xUL\n'%int.from_bytes(digest[:4],'little'))
capsule=b'WLASSET1'+digest
for data in parts:capsule+=struct.pack('<I',len(data))+data
(root/'data/payload.bin').write_bytes(capsule)
