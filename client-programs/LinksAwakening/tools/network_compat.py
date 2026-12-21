"""Fingerprint the game protocol and assets for UzeNet matchmaking."""
import hashlib
from pathlib import Path
root=Path(__file__).resolve().parents[1];out=root/'default/combat'
paths=[root/n for n in ('network.h','link.h','coop.h','combat.c','opening.h','objects.h','intro.h','save.h','chat.h','tiles.s','controls.h')]+[out/'options.h']
paths+=[root/'cache.h']
paths+=sorted(p for p in (root/'kernel').rglob('*') if p.is_file() and p.suffix.lower() in ('.c','.h','.s','.inc'))
paths+=sorted([*out.glob('*.DAT'),*out.glob('*.GBR')])
h=hashlib.sha256()
for path in paths:
    h.update(path.name.encode()+b'\0');h.update(path.read_bytes())
value=int.from_bytes(h.digest()[:4],'little')
path=out/'network-id.h';text=f'#define NETWORK_COMPAT 0x{value:08x}UL\n'
if not path.exists() or path.read_text()!=text:path.write_text(text)
