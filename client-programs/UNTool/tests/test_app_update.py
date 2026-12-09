import struct, subprocess, sys, tempfile, zlib
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'tools'))
from build_app_update import build,TABLE_CRC

def table(profile):
    rows=[(1,0,0x9000,0x2000,'otadata')]
    if profile==1:
        rows += [(1,2,0xb000,0x5000,'nvs'),(0,0x10,0x10000,0xd0000,'ota_0'),(0x40,0,0xe0000,0x20000,'at_customize')]
    else:
        rows += [(0,0x10,0x10000,0xe0000,'ota_0'),(0x40,0,0xf0000,0x20000,'at_customize'),(0,0x11,0x110000,0xe0000,'ota_1'),(1,2,0x1f0000,0x10000,'nvs')]
    data=b''.join(struct.pack('<HBBII16sI',0x50aa,t,s,o,n,name.encode(),0) for t,s,o,n,name in rows)
    return data+b'\xff'*(3072-len(data))

with tempfile.TemporaryDirectory(prefix='untool-app-test-') as directory:
    root=Path(directory)
    for profile in (1,2):
        part=table(profile);assert zlib.crc32(part)==TABLE_CRC[profile]
        app=b'\xe9'+bytes((i*7)&255 for i in range(5000))
        package=root/f'UZTLS{profile}.UPD';partfile=root/f'table{profile}.bin'
        package.write_bytes(build(app,part,profile,0x12345678));partfile.write_bytes(part)
        subprocess.run([sys.argv[1],str(package),str(partfile)],check=True)
        for bad_app,bad_table,bad_profile in [(b'',part,profile),(b'x',part,profile),(b'\xe9'*0xe0001,part,profile),(app,part[:-1],profile),(app,part,3)]:
            try:build(bad_app,bad_table,bad_profile,0x12345678)
            except ValueError:pass
            else:raise AssertionError('invalid package accepted')
print('PASS: exact SDK partition fixtures, both flash profiles, package bounds and protected-region update regressions')
