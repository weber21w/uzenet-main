#!/usr/bin/env python3
from __future__ import annotations
import argparse, hashlib, struct, zlib, subprocess, tempfile
from pathlib import Path
from build_firmware_dependency import validate as validate_firmware
import esp_extras

HEADER=512
PROGRAM=61440
BASE=HEADER+PROGRAM
DEP_HEADER=512
FW_SLOT=4*1024*1024
DEP_BYTES=DEP_HEADER+FW_SLOT
ACTIVE=BASE+DEP_BYTES
STAGE=ACTIVE
JOURNAL=STAGE+ACTIVE
TOTAL=JOURNAL+512
DEP_LEN_OFF=0x195
MAGIC=b'UZFW2\0\0\0'

def die(msg): raise SystemExit('ERROR: '+msg)
def sha(path): return hashlib.sha256(path.read_bytes()).hexdigest()

def check_pending(path:Path,offset:int):
    if not path.exists(): return
    with path.open('rb') as stream:
        stream.seek(offset)
        footer=stream.read(512)
    if footer and footer!=b'\xff'*512:
        die(f'pending or damaged update journal in {path}; finish recovery before rebuilding')

def validate_ca(path:Path):
    b=path.read_bytes()
    if len(b)<32 or len(b)>8192 or len(b)%4 or b[:2]!=b'\xf1\xf1': die('UZCA.BIN is not an ESP-AT PKI image')
    count,total=struct.unpack_from('<HI',b,2)
    if count!=2 or total!=len(b)-8: die('UZCA.BIN requires two trust roots')
    off=8
    for index in range(2):
        if off+4>len(b): die('truncated CA record')
        kind,record,n=struct.unpack_from('<BBH',b,off); off+=4
        padded=(n+3)&~3
        if kind!=1 or record!=index or not n or off+padded>len(b): die('invalid CA record')
        if not b[off:off+n].startswith(b'-----BEGIN CERTIFICATE-----'): die('invalid CA PEM')
        if any(x!=0xff for x in b[off+n:off+padded]): die('invalid CA padding')
        off+=padded
    if off!=len(b): die('unexpected CA trailing data')

def validate_dep(path:Path,target='esp8266'):
    b=path.read_bytes()
    if len(b)!=DEP_BYTES or b[:8]!=MAGIC: die(f'firmware dependency must be a {DEP_BYTES}-byte UZFW2 image')
    fmt,hbytes,slot,n=struct.unpack_from('<HHII',b,8)
    if (fmt,hbytes,slot)!=(2,DEP_HEADER,FW_SLOT) or not 1<=n<=FW_SLOT: die('invalid UZFW2 firmware geometry')
    validate_firmware(b)
    marker={'esp8266':b'UZNETFW4','esp32c3':b'UZNETC34'}[target]
    if b[104:112] != marker: die("requires custom Uzenet firmware for "+target)
    return b

