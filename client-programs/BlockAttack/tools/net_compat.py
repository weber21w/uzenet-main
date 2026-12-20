"""Fingerprint the game, rules, assets and private kernel overlay."""
import hashlib
from pathlib import Path

root = Path(__file__).resolve().parents[1]
out = root / 'data/ba_net_compat.h'
paths = set(root.glob('*.c')) | set(root.glob('*.h'))
for folder in ('data', 'kernel_patch/blockattackMode20', 'network_kernel'):
    paths.update(p for p in (root / folder).rglob('*') if p.suffix in ('.c', '.h', '.s', '.inc'))
paths.add(root / 'default/network.mk')
h = hashlib.sha256()
for p in sorted(paths - {out}):
    h.update(p.relative_to(root).as_posix().encode())
    h.update(p.read_bytes().replace(b'\r\n', b'\n'))
content = '#define BA_NET_COMPAT 0x' + h.hexdigest()[:8] + 'UL\n'
if not out.exists() or out.read_text() != content:
    out.write_text(content)
