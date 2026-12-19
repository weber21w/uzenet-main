#!/usr/bin/env python3
from __future__ import annotations
import argparse, hashlib, struct, zlib
from pathlib import Path

HEADER=512
SLOT=4*1024*1024
DEP=HEADER+SLOT
MAGIC=b'UZFW2\0\0\0'
ONE_M_OFFSET=HEADER+2*1024*1024

def add_one_m(data: bytes, image: bytes) -> bytes:
    validate(data)
    if len(image)!=1024*1024 or struct.unpack_from('<I',data,16)[0]>2*1024*1024:
        raise ValueError('1 MiB image overlaps primary firmware or has wrong size')
    data=bytearray(data)
    data[208:216]=b'UZFW1M01'
    struct.pack_into('<III',data,216,ONE_M_OFFSET,len(image),zlib.crc32(image)&0xffffffff)
    data[ONE_M_OFFSET:ONE_M_OFFSET+len(image)]=image
    validate(data)
    return bytes(data)


def build(factory: bytes, version: str='2.3.0.0', module: str='ESP-WROOM-02') -> bytes:
    if not factory or len(factory)>SLOT: raise SystemExit(f'ERROR: factory image must be 1..{SLOT} bytes')
    vb=version.encode('ascii'); mb=module.encode('ascii')
    if len(vb)>15 or len(mb)>31: raise SystemExit('ERROR: version/module label too long')
    h=bytearray(b'\xff'*HEADER); h[:8]=MAGIC
    struct.pack_into('<HHIII',h,8,2,HEADER,SLOT,len(factory),zlib.crc32(factory)&0xffffffff)
    h[24:56]=hashlib.sha256(factory).digest(); h[56:56+len(vb)]=vb; h[72:72+len(mb)]=mb
    return bytes(h)+factory+b'\xff'*(SLOT-len(factory))


