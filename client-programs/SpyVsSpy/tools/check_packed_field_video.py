#!/usr/bin/env python3
"""Exercise the raw-row lookahead raster with the published-field pixel oracle.

The two selected raw packets are loaded before scanout. Full field streaming,
physical geometry, source cadence, audio/UART and gameplay remain unfinished.
"""
import argparse
from hashlib import sha256
import json
from pathlib import Path
import struct
import check_cached_field_video as fixture
from build_packed_field_video import build
from generate_packed_scanline import generate
from check_pair_video import fixtures
from check_sparse import packed
from rom import ROOT,write_if_changed

native_inputs=fixture.field_inputs
native_metadata=fixture.metadata


def field_inputs(args):
    archives,rows=native_inputs(args)
    if args.limit:return archives,rows
    extra=[];bg=packed(bytes(256))
    for name,line0,line1,pal,colors,mask,path in fixtures():
        extra.append(('pairs-'+name,line0,line1,pal,colors,mask))
    for bit in range(32):
        packets=[]
        for shift in (bit,31-bit):
            flags=1<<shift;body=bytearray()
            for c in range(32):body.extend(bytes((bit*7+c*13+i*17)&255 for i in range(4 if flags>>c&1 else 2)))
            packets.append(flags.to_bytes(4,'little')+body)
        extra.append((f'mask-bit-{bit}',*packets,bytes([0xe4])*4,bytes(range(32)),30))
    for flags in (0x55555555,0xaaaaaaaa):
        body=bytes((i*73+17)&255 for i in range(96));line=flags.to_bytes(4,'little')+body
        extra.append((f'alternating-{flags:08x}',line,line[:4]+line[5:]+line[4:5],bytes([0xe4])*4,bytes(range(32)),30))
    args.row_limit_for={}
    for name,line0,line1,pal,colors,mask in extra:
        packets=[line0,line1]+[bg]*238;offsets=[0]
        for packet in packets:offsets.append(offsets[-1]+len(packet))
        raw=bytearray(64);raw[:7]=b'SPRS'+bytes([1,0x90,mask]);struct.pack_into('<HHHH',raw,8,240,offsets[-1],64,606);raw[16:48]=colors
        raw+=struct.pack('<241H',*offsets)+pal*15+b''.join(packets)
        path=ROOT/'data/tests/packed-field-video/inputs'/(name+'.bin');write_if_changed(path,bytes(raw))
        rows.append((name,path,bytes(raw)));args.row_limit_for[name]=2
    return archives,rows


def main(args):
    write_if_changed(ROOT/'data/sparse/packed-scanline.inc',generate())
    paths=('tools/check_packed_field_video.py','tools/build_packed_field_video.py','tools/generate_packed_scanline.py',
           'tools/check_pair_video.py','src/sparse_packet.S','tests/packed_row_adapter.S','videoModeSpyPacked/scanout.S',
           'src/packed_video_config.h','data/sparse/packed-scanline.inc')
    hashes={p:sha256((ROOT/p).read_bytes()).hexdigest() for p in paths}
    fixture.build=build
    args.cache_bytes=96;args.colors_offset=60;args.mask_offset=93
    fixture.metadata=lambda raw:(native_metadata(raw)[0][150:],native_metadata(raw)[1])
    def raw_buffers(raw,lines):
        result=bytearray(native_metadata(raw)[0]+bytes(10))
        result[:len(lines[0])]=lines[0];result[128:128+len(lines[1])]=lines[1]
        return bytes(result)
    fixture.row_buffers=raw_buffers
    fixture.pairs=lambda raw:raw+bytes(128-len(raw))
    fixture.field_inputs=field_inputs
    fixture.main(args)
    if args.build_only:return
    path=ROOT/'data/tests/packed-field-video'/('quick-report.json' if args.limit else 'report.json')
    r=json.loads(path.read_text());r['scope']=__doc__
    assert hashes=={p:sha256((ROOT/p).read_bytes()).hexdigest() for p in paths}
    r['sources'].update(hashes)
    r['uses_raw_packets']=True;r['row_packet_capacity']=128;r['prefix_colors']=8;r['cached_tail_colors']=0
    write_if_changed(path,json.dumps(r,indent=2)+'\n')


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--emulator');p.add_argument('--kernel',required=True);p.add_argument('--packrom',required=True)
    p.add_argument('--avr-prefix',default='avr-');p.add_argument('--limit',type=int);p.add_argument('--build-only',action='store_true');main(p.parse_args())
