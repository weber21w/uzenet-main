"""Check program CRCs, deterministic padding and the six embedded images."""
import hashlib,struct,zlib
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]

def verify(path):
    rom=Path(path).read_bytes();assert len(rom)==1006592
    assert rom[:8]==b'UZEBOX\x01\x00'
    size=struct.unpack_from('<I',rom,8)[0];assert 0<size<=61440
    assert zlib.crc32(rom[512:512+size])==struct.unpack_from('<I',rom,0x14e)[0]
    assert rom[512+size:61952]==b'\xff'*(61952-512-size)
    assert struct.unpack_from('<I',rom,0x195)[0]==944640
    assert rom[61952:560640]==(ROOT/'assets/MMASSETS.DAT').read_bytes()
    table=rom[560640:561152];assert table[:8]==b'MMCP\x02\x00\x00\x00'
    assert zlib.crc32(table[:508])==struct.unpack_from('<I',table,508)[0]
    for course in range(6):
        offset,length,crc=struct.unpack_from('<III',table,16+12*course)
        assert offset==561152+course*61952 and length==61952
        image=rom[offset:offset+length];assert zlib.crc32(image)==crc
        assert image[:8]==b'UZEBOX\x01\x00'
        n=struct.unpack_from('<I',image,8)[0];assert 0<n<=61440
        assert zlib.crc32(image[512:512+n])==struct.unpack_from('<I',image,0x14e)[0]
        assert image[512+n:]==b'\xff'*(len(image)-512-n)
    for course in range(6):
        block=rom[932864+course*12288:932864+(course+1)*12288]
        assert block==(ROOT/f'assets/course-{course}/sprite_data.bin').read_bytes()
        if course in (1,2,3,4,5):
            assert block[:6]==b'MMEG'+bytes((1,course))
            n,crc=struct.unpack_from('<HI',block,6);assert n<=9472
            assert zlib.crc32(block[512:512+n])==crc
            assert block[512+n:]==b'\xff'*(len(block)-512-n)
    offset,length,crc=struct.unpack_from('<III',table,16+6*12)
    assert offset==0 and length==61952 and zlib.crc32(rom[:61952])==crc
    print('PASS one padded UZE, six checked embedded images:',hashlib.sha256(rom).hexdigest())
if __name__=='__main__':verify(ROOT/'build/MarbleMadness.uze')
