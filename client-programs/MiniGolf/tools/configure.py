#!/usr/bin/env python3
"""Compatibility covers gameplay, assets and transport for the ghost-ball rules."""
from pathlib import Path
import hashlib
import json
root = Path(__file__).resolve().parents[1]
sources = [root/p for p in ('MiniGolf.c','MiniGolf.h','MgNet.c','MgNet.h','MgControls.c','MgControls.h','MgKeyboard.c','MgKeyboard.h','MgText.c','MgText.h','MgRaster.c','MgRaster.h','circle_rows.inc','data.inc')]
sources += [root/'Makefile']
sources += sorted((root/'network').glob('un_*.c'))
sources += sorted((root/'network').glob('un_*.h'))
sources += [root/'kernel/videoMode22/videoMode22.s']
digest = hashlib.sha256()
for path in sources:
    digest.update(str(path.relative_to(root)).encode()+b'\0'+path.read_bytes().replace(b'\r\n',b'\n'))
net = root/'network'
net.mkdir(exist_ok=True)
metadata = json.loads((root/'official-rom.json').read_text())
(net/'compat.h').write_text('#define MG_NET_COMPAT 0x'+digest.hexdigest()[:8]+'UL\n')
(net/'build.h').write_text('#define MG_BUILD '+str(metadata['build'])+'UL\n')
