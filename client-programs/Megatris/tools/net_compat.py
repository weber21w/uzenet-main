"""Fingerprint deterministic game code, assets, transport and build rules."""
import hashlib
from pathlib import Path
root = Path(__file__).resolve().parents[1]
out = root / 'data/mt_net_compat.h'
paths = set(root.glob('*.c')) | set(root.glob('*.h')) | set(root.glob('*.inc'))
for folder in ('data', 'network_kernel'):
    paths.update(p for p in (root / folder).rglob('*') if p.suffix in ('.h', '.s', '.inc'))
paths.add(root / 'default/Makefile')
h = hashlib.sha256()
for p in sorted(paths - {out}):
    h.update(p.relative_to(root).as_posix().encode())
    h.update(p.read_bytes().replace(b'\r\n', b'\n'))
content = '#define MT_NET_COMPAT 0x' + h.hexdigest()[:8] + 'UL\n'
if not out.exists() or out.read_text() != content:
    out.write_text(content)
