"""Generate the project-local mixer and matching-ROM identity; shared files stay untouched."""
from pathlib import Path
import hashlib
import sys

ROOT=Path(__file__).resolve().parents[1]
OUT=ROOT/'default/net-kernel'
OUT.mkdir(exist_ok=True)

def write(path,text):
    if not path.exists() or path.read_text()!=text:path.write_text(text)

core=(ROOT.parents[1]/'kernel/uzeboxSoundEngineCore.s').read_text()
assert core.count('#include "soundMixerInline.s"')==1
write(OUT/'uzeboxSoundEngineCore.s',core.replace('#include "soundMixerInline.s"',
                                               '#include "barbarian_inline_net.s"'))
mixer=(ROOT.parents[1]/'kernel/soundMixerInline.s').read_text()
start=mixer.index('update_sound:')
slot=(ROOT/'network/uart_slot.S').read_text()
pcm=(ROOT/'network/pcm_slot.S').read_text().replace('/* UART_SLOT */',slot)
write(OUT/'barbarian_inline_net.s',mixer[:start]+pcm+'\n')
digest=hashlib.sha256(b'Barbarian UzeNet rollback v1; 50Hz; 4 predicted frames\0')
for folder in (ROOT,ROOT/'network',ROOT/'data'):
    for path in sorted(folder.iterdir()):
        if path.is_file() and path.suffix.lower() in ('.c','.h','.inc','.s','.dat'):
            if path.name=='network_compat.h':continue
            digest.update(path.relative_to(ROOT).as_posix().encode()+b'\0'+path.read_bytes())
write(OUT/'network_compat.h','#define BARB_NET_COMPAT_BYTES '+','.join(map(str,digest.digest()[:4]))+'\n')
