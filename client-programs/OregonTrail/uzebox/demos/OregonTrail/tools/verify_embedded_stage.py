#!/usr/bin/env python3
"""Execute production stage validation and EEPROM handoff code on the host."""
import binascii
import ctypes
from pathlib import Path
import shutil
import struct
import subprocess
import tempfile
import zlib
from stage_container import build_dependency, fnv, verify_release

ROOT = Path(__file__).resolve().parents[1]


def synthetic_image(program):
    header = bytearray(512)
    header[:8] = b'UZEBOX\x01\x00'
    struct.pack_into('<I', header, 8, len(program))
    struct.pack_into('<I', header, 0x14e, zlib.crc32(program))
    return bytes(header) + program


def main():
    compiler = shutil.which('cc')
    if not compiler:
        raise SystemExit('ERROR: host C compiler required for stage checks')
    inner = synthetic_image(bytes(range(256))*5+b'embedded tail')
    payload, entries = build_dependency(b'unchanged assets'*43, [(7, inner)])
    outer = bytearray(synthetic_image(bytes(range(255))*3))
    struct.pack_into('<I', outer, 0x195, len(payload))
    outer += b'\xff' * (61952-len(outer)) + payload
    assert verify_release(outer) == 1
    entry = entries[0]
    with tempfile.TemporaryDirectory(prefix='oregon-stage-host-') as directory:
        work = Path(directory)
        (work / 'uzebox.h').write_text('#include <stdint.h>\nvoid WriteEeprom(uint16_t,uint8_t);\nuint8_t ReadEeprom(uint16_t);\n')
        stub = work / 'stub.c'
        stub.write_text('''
#include <assert.h>
#include <stdint.h>
#include <string.h>
#include "bootlite.h"
static uint8_t disk[1024*1024], eeprom[2048];
static unsigned sectors, current, reads, advances;
static int fail_read,fail_next,budget=-1,writes;
void fixture(const uint8_t *image,unsigned length){
    sectors=(length+511)/512; assert(sectors*512<=sizeof(disk));
    memset(disk,255,sizeof(disk));
    /* Logical sectors map to descending physical sectors: no contiguous-file
     * assumption may bypass the FAT advancement API. */
    for(unsigned i=0;i<length;i++) disk[(sectors-1-i/512)*512+i%512]=image[i];
    current=reads=advances=0; fail_read=fail_next=-1;
}
void faults(int read,int next){fail_read=read;fail_next=next;}
unsigned position(void){return current;}
uint32_t FS_Find(sdc_struct_t *s,uint16_t a,uint16_t b,uint16_t c,uint16_t d,uint16_t e,uint16_t f){
    (void)s;assert(a==0x4f52 && b==0x4547 && c==0x4f4e && d==0x3835 && e==0x555a && f==0x4500);return 2;
}
void FS_Select_Cluster(sdc_struct_t *s,uint32_t cluster){(void)s;assert(cluster==2);current=0;}
uint8_t FS_Next_Sector(sdc_struct_t *s){
    (void)s; if((int)++advances==fail_next || current+1>=sectors)return 1;current++;return 0;
}
uint8_t FS_Read_Sector(sdc_struct_t *s){
    if((int)++reads==fail_read || current>=sectors)return 1;
    memcpy(s->bufp,disk+(sectors-1-current)*512,512);return 0;
}
void ee_reset(void){memset(eeprom,255,sizeof(eeprom));budget=-1;writes=0;}
void ee_budget(int n){budget=n;writes=0;}
int ee_writes(void){return writes;}
void WriteEeprom(uint16_t address,uint8_t value){assert(address<2048);if(budget<0||writes<budget)eeprom[address]=value;writes++;}
uint8_t ReadEeprom(uint16_t address){assert(address<2048);return eeprom[address];}
void ee_flip(unsigned address){assert(address<2048);eeprom[address]^=1;}
uint8_t prepare(uint8_t stage){
    extern uint8_t OregonStagePrepare(sdc_struct_t*,uint8_t*,uint8_t);
    sdc_struct_t s={0};uint8_t buffer[512];return OregonStagePrepare(&s,buffer,stage);
}
''')
        library = work / 'stage.so'
        subprocess.run([compiler, '-std=c99', '-Wall', '-Wextra', '-Werror', '-shared', '-fPIC',
                        '-I', str(work), '-I', str(ROOT), str(ROOT / 'embedded_stage.c'),
                        str(ROOT / 'stage_handoff.c'), str(stub), '-o', str(library)], check=True)
        lib = ctypes.CDLL(str(library))
        lib.fixture.argtypes = [ctypes.c_void_p, ctypes.c_uint]
        lib.prepare.argtypes = [ctypes.c_uint8]
        lib.OregonHandoffSave.argtypes = [ctypes.c_uint8, ctypes.c_void_p, ctypes.c_uint8]
        lib.OregonHandoffLoad.argtypes = [ctypes.c_uint8, ctypes.c_void_p, ctypes.c_uint8, ctypes.c_void_p]
        lib.ReadEeprom.argtypes = [ctypes.c_uint16]

        def fixture(data):
            lib.fixture(ctypes.create_string_buffer(bytes(data)), len(data))

        def check(data, stage, expected):
            fixture(data)
            actual = lib.prepare(stage)
            assert actual == expected, (stage, actual, expected)

        check(outer, 7, 0)
        assert lib.position() == entry['offset']//512
        check(outer, 0, 0)
        assert lib.position() == 0
        check(outer, 1, 1)
        for read_fault, next_fault in ((1, -1), (2, -1), (3, -1), (4, -1), (-1, 1), (-1, 125)):
            fixture(outer); lib.faults(read_fault, next_fault)
            assert lib.prepare(7) == 2
        for offset, value, expected in ((6, 2, 3), (7, 1, 3), (8, 0, 3)):
            bad = bytearray(outer)
            if offset == 8: bad[8:12] = bytes(4)
            else: bad[offset] = value
            check(bad, 7, expected)
        bad = bytearray(outer); struct.pack_into('<I', bad, 0x195, 0xffffffff)
        check(bad, 7, 4)
        bad = bytearray(outer); bad[-1] ^= 1
        check(bad, 7, 5)
        check(bad, 0, 0)  # the outer recovery image does not need the footer
        bad = bytearray(outer); bad[512] ^= 1
        check(bad, 0, 5)
        bad = bytearray(outer); bad[entry['offset']+512] ^= 1
        check(bad, 7, 5)
        bad = bytearray(outer); bad[entry['offset']+7] = 1
        check(bad, 7, 3)
        bad = bytearray(outer); bad[entry['offset']+0x195] = 1
        check(bad, 7, 3)
        for offset, length in ((61953, entry['length']), (0, entry['length']),
                               (0xfffffe00, entry['length']), (entry['offset'], 512),
                               (entry['offset'], 61953), (entry['offset'], entry['length']+1)):
            bad = bytearray(outer)
            footer = bytearray(bad[-512:])
            struct.pack_into('<II', footer, 20, offset, length)
            footer[12:16] = bytes(4); struct.pack_into('<I', footer, 12, fnv(footer))
            bad[-512:] = footer
            fixture(bad)
            assert lib.prepare(7) in (3, 4)
        for truncated in (outer[:512], outer[:-512], outer[:entry['offset']+512]):
            check(truncated, 7, 2)
        for stages in ([], [(0, inner)], [(1, inner), (1, inner)]):
            try: build_dependency(b'', stages)
            except ValueError: pass
            else: raise AssertionError('builder accepted invalid stage IDs/count')

        data = bytes(range(192))
        source = ctypes.create_string_buffer(data)

        def load(destination, capacity=192):
            output = ctypes.create_string_buffer(b'!'*(capacity+2), capacity+2)
            length = ctypes.c_uint8(255)
            result = lib.OregonHandoffLoad(destination, ctypes.byref(output, 1), capacity, ctypes.byref(length))
            assert output.raw[:1] == b'!' and output.raw[-1:] == b'!'
            return result, output.raw[1:1+length.value], length.value

        lib.ee_reset()
        assert load(7)[0] == 0
        assert lib.OregonHandoffSave(7, source, 192) == 1
        assert load(7) == (1, data, 192)
        assert load(8)[0] == 0 and load(7, 191)[0] == 0
        expected = binascii.crc_hqx(bytes((7, 192))+data, 0xffff)
        assert lib.ReadEeprom(0x706) | (lib.ReadEeprom(0x707)<<8) == expected
        for address in range(0x700, 0x7c8):
            lib.ee_flip(address); assert load(7)[0] == 0; lib.ee_flip(address)
        assert lib.OregonHandoffSave(7, source, 193) == 0
        assert lib.OregonHandoffSave(7, None, 1) == 0
        assert lib.OregonHandoffLoad(7, None, 192, None) == 0
        lib.ee_reset()
        assert lib.OregonHandoffSave(7, None, 0) == 1
        assert load(7, 0) == (1, b'', 0)
        # Simulate loss after every EEPROM byte write, including replacement of
        # an existing valid record. Only the last publishing write commits it.
        lib.ee_reset(); lib.OregonHandoffSave(8, source, 8)
        total = lib.ee_writes()
        for cutoff in range(total+1):
            lib.ee_reset(); lib.OregonHandoffSave(7, source, 8)
            lib.ee_budget(cutoff); lib.OregonHandoffSave(8, source, 8)
            assert load(8)[0] == int(cutoff == total)
            assert load(7)[0] == int(cutoff == 0)

    print('Embedded stages: PASS (production C, fragmented file traversal, CRC/FNV, bounds and I/O failures)')
    print('Stage handoff: PASS (CRC16, destination/length guards, every interrupted write, output canaries)')


if __name__ == '__main__':
    main()
