from pathlib import Path
import hashlib,sys
r=Path(__file__).resolve().parents[1]
h=hashlib.sha256()
files=sorted([*r.glob('*.c'),*r.glob('*.h'),*r.glob('network_kernel/*'),*r.glob('data/*.inc'),r/'Makefile'])
for p in files:
    if p.name=='network_compat.h':continue
    h.update(p.relative_to(r).as_posix().encode()+b'\0'+p.read_bytes())
if len(sys.argv)>3:
    kernel,firmware=map(Path,sys.argv[1:3])
    h.update(sys.argv[3].encode())
    for root,paths in ((kernel,[*kernel.glob('*.h'),*kernel.glob('*.c'),
        kernel/'uzeboxVideoEngineCore.s',kernel/'uzeboxSoundEngineCore.s',kernel/'spiram.s',
        *kernel.glob('videoMode2/*'),*kernel.glob('petitfatfs/*')]),
        (firmware,[*firmware.glob('client/un_minimal*'),*firmware.glob('client/un_uart_avr*'),
        firmware/'include/un_wire.h'])):
        for p in sorted(paths):
            if p.is_file():h.update(p.relative_to(root).as_posix().encode()+b'\0'+p.read_bytes())
out=r/'data/network_compat.h'
value='/* Generated rules/assets/build fingerprint. */\n#define Z_COMPAT_BYTES '+','.join(str(v) for v in h.digest()[:4])+'\n'
if not out.exists() or out.read_text()!=value:out.write_text(value)
