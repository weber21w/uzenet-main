#!/usr/bin/env python3
"""Prepare single-file, four-MiB physical stock-AT regression fixture.

Only the private recovery region is writable. This is not a public release,
network updater image, or firmware for another flash geometry.
"""
import argparse
import ast
import base64
import hashlib
import json
from pathlib import Path
import re
import zlib

BASE = 512+61440


def stub(path):
    tree = ast.parse(path.read_text())
    for node in tree.body:
        if isinstance(node, ast.Assign) and any(isinstance(t, ast.Attribute) and
            isinstance(t.value, ast.Name) and t.value.id == 'ESP8266ROM' and t.attr == 'STUB_CODE'
            for t in node.targets):
            encoded = ast.literal_eval(node.value.args[0].args[0].args[0])
            return ast.literal_eval(zlib.decompress(base64.b64decode(encoded)).decode())
    raise ValueError('ESP8266 stub not found in pinned esptool')


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--esptool', required=True, type=Path)
    p.add_argument('--fixtures', required=True, type=Path)
    p.add_argument('--output', required=True, type=Path)
    p.add_argument('--local-stock-test', action='store_true', help='Standalone 1.7.4 test with fresh backup and local confirmation')
    p.add_argument('--filename', default='HWTEST.UZE', help='Runtime 8.3 filename of this single padded ROM')
    args = p.parse_args()
    if not re.fullmatch(r'[A-Z0-9_]{1,8}\.UZE',args.filename):
        p.error('filename must be an uppercase 8.3 .UZE name')
    if args.local_stock_test and (args.output/'HWTEST.UZE').exists():
        p.error('Use a new local-test directory; an existing ROM may contain a private recovery backup')
    args.output.mkdir(parents=True, exist_ok=True)
    s = stub(args.esptool)
    lines = ['/* From pinned Espressif esptool, GPL-2.0-or-later. Bench only. */']
    for name in ('text', 'data'):
        data = s[name]
        if isinstance(data, str): data = data.encode('latin1')
        lines += [f'#define BENCH_STUB_{name.upper()}_START 0x{s[name+"_start"]:x}UL',
                  f'static const u8 bench_stub_{name}[] PROGMEM={{']
        lines += [','.join(str(b) for b in data[i:i+24])+',' for i in range(0,len(data),24)]
        lines += ['};']
    lines += [f'#define BENCH_STUB_ENTRY 0x{s["entry"]:x}UL']
    (args.output/'bench_stub.h').write_text('\n'.join(lines)+'\n')
    payload = bytearray(b'\xff'*512)
    payload[:16] = b'UZBENCH1-STOCK4M'
    rows = []
    inventories = {
        '1.7.4': json.loads((args.fixtures/'1.7.4-files.json').read_text()),
        '1.7.0': json.loads((args.fixtures/'1.7.0-provenance.json').read_text())['files']}
    for profile, version in enumerate(('1.7.4','1.7.0'), 1):
        root = args.fixtures/version/'bin'
        sources = [(0,root/'boot_v1.7.bin'),
                   (0x1000,root/'at/1024+1024/user1.2048.new.5.bin'),
                   (0xfe000,root/'blank.bin'),
                   (0x1fc000,root/'esp_init_data_default_v08.bin'),
                   (0x1fe000,root/'blank.bin')]
        for address, source in sources:
            original = source.read_bytes()
            expected = {r['file']:r['sha256'] for r in inventories[version]}
            relative = source.relative_to(args.fixtures/version).as_posix()
            if hashlib.sha256(original).hexdigest() != expected[relative]:
                raise ValueError('Stock fixture differs from provenance: '+relative)
            data = bytearray(original)
            if address == 0:
                assert data[0] == 0xe9
                data[2], data[3] = 2, 0x50 # DIO, 40 MHz, 16 Mbit-C1. Binary registers map 5.
            absolute = BASE+len(payload)
            assert absolute % 512 == 0
            rows.append(dict(profile=profile, version=version, address=address, offset=absolute,
                             bytes=len(data), md5=hashlib.md5(data).hexdigest(),
                             sha256=hashlib.sha256(data).hexdigest(),
                             source_sha256=hashlib.sha256(original).hexdigest()))
            payload.extend(data)
            payload.extend(b'\xff'*(-len(payload)%512))
    meta = BASE+len(payload)
    payload.extend(b'\xff'*512)
    backup = BASE+len(payload)
    payload.extend(b'\xff'*0x400000)
    total = BASE+len(payload)
    h = ['/* Generated physical bench fixture, not a public release. */',
         '#define BENCH_FILENAME "'+args.filename+'"',
         'typedef struct {u8 profile;u32 address,offset,bytes;u8 digest[16];} BenchSegment;',
         f'#define BENCH_SEGMENT_COUNT {len(rows)}', f'#define BENCH_METADATA {meta}UL',
         f'#define BENCH_BACKUP {backup}UL', f'#define BENCH_TOTAL {total}UL',
         'static const BenchSegment bench_segments[] PROGMEM={']
    if args.local_stock_test:h.insert(1,'#define BENCH_LOCAL_STOCK_TEST 1')
    for r in rows:
        h += ['{%d,%dUL,%dUL,%dUL,{%s}},' % (r['profile'],r['address'],r['offset'],r['bytes'],
              ','.join(str(b) for b in bytes.fromhex(r['md5'])))]
    h += ['};']
    (args.output/'bench_assets.h').write_text('\n'.join(h)+'\n')
    (args.output/'BENCH.DEP').write_bytes(payload)
    info = '\n'.join(['name='+('Stock AT 1.7.4 test' if args.local_stock_test else 'UzeNet hardware bench'),'author=UzeNet','year=2026','description=Private stock AT regression and recovery',
                      'dependency='+str((args.output/'BENCH.DEP').resolve())])+'\n'
    (args.output/'gameinfo.properties').write_text(info)
    manifest = dict(flash_bytes=0x400000,segments=rows,metadata_offset=meta,backup_offset=backup,
                    runtime_filename=args.filename,local_stock_test=args.local_stock_test,
                    total_bytes=total,esptool_source_sha256=hashlib.sha256(args.esptool.read_bytes()).hexdigest(),
                    dependency_sha256=hashlib.sha256(payload).hexdigest())
    (args.output/'manifest.json').write_text(json.dumps(manifest,indent=2)+'\n')
    print(json.dumps({'segments':len(rows),'total_bytes':total,'backup_bytes':0x400000}))


if __name__ == '__main__': main()
