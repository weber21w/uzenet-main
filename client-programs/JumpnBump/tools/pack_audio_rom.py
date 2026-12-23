"""Build the concatenated boot payload and packrom dependency properties.

The payload is intermediate only. Distribute the padded UZE emitted by packrom.
"""
from pathlib import Path
import sys

root = Path(__file__).resolve().parents[1]
payload, properties, base_info = map(Path, sys.argv[1:])

def pad(blob):
    return blob + bytes((-len(blob)) % 512)

vram = (root / 'data/mode18_row_vram.bin').read_bytes()
menu = (root / 'data/mode18_menu_vram.bin').read_bytes()
foreground = (root / 'data/mode18_foreground.bin').read_bytes()
assert len(vram) == len(menu) == 23232
assert len(foreground) == 11264
extra = (b'JNBAUD06' + bytes(504) + pad(vram) + pad(menu) + foreground
         + (root / 'data/audio/sfx_pcm.bin').read_bytes()
         + (root / 'data/audio/uzmod.bin').read_bytes())
payload.write_bytes(extra)
info = base_info.read_text()
assert not any(line.startswith('dependency=') for line in info.splitlines())
properties.write_text(info.rstrip() + '\ndependency=' + str(payload) + '\n')
print('Boot payload:', len(extra), 'bytes; package with packrom dependency support.')
