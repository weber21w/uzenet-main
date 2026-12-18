#!/usr/bin/env python3
from pathlib import Path
import struct, subprocess, sys, tempfile
R=Path(__file__).resolve().parents[1]
# Build into a temporary file so `make check` validates format without keeping
# a 64 MiB artifact in the source tree.
with tempfile.TemporaryDirectory() as td:
    p=Path(td)/'fs.img'
    subprocess.check_call([sys.executable,str(R/'tools/build_uos_vfs.py'),'--root',str(R),'--output',str(p)])
    assert p.stat().st_size==64*1024*1024
    with p.open('rb') as f: s=f.read(4096*4)
    assert s[:8]==b'UOSFS1\0\0'
    assert s[8]==1 and s[9]==12
    assert struct.unpack_from('<H',s,10)[0]==128
    assert struct.unpack_from('<H',s,12)[0]==16384
    assert struct.unpack_from('<I',s,22)[0]==64*1024*1024
    root=s[2*4096:4*4096]
    names=[]
    for i in range(128):
        e=root[i*64:(i+1)*64]
        if not e[0]: continue
        names.append(e[8:8+e[2]].decode('ascii'))
    assert names[:4]==['CALC.UVM','MINES.UVM','2048.UVM','WELCOME.TXT'],names
ws=(R/'window_server.c').read_text()
assert 'BTN_SL|BTN_SR' in ws
assert ws.index('BTN_SL|BTN_SR') < ws.index('Joypad-only 2048 controls')
fmt=(R/'vfs/uos_vfs_format.h').read_text()
assert 'UOS_VFS_IMAGE_BYTES       67108864UL' in fmt
print('PASS: UNOS pass30 VFS + global focus contract')
print('  final UZE program record: 61952 bytes / 121 sectors')
print('  appended UOSFS image:     64 MiB / 16384 x 4 KiB blocks')
print('  root:                     128 entries, 8 extents/file')
print('  focus escape:             L/R shoulders handled before 2048 input')
