#!/usr/bin/env python3
"""Read a bench card without modifying it; archive and verify ESP recovery data."""
import argparse
import hashlib
import json
import os
from pathlib import Path


def save(path,data):
    with path.open('xb') as f:f.write(data);f.flush();os.fsync(f.fileno())
    if hashlib.sha256(path.read_bytes()).digest()!=hashlib.sha256(data).digest():
        raise IOError('Host copy readback differs: '+str(path))


def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--card',type=Path,required=True)
    p.add_argument('--geometry',type=Path,required=True)
    p.add_argument('--backup-result',type=Path,required=True)
    p.add_argument('--staged',type=Path,required=True)
    p.add_argument('--original-probe',type=Path,required=True)
    p.add_argument('--output',type=Path,required=True)
    a=p.parse_args()
    if a.output.resolve().is_relative_to(a.card.resolve()):p.error('Archive must be off the card')
    g=json.loads(a.geometry.read_text());r=json.loads(a.backup_result.read_text())
    staged=json.loads(a.staged.read_text());probe=json.loads(a.original_probe.read_text())
    if not(r.get('success') and r.get('completed_bytes')==4194304):p.error('No verified original backup result')
    a.output.mkdir(parents=True,exist_ok=False,mode=0o700)
    source=a.card/'HWTEST.UZE';data=source.read_bytes()
    # Keep evidence even if a following validation fails.
    save(a.output/'HWTEST-from-console.UZE',data)
    if hashlib.sha256(source.read_bytes()).digest()!=hashlib.sha256(data).digest():
        raise IOError('Two card reads differ')
    if len(data)!=g['total_bytes']:raise ValueError('Unexpected bench file length')
    meta=data[g['metadata_offset']:g['metadata_offset']+512]
    if meta[:8]!=b'ESPBACK1':raise ValueError('Committed ESP backup marker missing')
    if meta[8:24].hex()!=r['public_chip_identity']:raise ValueError('Backup belongs to a different ESP')
    if int.from_bytes(meta[24:28],'little')!=int(r['flash_id'],16):raise ValueError('Flash ID differs')
    flash=data[g['backup_offset']:g['backup_offset']+4194304]
    expected=meta[32:48]
    if hashlib.md5(flash).digest()!=expected:raise ValueError('ESP recovery checksum mismatch')
    if hashlib.md5(flash[:4096]).hexdigest()!=probe['boot_sector_md5']:
        raise ValueError('Original ESP boot-sector checksum differs')
    clean=data[:g['metadata_offset']]+bytes([255])*(len(data)-g['metadata_offset'])
    normalized=hashlib.sha256(clean).hexdigest()
    immutable_ok=normalized==staged['files']['HWTEST.UZE']['sha256']
    save(a.output/'esp-original-full-flash.bin',flash)
    result={'verified':True,'bytes':len(flash),'md5':expected.hex(),
            'sha256':hashlib.sha256(flash).hexdigest(),'immutable_bench_data_matches_staged':immutable_ok,
            'normalized_bench_sha256':normalized,'whole_card_file_sha256':hashlib.sha256(data).hexdigest(),
            'public_chip_identity':r['public_chip_identity'],'flash_id':r['flash_id'],
            'card_modified':False}
    (a.output/'result.json').write_text(json.dumps(result,indent=2)+'\n')
    print(json.dumps(result),flush=True)


if __name__=='__main__':
    os.umask(0o077)
    main()