def pack_uze(uze:Path,dep:bytes,out:Path,ca:bytes,console:bytes|None=None,packrom:Path|None=None,terminal:bytes|None=None,wifi:bytes|None=None,bootjacker:bytes|None=None,diagnostics:bytes|None=None,enrollment:bytes|None=None,installer:bytes|None=None,serial_dump:bytes|None=None,certificate_import:bytes|None=None,extras:bytes|None=None):
    b=bytearray(uze.read_bytes())
    if len(b)<HEADER or len(b)>BASE or b[:6]!=b'UZEBOX': die('invalid UN_TOOL.UZE')
    prog=struct.unpack_from('<I',b,8)[0]
    if not 1<=prog<=PROGRAM or len(b)<HEADER+prog: die('invalid UN_TOOL.UZE program size')
    if any(x!=0xff for x in b[HEADER+prog:]): die('base UN_TOOL.UZE has non-FF tail data')
    struct.pack_into('<I',b,DEP_LEN_OFF,TOTAL-BASE)
    if len(b)<BASE: b.extend(b'\xff'*(BASE-len(b)))
    # Reserve the final 8 KiB of the fixed dependency slot for public roots.
    image_size=struct.unpack_from('<I',dep,16)[0]
    if image_size>FW_SLOT-8192: die('firmware overlaps embedded trust roots')
    dep=bytearray(dep)
    dep[144:152]=b'UZCAEMB1'
    struct.pack_into('<III',dep,152,DEP_HEADER+FW_SLOT-8192,len(ca),zlib.crc32(ca)&0xffffffff)
    dep[DEP_BYTES-8192:DEP_BYTES-8192+len(ca)]=ca
    if console is not None:
        offset=DEP_HEADER+3*1024*1024
        if console[:6]!=b'UZEBOX' or not 512<len(console)<=61952 or DEP_HEADER+image_size>offset:
            die('invalid UARTCON.UZE or firmware overlaps tool slot')
        dep[176:184]=b'UZTOOL01'
        struct.pack_into('<III',dep,184,offset,len(console),zlib.crc32(console)&0xffffffff)
        dep[offset:offset+len(console)]=console
    if terminal is not None:
        offset=DEP_HEADER+3*1024*1024+65536
        if console is None or terminal[:6]!=b'UZEBOX' or not 512<len(terminal)<=61952:
            die('invalid terminal ROM or missing shared helper')
        dep[240:248]=b'UZTERM01'
        struct.pack_into('<III',dep,248,offset,len(terminal),zlib.crc32(terminal)&0xffffffff)
        dep[offset:offset+len(terminal)]=terminal
    if wifi is not None:
        offset=DEP_HEADER+3*1024*1024+131072
        if console is None or terminal is None or wifi[:6]!=b'UZEBOX' or not 512<len(wifi)<=61952:
            die('invalid WiFi ROM or missing helpers')
        dep[272:280]=b'UZWIFI01'
        struct.pack_into('<III',dep,280,offset,len(wifi),zlib.crc32(wifi)&0xffffffff)
        dep[offset:offset+len(wifi)]=wifi
    if bootjacker is not None:
        offset=DEP_HEADER+3*1024*1024+196608
        if DEP_HEADER+image_size>offset or not 512<len(bootjacker)<=61952 or bootjacker[:6]!=b'UZEBOX':
            die('invalid BootJacker ROM or firmware overlaps bootloader tool')
        program=struct.unpack_from('<I',bootjacker,8)[0]
        if len(bootjacker)!=512+program or not 1<=program<=61440 or zlib.crc32(bootjacker[512:])&0xffffffff!=struct.unpack_from('<I',bootjacker,334)[0]:
            die('invalid BootJacker program CRC/size')
        dep[304:312]=b'UZBOOT01'
        struct.pack_into('<III',dep,312,offset,len(bootjacker),zlib.crc32(bootjacker)&0xffffffff)
        dep[offset:offset+len(bootjacker)]=bootjacker
    if diagnostics is not None:
        offset=DEP_HEADER+3*1024*1024+262144
        if DEP_HEADER+image_size>offset or diagnostics[:6]!=b'UZEBOX' or not 512<len(diagnostics)<=61952:
            die('invalid diagnostics ROM or firmware overlaps diagnostics')
        dep[336:344]=b'UZDIAG01'
        struct.pack_into('<III',dep,344,offset,len(diagnostics),zlib.crc32(diagnostics)&0xffffffff)
        dep[offset:offset+len(diagnostics)]=diagnostics
    if enrollment is not None:
        offset=DEP_HEADER+3*1024*1024+327680
        if DEP_HEADER+image_size>offset or enrollment[:6]!=b'UZEBOX' or not 512<len(enrollment)<=61952:
            die('invalid enrollment helper or firmware overlaps helper')
        dep[368:376]=b'UZENRL01'
        struct.pack_into('<III',dep,376,offset,len(enrollment),zlib.crc32(enrollment)&0xffffffff)
        dep[offset:offset+len(enrollment)]=enrollment
    if installer is not None:
        offset=DEP_HEADER+3*1024*1024+393216
        if DEP_HEADER+image_size>offset or installer[:6]!=b'UZEBOX' or not 512<len(installer)<=61952:
            die('invalid installer helper or firmware overlaps helper')
        dep[400:408]=b'UZINST01'
        struct.pack_into('<III',dep,408,offset,len(installer),zlib.crc32(installer)&0xffffffff)
        dep[offset:offset+len(installer)]=installer
    if serial_dump is not None:
        offset=DEP_HEADER+3*1024*1024+458752
        if DEP_HEADER+image_size>offset or serial_dump[:6]!=b'UZEBOX' or not 512<len(serial_dump)<=61952:
            die('invalid serial dump helper or firmware overlaps helper')
        dep[432:440]=b'UZSDMP01'
        struct.pack_into('<III',dep,440,offset,len(serial_dump),zlib.crc32(serial_dump)&0xffffffff)
        dep[offset:offset+len(serial_dump)]=serial_dump
    if certificate_import is not None:
        offset=DEP_HEADER+3*1024*1024+524288
        if DEP_HEADER+image_size>offset or certificate_import[:6]!=b'UZEBOX' or not 512<len(certificate_import)<=61952:
            die('invalid certificate import helper or firmware overlaps helper')
        dep[464:472]=b'UZSSLI01'
        struct.pack_into('<III',dep,472,offset,len(certificate_import),zlib.crc32(certificate_import)&0xffffffff)
        dep[offset:offset+len(certificate_import)]=certificate_import
    if extras is not None:
        esp_extras.place_in(dep,extras)
    validate_firmware(dep)
    b.extend(dep)
    if len(b)!=ACTIVE: die('internal fixed-size packaging error')
    b.extend(b'\xff'*(TOTAL-ACTIVE))
    if packrom:
        with tempfile.TemporaryDirectory(prefix='UNTool-packrom-') as td:
            # Older packrom releases detect input UZE files case-sensitively.
            # Keep the public SD filename uppercase while supplying a portable
            # lowercase temporary input to packrom's existing patch mode.
            source=Path(td)/'input.uze'; source.write_bytes(uze.read_bytes())
            payload=Path(td)/'bundle.dep'; payload.write_bytes(b[BASE:])
            props=Path(td)/'bundle.properties'; props.write_text(f'dependency={payload}\n')
            subprocess.run([str(packrom.resolve()),str(source),str(out.resolve()),str(props)],check=True,capture_output=True)
        if out.read_bytes()!=b: die('packrom output differs from validated bundle')
    out.write_bytes(b)

