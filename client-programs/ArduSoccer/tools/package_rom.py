#!/usr/bin/env python3
"""Build and verify the only deployment artifact: padded ROM plus dependency."""
from pathlib import Path
import re,struct,sys,zlib
ROOT=Path(__file__).resolve().parents[1]
OFFSET=512+61440

def payload():
    source=(ROOT/'Uzebox/SoccerNetCompat.h').read_text()
    compat=int(re.search(r'SOCCER_NET_COMPAT 0x([0-9a-f]+)',source)[1],16)
    return b'ARDUSOC1'+struct.pack('<IBBBB',compat,14,2,2,1)

def main():
    if sys.argv[1]=='prepare':
        (ROOT/'build/network-build.dat').write_bytes(payload())
        info=(ROOT/'gameinfo.properties').read_text()
        (ROOT/'build/gameinfo.properties').write_text(info+'dependency=build/network-build.dat\n')
    else:
        rom=Path(sys.argv[2]).read_bytes()
        assert rom[:6]==b'UZEBOX'
        assert rom[0x152]&32 and rom[0x19b]&1, "Missing networking capability flags"
        size=struct.unpack_from('<I',rom,8)[0]
        length=struct.unpack_from('<I',rom,0x195)[0]
        assert 0<size<=61440
        assert len(rom)==OFFSET+length
        assert rom[OFFSET:]==payload()
        assert rom[512+size:OFFSET]==b'\xff'*(61440-size)
        assert zlib.crc32(rom[512:512+size])==struct.unpack_from('<I',rom,0x14e)[0]
        assert rom[512:512+size].count(b'UZROMID1ARDUSOC1'+struct.pack('<I',15))==1
        print(f'Verified single UZE: {size} program bytes, {length} payload bytes, {len(rom)} total')
if __name__=='__main__':main()
