#!/usr/bin/env python3
from __future__ import annotations
import argparse, hashlib
from pathlib import Path


def md5(path: Path) -> str:
    h=hashlib.md5()
    with path.open('rb') as f:
        while True:
            b=f.read(1024*1024)
            if not b: break
            h.update(b)
    return h.hexdigest()


def main() -> int:
    ap=argparse.ArgumentParser()
    ap.add_argument('original', type=Path)
    ap.add_argument('output', type=Path)
    ap.add_argument('--grub', type=Path, required=True)
    ap.add_argument('--uzenet-root', type=Path, required=True)
    ns=ap.parse_args()
    entries=[]
    if ns.original.exists():
        for raw in ns.original.read_text(encoding='utf-8', errors='replace').splitlines():
            parts=raw.split(None,1)
            if len(parts)!=2 or len(parts[0])!=32:
                continue
            name=parts[1].lstrip('*')
            if name.startswith('./'): name=name[2:]
            if name in ('boot/grub/grub.cfg',) or name.startswith('uzenet/'):
                continue
            entries.append((parts[0].lower(),name))
    entries.append((md5(ns.grub),'boot/grub/grub.cfg'))
    for p in sorted(ns.uzenet_root.rglob('*')):
        if p.is_file():
            entries.append((md5(p),'uzenet/'+p.relative_to(ns.uzenet_root).as_posix()))
    # Stable ordering makes the remaster reproducible apart from the base ISO itself.
    entries.sort(key=lambda x:x[1])
    ns.output.write_text(''.join(f'{digest}  ./{name}\n' for digest,name in entries),encoding='utf-8')
    return 0

if __name__=='__main__': raise SystemExit(main())