def validate(data: bytes):
    if len(data)!=DEP or data[:8]!=MAGIC: raise SystemExit('ERROR: invalid UZFW2 dependency')
    fmt,hbytes,slot,n,crc=struct.unpack_from('<HHIII',data,8)
    if (fmt,hbytes,slot)!=(2,HEADER,SLOT) or not 1<=n<=SLOT: raise SystemExit('ERROR: invalid UZFW2 geometry')
    image=data[HEADER:HEADER+n]
    if (zlib.crc32(image)&0xffffffff)!=crc or hashlib.sha256(image).digest()!=data[24:56]: raise SystemExit('ERROR: UZFW2 checksum mismatch')
    end=DEP
    if data[144:152]==b'UZCAEMB1':
        offset,size,ca_crc=struct.unpack_from('<III',data,152)
        if offset!=DEP-8192 or not 32<=size<=8192 or size%4 or HEADER+n>offset:
            raise SystemExit('ERROR: invalid embedded CA geometry')
        if zlib.crc32(data[offset:offset+size])&0xffffffff!=ca_crc:
            raise SystemExit('ERROR: embedded CA checksum mismatch')
        if any(b!=0xff for b in data[offset+size:]): raise SystemExit('ERROR: embedded CA padding is not FF')
        end=offset
    if data[496:504]==b'UZXTRA01':
        from esp_extras import validate as validate_extras
        end=validate_extras(data,end)
    if data[464:472]==b'UZSSLI01':
        offset,size,helper_crc=struct.unpack_from('<III',data,472)
        if offset!=HEADER+3*1024*1024+524288 or not 512<size<=61952 or HEADER+n>offset or offset+size>end:
            raise SystemExit('ERROR: invalid certificate import helper geometry')
        rom=data[offset:offset+size]
        program=struct.unpack_from('<I',rom,8)[0]
        if rom[:6]!=b'UZEBOX' or not 1<=program<=61440 or program+512>size or zlib.crc32(rom)&0xffffffff!=helper_crc:
            raise SystemExit('ERROR: invalid certificate import helper checksum/header')
        if any(b!=0xff for b in data[offset+size:end]):raise SystemExit('ERROR: certificate import padding is not FF')
        end=offset
    if data[432:440]==b'UZSDMP01':
        offset,size,helper_crc=struct.unpack_from('<III',data,440)
        if offset!=HEADER+3*1024*1024+458752 or not 512<size<=61952 or HEADER+n>offset or offset+size>end:
            raise SystemExit('ERROR: invalid serial dump helper geometry')
        rom=data[offset:offset+size]
        program=struct.unpack_from('<I',rom,8)[0]
        if rom[:6]!=b'UZEBOX' or not 1<=program<=61440 or program+512>size or zlib.crc32(rom)&0xffffffff!=helper_crc:
            raise SystemExit('ERROR: invalid serial dump helper checksum/header')
        if any(b!=0xff for b in data[offset+size:end]):raise SystemExit('ERROR: serial dump padding is not FF')
        end=offset
    if data[400:408]==b'UZINST01':
        offset,size,helper_crc=struct.unpack_from('<III',data,408)
        if offset!=HEADER+3*1024*1024+393216 or not 512<size<=61952 or HEADER+n>offset or offset+size>end:
            raise SystemExit('ERROR: invalid installer helper geometry')
        rom=data[offset:offset+size]
        program=struct.unpack_from('<I',rom,8)[0]
        if rom[:6]!=b'UZEBOX' or not 1<=program<=61440 or program+512>size or zlib.crc32(rom)&0xffffffff!=helper_crc:
            raise SystemExit('ERROR: invalid installer helper checksum/header')
        if any(b!=0xff for b in data[offset+size:end]):raise SystemExit('ERROR: installer padding is not FF')
        end=offset
    if data[368:376]==b'UZENRL01':
        offset,size,helper_crc=struct.unpack_from('<III',data,376)
        if offset!=HEADER+3*1024*1024+327680 or not 512<size<=61952 or HEADER+n>offset or offset+size>end:
            raise SystemExit('ERROR: invalid enrollment helper geometry')
        rom=data[offset:offset+size]
        program=struct.unpack_from('<I',rom,8)[0]
        if rom[:6]!=b'UZEBOX' or not 1<=program<=61440 or program+512>size or zlib.crc32(rom)&0xffffffff!=helper_crc:
            raise SystemExit('ERROR: invalid enrollment helper checksum/header')
        if any(b!=0xff for b in data[offset+size:end]):raise SystemExit('ERROR: enrollment padding is not FF')
        end=offset
    if data[336:344]==b'UZDIAG01':
        offset,size,diag_crc=struct.unpack_from('<III',data,344)
        if offset!=HEADER+3*1024*1024+262144 or not 512<size<=61952 or HEADER+n>offset or offset+size>end:
            raise SystemExit('ERROR: invalid diagnostics geometry')
        rom=data[offset:offset+size]
        program=struct.unpack_from('<I',rom,8)[0]
        if rom[:6]!=b'UZEBOX' or not 1<=program<=61440 or program+512>size or zlib.crc32(rom)&0xffffffff!=diag_crc:
            raise SystemExit('ERROR: invalid diagnostics checksum/header')
        if any(b!=0xff for b in data[offset+size:end]):
            raise SystemExit('ERROR: diagnostics padding is not FF')
        end=offset
    if data[304:312]==b'UZBOOT01':
        offset,size,boot_crc=struct.unpack_from('<III',data,312)
        if offset!=HEADER+3*1024*1024+196608 or not 512<size<=61952 or HEADER+n>offset or offset+size>end:
            raise SystemExit('ERROR: invalid BootJacker geometry')
        boot=data[offset:offset+size]
        program=struct.unpack_from('<I',boot,8)[0]
        if boot[:6]!=b'UZEBOX' or not 1<=program<=61440 or 512+program!=size or zlib.crc32(boot)&0xffffffff!=boot_crc or zlib.crc32(boot[512:])&0xffffffff!=struct.unpack_from('<I',boot,334)[0]:
            raise SystemExit('ERROR: invalid BootJacker checksum/header')
        if any(b!=0xff for b in data[offset+size:end]):
            raise SystemExit('ERROR: BootJacker padding is not FF')
        end=offset
    if data[272:280]==b'UZWIFI01':
        offset,size,wifi_crc=struct.unpack_from('<III',data,280)
        if offset!=HEADER+3*1024*1024+131072 or not 512<size<=61952 or HEADER+n>offset or offset+size>end:
            raise SystemExit('ERROR: invalid WiFi geometry')
        wifi=data[offset:offset+size]
        program=struct.unpack_from('<I',wifi,8)[0]
        if wifi[:6]!=b'UZEBOX' or not 1<=program<=61440 or 512+program>size or zlib.crc32(wifi)&0xffffffff!=wifi_crc:
            raise SystemExit('ERROR: invalid WiFi checksum/header')
        if any(b!=0xff for b in data[offset+size:end]):
            raise SystemExit('ERROR: WiFi padding is not FF')
        end=offset
    if data[240:248]==b'UZTERM01':
        offset,size,terminal_crc=struct.unpack_from('<III',data,248)
        if offset!=HEADER+3*1024*1024+65536 or not 512<size<=61952 or HEADER+n>offset or offset+size>end:
            raise SystemExit('ERROR: invalid terminal geometry')
        terminal=data[offset:offset+size]
        program=struct.unpack_from('<I',terminal,8)[0]
        if terminal[:6]!=b'UZEBOX' or not 1<=program<=61440 or 512+program>size or zlib.crc32(terminal)&0xffffffff!=terminal_crc:
            raise SystemExit('ERROR: invalid terminal checksum/header')
        if any(b!=0xff for b in data[offset+size:end]):
            raise SystemExit('ERROR: terminal padding is not FF')
        end=offset
    if data[176:184]==b'UZTOOL01':
        offset,size,tool_crc=struct.unpack_from('<III',data,184)
        if offset!=HEADER+3*1024*1024 or not 512<size<=61952 or HEADER+n>offset or offset+size>end:
            raise SystemExit('ERROR: invalid embedded tool geometry')
        tool=data[offset:offset+size]
        if tool[:6]!=b'UZEBOX' or zlib.crc32(tool)&0xffffffff!=tool_crc:
            raise SystemExit('ERROR: embedded tool checksum/header mismatch')
        program=struct.unpack_from('<I',tool,8)[0]
        if not 1<=program<=61440 or 512+program>size:
            raise SystemExit('ERROR: invalid embedded tool program size')
        if any(b!=0xff for b in data[offset+size:end]):
            raise SystemExit('ERROR: embedded tool padding is not FF')
        end=offset
    if data[208:216]==b'UZFW1M01':
        offset,size,crc=struct.unpack_from('<III',data,216)
        if offset!=ONE_M_OFFSET or size!=1024*1024 or HEADER+n>offset or offset+size>end:
            raise SystemExit('ERROR: invalid 1 MiB firmware geometry')
        if zlib.crc32(data[offset:offset+size])&0xffffffff!=crc:
            raise SystemExit('ERROR: 1 MiB firmware checksum mismatch')
        if any(b!=0xff for b in data[offset+size:end]): raise SystemExit('ERROR: 1 MiB padding is not FF')
        end=offset
    if any(b!=0xff for b in data[HEADER+n:end]): raise SystemExit('ERROR: UZFW2 slot padding is not FF')
    return n


def main():
    ap=argparse.ArgumentParser(description='Build fixed 4 MiB UZFW2 firmware dependency')
    ap.add_argument('factory',type=Path); ap.add_argument('output',type=Path)
    ap.add_argument('--version',default='2.3.0.0'); ap.add_argument('--module',default='ESP-WROOM-02')
    a=ap.parse_args(); factory=a.factory.read_bytes(); data=build(factory,a.version,a.module); validate(data)
    a.output.parent.mkdir(parents=True,exist_ok=True); a.output.write_bytes(data)
    print(f'wrote {a.output}: image={len(factory)} dependency={len(data)} slot={SLOT}')
if __name__=='__main__': main()
