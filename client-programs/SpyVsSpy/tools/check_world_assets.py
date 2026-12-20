#!/usr/bin/env python3
"""Verify decoded placements against the original $843A seed consumer.

Expected plane contents come from typed ROM records, independently of the
native implementation and original instruction execution used as the consumer.
"""
import argparse
from hashlib import sha256
import json
from pathlib import Path
import sys
from rom import ROOT, Rom, source_rom, write_if_changed
from source_call_oracle import reference
from world_assets import extract_world_data


def main(args):
    if args.py65_path: sys.path.insert(0,str(Path(args.py65_path).resolve()))
    from py65.devices.mpu6502 import MPU
    rom=Rom.read(source_rom())
    files,summary=extract_world_data(rom)
    for name,value in files.items(): assert (ROOT/'data'/name).read_bytes()==value,name
    metadata=json.loads(files['world/metadata.json'])
    count=0
    for level in range(8):
        record=metadata['levels'][level]
        for alias in (level,level+128):
            before=bytearray((i*73+19)&255 for i in range(2048))
            before[0x5d]=alias
            for base in metadata['item_plane_bases']: before[base:base+72]=bytes(72)
            after,video,waits,samples,value=reference(MPU,rom,(0x843a,'source seed',None),0,before,bytes(2084),bytes(3))
            assert waits==samples==0 and video==bytes(2084)
            expected={p['state_address']:p['item'] for p in record['placements']}
            for base in metadata['item_plane_bases']:
                assert after[base:base+72]==bytes(expected.get(a,0) for a in range(base,base+72)),(level,alias,hex(base))
            assert int.from_bytes(after[0x64:0x66],'little')==record['source']
            count+=1
    report={'passed':True,'rom_sha256':rom.digest,'scope':__doc__,'cases':count,
            'plane_bytes_compared':count*6*72,'placements_checked':count*7,'summary':summary,
            'metadata_sha256':sha256(files['world/metadata.json']).hexdigest(),
            'checker_sha256':sha256(Path(__file__).read_bytes()).hexdigest()}
    write_if_changed(ROOT/'data/world/source-oracle.json',json.dumps(report,indent=2)+'\n')
    print(f'PASS: {count} original level seeds match decoded placements ({count*6*72} plane bytes)')


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--py65-path')
    main(p.parse_args())
