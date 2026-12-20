from pathlib import Path
import struct,subprocess,sys,tempfile,zlib
root=Path(__file__).resolve().parents[1]
with tempfile.TemporaryDirectory(prefix='uos-bundle-') as d:
    p=Path(d);program=b'\x00\x00\xff\xcf';head=bytearray(512);head[:6]=b'UZEBOX'
    struct.pack_into('<I',head,8,len(program));struct.pack_into('<I',head,0x14e,zlib.crc32(program)&0xffffffff)
    (p/'rom.uze').write_bytes(head+program)
    with (p/'fs.img').open('wb') as f:f.write(b'UOSFS1\0\0');f.truncate(64*1024*1024)
    command=[sys.executable,str(root/'tools/bundle_uos.py'),'--rom',str(p/'rom.uze'),
             '--vfs',str(p/'fs.img'),'--output',str(p/'UNOS.UZE')]
    subprocess.run(command,check=True,stdout=subprocess.DEVNULL)
    assert (p/'UNOS.UZE').stat().st_size==61952+64*1024*1024
    with (p/'UNOS.UZE').open('rb') as f:
        h=f.read(512);assert struct.unpack_from('<I',h,8)[0]==4
        assert h[0x19c] & 0x04, 'missing area-weighted display hint'
        assert struct.unpack_from('<I',h,0x195)[0]==64*1024*1024
        assert f.read(4)==program
        assert f.read(61952-516)==b'\xff'*(61952-516)
        assert f.read(8)==b'UOSFS1\0\0'
    bad=bytearray(head+program);bad[-1]^=1;(p/'rom.uze').write_bytes(bad)
    assert subprocess.run(command,stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL).returncode!=0
print('PASS: UZE bundling: real program length/CRC, 121-sector padding, dependency length, disk offset')
