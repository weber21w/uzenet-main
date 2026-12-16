#!/usr/bin/env python3
"""Combine Classic and upstream FX courses into one bank-0 AGPK v2 payload."""
from pathlib import Path
import argparse
import json
import struct
from verify_course_pack import crc16_ccitt, verify_pack
p=argparse.ArgumentParser()
p.add_argument('--classic',type=Path,required=True)
p.add_argument('--output',type=Path,required=True)
a=p.parse_args()
root=Path(__file__).resolve().parent
catalog=json.loads((root/'courses.json').read_text())
classic=a.classic.read_bytes()[32:]
parts=[]
for item in catalog:
    if item['source']=='classic':
        course=bytearray(classic)
    else:
        original=(root/item['source']).read_bytes()
        holes=original[0]
        if len(original)!=256+holes*1024:raise ValueError('invalid upstream FX course size')
        course=bytearray(original)
        # Upstream FX names start at 19; v2 reserves byte 19 for stable save ID.
        course[20:52]=original[19:51]
        course[52:84]=original[51:83]
        course[84:256]=original[83:255]
    course[19]=item['id']
    name=item['name'].encode('ascii')
    if len(name)>31:raise ValueError('course name too long')
    course[20:52]=name+b'\0'*(32-len(name))
    parts.append(course)
if not 1<=len(parts)<=3:raise ValueError('catalog supports 1..3 courses')
header=bytearray(32);header[:4]=b'AGPK';header[4]=2;header[5]=len(parts)
size=32+sum(map(len,parts))
if size>=65536:raise ValueError('catalog exceeds immutable SPI RAM bank')
struct.pack_into('<HH',header,6,32,size)
offset=32
for i,part in enumerate(parts):
    struct.pack_into('<H',header,12+2*i,offset);offset+=len(part)
pack=header+b''.join(parts)
struct.pack_into('<H',pack,10,crc16_ccitt(pack))
a.output.write_bytes(pack)
verify_pack(a.output)
