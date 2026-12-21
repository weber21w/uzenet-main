#!/usr/bin/env python3
"""Generate project-local kernel UART hook and deterministic room identity."""
from pathlib import Path
import hashlib
import sys

root = Path(__file__).resolve().parents[1]
kernel, output = map(Path, sys.argv[1:])
output.mkdir(parents=True, exist_ok=True)
source = (kernel/'uzeboxVideoEngineCore.s').read_text()
assert source.count('sync_end:') == 1
source = source.replace('sync_end:', 'sync_end:\n\tcall NetworkUartBlank\n')
(output/'uzeboxVideoEngineCore.s').write_text(source)
digest = hashlib.sha256(b'MegaLemmings v4 lockstep 1\0')
paths = sorted([*root.glob('*.c'), *root.glob('*.h'), *root.glob('*.s'),
                *root.glob('videoModeBumble/*'), *root.glob('network/**/*')])
for path in paths:
    if path.is_file():
        digest.update(path.relative_to(root).as_posix().encode()+b'\0'+path.read_bytes())
digest.update((root/'default/MEGALEMM.DAT').read_bytes())
(output/'network_compat.h').write_text('#define MEGALEMMINGS_NET_COMPAT '+','.join(map(str, digest.digest()[:4]))+'\n')
