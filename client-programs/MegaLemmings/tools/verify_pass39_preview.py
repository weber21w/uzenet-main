#!/usr/bin/env python3
from pathlib import Path
import re,struct
root=Path(__file__).resolve().parents[1]
levels=(root/'levels.c').read_text()
h=(root/'levels.h').read_text()
d=(root/'default/MEGALEMM.DAT').read_bytes()

def need(x,msg):
    if not x: raise SystemExit('FAIL: '+msg)
need('#define MEGALEMMINGS_PACK_VERSION 15u' in h and '#define MEGALEMMINGS_PACK_ENTRY_SIZE 258u' in h,'v15/258 runtime constants')
need('return selectorRead(index,144u,dst,LEVEL_PREVIEW_BYTES);' in levels,'preview is not a direct directory/cache read')
body=levels[levels.index('u8 Levels_BuildPreview'):levels.index('static u8 streamInfo')]
need('Levels_BeginStream' not in body and 'previewRle' not in body,'runtime preview still decompresses level visual stream')
magic,ver,hs,es,count,doff,dataoff,_=struct.unpack_from('<4sHHHHII12s',d,0)
need((magic,ver,hs,es,doff,dataoff)==(b'UZLP',15,32,258,32,32+258*count) and 470<=count<=610,'v15 pack header')
need(len(d)>=dataoff,'pack directory bounds')
# Every preview should be present, and normal levels should not all be blank.
nonblank=0
for i in range(count):
    pv=d[32+i*258+144:32+i*258+240]
    need(len(pv)==96,f'preview {i} length')
    nonblank += any(pv)
need(nonblank>=count-20,'unexpectedly sparse preview catalogue')
print(f'PASS: Pass 39 prebuilt 96-byte selector previews; {nonblank}/{count} nonblank; no runtime visual decompression')
