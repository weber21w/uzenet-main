"""Fingerprint local game rules/assets plus the shared UART-v4 client ABI."""
from pathlib import Path
import hashlib,os
R=Path(__file__).resolve().parents[1];F=Path(os.environ.get('UZENET_FIRMWARE',str(R.parents[1]/'custom-firmware')))
paths=list(R.glob('*.c'))+list(R.glob('*.h'))+[R/'default/Makefile']+list((R/'scanlineMixer').glob('*.s'))+list((R/'videoModeRcProAm').glob('*.s'))+list(R.glob('*.s'))+list((R/'assets').glob('*.bin'))+[R/'audio/title.ad4',F/'client/un_minimal.h',F/'client/un_minimal_avr.S',F/'include/un_wire.h']
paths.append(R/'assets/sprite_opacity.inc')
# Windows Path ordering folds case; Linux ordering does not. Text generators
# also use their host's newlines. Equivalent builds must agree on both hosts.
paths.sort(key=lambda p: ('game',p.relative_to(R).as_posix()) if R in p.parents else ('firmware',p.relative_to(F).as_posix()))
h=hashlib.sha256()
for p in paths:
    data=p.read_bytes()
    if p.suffix in ('.c','.h','.s','.S','.inc') or p.name=='Makefile':data=data.replace(b'\r\n',b'\n')
    h.update(p.name.encode()+b'\0'+data)
text='#pragma once\n#define RCF1_NET_COMPAT 0x'+h.hexdigest()[:8]+'UL\n'
p=R/'assets/network_compat.h'
if not p.exists() or p.read_text()!=text:p.write_text(text)
print('RCF1 snapshot compatibility '+h.hexdigest()[:8])
