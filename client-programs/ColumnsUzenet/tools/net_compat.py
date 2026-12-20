from pathlib import Path
import hashlib
r = Path(__file__).resolve().parents[1]
paths = sorted(set(r.glob('*.c')) | set(r.glob('*.h')) | set((r/'data/graphics').glob('*.txt')) | set((r/'data/graphics').glob('*.inc')) | set((r/'data/sound').glob('*.inc')) | set((r/'network_kernel').glob('*.s')) | {r/'default/network.mk'})
h = hashlib.sha256()
for p in paths:
    if p.is_file():
        h.update(p.relative_to(r).as_posix().encode())
        h.update(p.read_bytes().replace(b'\r\n', b'\n'))
(r/'data/columns_net_compat.h').write_text('#define COLUMNS_NET_COMPAT 0x'+h.hexdigest()[:8]+'UL\n')
