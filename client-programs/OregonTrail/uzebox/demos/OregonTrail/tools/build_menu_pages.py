#!/usr/bin/env python3
"""Compress original static menu pages for the same-file cold-data section."""
from pathlib import Path
import hashlib,json
from mecc_pck_encode import encode_pck
from mecc_pck_decode import decode_pck,colmajor_to_rowmajor
ROOT=Path(__file__).resolve().parents[1]
def main():
    source=ROOT/'data/runtime/menu_pages';out=ROOT/'data/generated/menu_pages';out.mkdir(exist_ok=True)
    manifest=json.loads((source/'manifest.json').read_text());entries=[]
    for e in manifest['pages']:
        raw=(source/(e['name']+'.hgr')).read_bytes();assert len(raw)==7680 and hashlib.sha256(raw).hexdigest()==e['hgr_sha256']
        packed=encode_pck(bytes(raw[y*40+x]for x in range(40)for y in range(192)))
        assert colmajor_to_rowmajor(decode_pck(packed)[0])==raw
        (out/(e['name']+'.pck')).write_bytes(packed)
        entries.append(dict(name=e['name'],length=len(packed),sha256=hashlib.sha256(packed).hexdigest(),hgr_sha256=e['hgr_sha256']))
    (out/'manifest.json').write_text(json.dumps(dict(pages=entries,total_bytes=sum(e['length']for e in entries)),indent=2)+'\n')
    print('Cold static menu pages:',len(entries),sum(e['length']for e in entries),'bytes; no additional resident-bank space')
if __name__=='__main__':main()