def main():
    ap=argparse.ArgumentParser(description='Build self-contained UNTool SD release with fixed embedded ESP-AT firmware slot')
    ap.add_argument('--uze',required=True); ap.add_argument('--ca',required=True); ap.add_argument('--firmware-dependency',required=True); ap.add_argument('--output',required=True)
    ap.add_argument("--bootjacker",type=Path,help="Trusted BootJacker ROM to embed")
    ap.add_argument("--diagnostics",type=Path)
    ap.add_argument("--enrollment",type=Path)
    ap.add_argument("--installer",type=Path)
    ap.add_argument("--serial-dump",type=Path)
    ap.add_argument("--certificate-import",type=Path)
    ap.add_argument("--esp-extras",type=Path,help="Stock NonOS AT directory (with PROVENANCE.json) for the bundle extras")
    ap.add_argument("--stub-header",type=Path,help="Generated third_party/esptool/esp8266_stub.h")
    ap.add_argument("--firmware-history",type=Path,help="Earlier released UzeNet firmware build IDs")
    ap.add_argument("--wifi",type=Path); ap.add_argument("--terminal",type=Path); ap.add_argument("--console",type=Path); ap.add_argument("--packrom",type=Path)
    ap.add_argument('--target',choices=('esp8266','esp32c3'),default='esp8266')
    ap.add_argument('--update-output',action='store_true',help='Replace the complete ROM in an existing directory unless recovery is pending')
    a=ap.parse_args(); uze=Path(a.uze); ca=Path(a.ca); dep=Path(a.firmware_dependency); out=Path(a.output)
    if not uze.is_file(): die('UN_TOOL.UZE missing')
    if not ca.is_file(): die('UZCA.BIN missing')
    if not dep.is_file(): die('UZFW2 firmware dependency missing')
    if a.bootjacker:
        bj=a.bootjacker.read_bytes()
        if len(bj)<512 or bj[:6]!=b'UZEBOX': die('invalid BootJacker UZE')
        bj_size=struct.unpack_from('<I',bj,8)[0]
        if not 1<=bj_size<=61440 or len(bj)!=512+bj_size: die('invalid BootJacker program size')
        if zlib.crc32(bj[512:]) & 0xffffffff != struct.unpack_from('<I',bj,334)[0]:
            die('invalid BootJacker program CRC')
    validate_ca(ca); dep_data=validate_dep(dep,a.target)
    extras=None
    if a.esp_extras or a.stub_header or a.firmware_history:
        if not (a.esp_extras and a.stub_header and a.firmware_history): die('--esp-extras, --stub-header and --firmware-history go together')
        try: extras=esp_extras.build(dep_data,a.stub_header,a.esp_extras,a.firmware_history)
        except ValueError as error: die(str(error))
    if out.exists() and not a.update_output: die("output already exists; choose a new release directory")
    out.mkdir(parents=True,exist_ok=a.update_output)
    packed=out/'UN_TOOL.UZE'
    check_pending(packed,JOURNAL)
    stage=out/'UN_STAGE.UZE'
    check_pending(stage,ACTIVE)
    with tempfile.TemporaryDirectory(prefix='.untool-package-',dir=out) as temp:
        pending=Path(temp)/'UN_TOOL.UZE'
        pack_uze(uze,dep_data,pending,ca.read_bytes(),a.console.read_bytes() if a.console else None,a.packrom,a.terminal.read_bytes() if a.terminal else None,a.wifi.read_bytes() if a.wifi else None,a.bootjacker.read_bytes() if a.bootjacker else None,a.diagnostics.read_bytes() if a.diagnostics else None,a.enrollment.read_bytes() if a.enrollment else None,a.installer.read_bytes() if a.installer else None,a.serial_dump.read_bytes() if a.serial_dump else None,a.certificate_import.read_bytes() if a.certificate_import else None,extras)
        try:
            pending.replace(packed)
        except PermissionError:
            die(f'cannot replace {packed}; close the emulator or other program using it and rebuild')
    # Remove only unused scratch files from older release builds.
    if stage.exists() and stage.read_bytes()==b'\xff'*(ACTIVE+512): stage.unlink()
    sums=f'{sha(packed)}  UN_TOOL.UZE\n'
    (out/'SHA256SUMS.txt').write_text(sums,encoding='ascii')
    print(f'Built {out}: UN_TOOL.UZE={packed.stat().st_size} bytes; firmware dependency={DEP_BYTES}; staging offset={STAGE}; journal offset={JOURNAL}')
if __name__=='__main__': main()
