#!/usr/bin/env python3
"""Minimal DOS 3.3 catalog/binary extractor for the Oregon Trail reference disks.

Designed for standard 35-track, 16-sector, 256-byte .dsk images in DOS sector order.
Binary (type B / $04) files are emitted as their exact payload, with the 4-byte
DOS binary load-address/length header removed. Other file types are emitted as
raw logical file-sector data because their in-file length conventions differ.
"""
from pathlib import Path
import argparse, json, re

TRACKS=35; SECTORS=16; SS=256

def sector(img,t,s):
    if not (0<=t<TRACKS and 0<=s<SECTORS):
        raise ValueError(f'bad T/S {t}/{s}')
    o=(t*SECTORS+s)*SS
    return img[o:o+SS]

def catalog(img):
    vt=sector(img,17,0)
    t,s=vt[1],vt[2]
    seen=set()
    while t and (t,s) not in seen:
        seen.add((t,s)); cat=sector(img,t,s)
        nt,ns=cat[1],cat[2]
        for i in range(7):
            o=0x0b+i*35; e=cat[o:o+35]
            if e[0] in (0,0xff): continue
            name=''.join(chr(x&0x7f) for x in e[3:33]).rstrip()
            yield {
                'name':name,'ts_track':e[0],'ts_sector':e[1],
                'type_raw':e[2],'type':e[2]&0x7f,'locked':bool(e[2]&0x80),
                'sector_count':e[33] | (e[34]<<8),
            }
        t,s=nt,ns

def file_sectors(img,t,s):
    out=bytearray(); seen=set()
    while t and (t,s) not in seen:
        seen.add((t,s)); ts=sector(img,t,s); nt,ns=ts[1],ts[2]
        for o in range(0x0c,0x100,2):
            dt,ds=ts[o],ts[o+1]
            if dt==0: break
            out += sector(img,dt,ds)
        t,s=nt,ns
    return bytes(out)

def safe_name(name):
    name=name.strip().replace('/','_').replace('\\','_')
    return re.sub(r'[^A-Za-z0-9.$ _+()-]','_',name)

def extract_one(img,entry):
    raw=file_sectors(img,entry['ts_track'],entry['ts_sector'])
    meta=dict(entry)
    # MECC .SEQ files are catalogued as type B, but they are fixed-record text
    # files and do NOT carry the usual 4-byte DOS binary load/length header.
    # Treating them as ordinary B files silently removes the first four text
    # bytes from every extracted sequence (e.g. "A tr" from "A trader...").
    if entry['type']==4 and entry['name'].upper().endswith('.SEQ'):
        payload=raw
        meta.update({'format':'MECC_FIXED_SEQ','length':len(payload)})
    elif entry['type']==4 and len(raw)>=4:
        load=raw[0] | (raw[1]<<8); length=raw[2] | (raw[3]<<8)
        payload=raw[4:4+length]
        meta.update({'format':'DOS33_BINARY','load_address':load,'length':length})
    else:
        payload=raw
        meta.update({'format':'RAW_LOGICAL_SECTORS','length':len(payload)})
    return payload,meta

def main():
    ap=argparse.ArgumentParser()
    ap.add_argument('disk')
    ap.add_argument('--out')
    ap.add_argument('--binary-only',action='store_true')
    a=ap.parse_args()
    img=Path(a.disk).read_bytes()
    if len(img)!=TRACKS*SECTORS*SS:
        raise SystemExit(f'expected 143360-byte DOS 3.3 disk, got {len(img)}')
    entries=list(catalog(img))
    if not a.out:
        for e in entries:
            typ={0:'T',1:'I',2:'A',4:'B'}.get(e['type'],f'${e["type"]:02X}')
            print(f'{typ:>3} {e["sector_count"]:3d} {e["name"]}')
        return
    out=Path(a.out);out.mkdir(parents=True,exist_ok=True)
    manifest=[]
    for e in entries:
        if a.binary_only and e['type']!=4: continue
        payload,meta=extract_one(img,e)
        fn=safe_name(e['name'])
        (out/fn).write_bytes(payload)
        meta['output_file']=fn
        manifest.append(meta)
    (out/'manifest.json').write_text(json.dumps(manifest,indent=2))
    print(f'extracted {len(manifest)} files to {out}')

if __name__=='__main__': main()
