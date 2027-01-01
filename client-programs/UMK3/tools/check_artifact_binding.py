"""Bind instruction-model inputs to actual linked bytes, without a fake UZE."""
import hashlib,re,struct,zlib
from pathlib import Path
from fixed_asm import Elf


def identify(out,diagnostic=False):
    out=Path(out);rom=(out/'MK.bin').read_bytes();elf=Elf(out/'MK.elf')
    sections={s['name']:s for s in elf.sections};text=elf.content(sections['.text']);data=elf.content(sections['.data'])
    assert sections['.text']['address']==0 and rom==text+data,'ELF and BIN differ'
    coverage=set()
    for line in (out/'MK.lss').read_text().splitlines():
        m=re.match(r'\s*([0-9a-f]+):\s+((?:[0-9a-f]{2}\s+)+)',line)
        if not m:continue
        at=int(m[1],16);raw=bytes.fromhex(m[2]);assert text[at:at+len(raw)]==raw,'Disassembly differs from linked bytes'
        coverage.update(range(at,at+len(raw)))
    assert coverage==set(range(len(text))),'Incomplete linked disassembly'
    for line in (out/'MK.sym').read_text().splitlines():
        p=line.split()
        if len(p) not in (3,4) or p[-1].startswith('.') or re.match(r'^L\d',p[-1]):continue
        if p[-1] in elf.symbols:assert int(p[0],16)==elf.symbols[p[-1]]['value'],('Symbol differs from ELF',p[-1])
    result=dict(linked_program_sha256=hashlib.sha256(rom).hexdigest(),elf_bin_listing_symbols_verified=True)
    if diagnostic:
        assert 61440<len(rom)<=65536,'Diagnostic path is only for oversized internal builds'
        flash=bytearray([255]*65536);base=0
        for line in (out/'MK.hex').read_text().splitlines():
            raw=bytes.fromhex(line[1:]);assert sum(raw)%256==0;count=raw[0];address=int.from_bytes(raw[1:3],'big');kind=raw[3]
            if kind==0:flash[base+address:base+address+count]=raw[4:4+count]
            elif kind==4:base=int.from_bytes(raw[4:4+count],'big')<<16
            else:assert kind in (1,3,5)
        assert flash[:len(rom)]==rom,'HEX and linked bytes differ'
        carrier=(out/'diagnostic-data-carrier.UZE').read_bytes()
        assert carrier[61952:]==(out/'UMK3.ALL').read_bytes(),'Diagnostic payload differs'
        result.update(production_ready=False,split_diagnostic_only=True,diagnostic_hex_sha256=hashlib.sha256((out/'MK.hex').read_bytes()).hexdigest(),diagnostic_data_carrier_sha256=hashlib.sha256(carrier).hexdigest())
    else:
        uze=(out/'UMK3.UZE').read_bytes();assert uze[:7]==b'UZEBOX\1' and uze[512:512+len(rom)]==rom and len(rom)<=61440,'UZE and linked bytes differ'
        assert uze[512+len(rom):61952]==bytes([255])*(61440-len(rom)),'Invalid application padding'
        assert struct.unpack_from('<I',uze,334)[0]==zlib.crc32(rom)&0xffffffff,'Program CRC differs'
        payload=(out/'UMK3.ALL').read_bytes()
        assert struct.unpack_from('<I',uze,405)[0]==len(payload) and uze[61952:]==payload,'Embedded asset payload differs'
        result.update(uze_sha256=hashlib.sha256(uze).hexdigest(),single_padded_uze_verified=True,embedded_payload_sha256=hashlib.sha256(payload).hexdigest())
    return result


def identify_program(out):
    """Use a real packed UZE when it fits; oversized inputs remain diagnostic."""
    out=Path(out)
    return identify(out,diagnostic=(out/'MK.bin').stat().st_size>61440)
