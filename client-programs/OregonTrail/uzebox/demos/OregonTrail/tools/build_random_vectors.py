#!/usr/bin/env python3
"""Capture original RND transitions; optionally generate isolated ROM oracle cases.

The oracle needs a local py65 source directory only when regenerating fixtures.
Normal preflight runs committed fixtures without firmware or py65.
"""
import argparse
import csv
import gzip
import hashlib
import json
from pathlib import Path
import random
import sys
import zipfile
ROOT=Path(__file__).resolve().parents[1]

def main():
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--py65-root',type=Path,required=True)
    a=p.parse_args();sys.path.insert(0,str(a.py65_root.resolve()))
    from py65.devices.mpu6502 import MPU
    import py65.devices.mpu6502 as cpu_source
    root=ROOT/'tests/build/tas-replay';capture=root/'rng';manifest=json.loads((capture/'replay_manifest.json').read_text())
    for n,h in manifest['capture_files'].items():assert hashlib.sha256((capture/n).read_bytes()).hexdigest()==h,n
    raw=gzip.decompress((capture/'lowram.bin.gz').read_bytes())
    assert raw==gzip.decompress((root/'full/lowram.bin.gz').read_bytes())
    assert (capture/'frames.tsv').read_bytes()==(root/'full/frames.tsv').read_bytes()
    with zipfile.ZipFile(capture/'snapshots.zip') as z,zipfile.ZipFile(root/'full/snapshots.zip') as original:
        assert all(z.read(n)==original.read(n) for n in original.namelist())
        snapshots=len(original.namelist())
    calls=list(csv.DictReader((capture/'rng.tsv').open(),delimiter='\t'))
    assert len(calls)==2362
    rom=(root/'AppleIIe.rom').read_bytes();assert hashlib.sha1(rom).hexdigest()=='b8ea90abe135a0031065e01697c4a3a20d51198b'
    def oracle(seed,argument):
        machine=MPU();machine.memory[0xc000:]=rom;machine.memory[0xc9:0xce]=seed
        machine.memory[0x9d:0xa3]=[argument[0],argument[1]|128,*argument[2:],argument[1]]
        machine.pc=0xefae;machine.stPushWord(0x1ff)
        for _ in range(10000):
            if machine.pc==0x200:return bytes(machine.memory[0xc9:0xce]).hex()
            machine.step()
        raise RuntimeError('original RND routine did not return')
    gen=random.Random(0x1985);positive=[];negative=[]
    special=[bytes(5),bytes.fromhex('761f5ffba5'),bytes.fromhex('804fc75200'),bytes.fromhex('6860830000'),bytes.fromhex('8037000095')]
    # E9B0's zero-byte multiplication shortcut has an observable carry quirk.
    # Uniform random bytes almost never exercise consecutive zero groups.
    for mask in range(16):
        for exponent in (1,64,127,128,129):
            for value in (1,0x37,0x7f,0x95,0xff):
                special.append(bytes([exponent])+bytes((value if mask&(1<<i) else 0) & (127 if i==0 else 255) for i in range(4)))
    for i in range(4096+len(special)):
        seed=special[i] if i<len(special) else bytes([gen.randrange(130),gen.randrange(128),gen.randrange(256),gen.randrange(256),gen.randrange(256)])
        positive.append([seed.hex(),oracle(seed,bytes.fromhex('8100000000'))])
    for magnitude in [0,1,2,7,255,256,257,32767,32768,65535]+[gen.randrange(65536) for _ in range(502)]:
        seed=bytes.fromhex('804fc75200')
        if magnitude:
            exp=magnitude.bit_length()+128;man=magnitude<<(32-magnitude.bit_length())
            argument=bytes([exp])+man.to_bytes(4,'big')
        else:argument=bytes(5)
        negative.append([magnitude,oracle(seed,argument)])
    chains=[]
    for initial in special[4::17]:
        seed=initial
        steps=[]
        for _ in range(128):
            seed=bytes.fromhex(oracle(seed,bytes.fromhex('8100000000')));steps.append(seed.hex())
        chains.append({'initial':initial.hex(),'steps':steps})
    out={'provenance':manifest,'observer_preserves_frame_logs_lowram_and_snapshots':snapshots,
         'rom_sha256':hashlib.sha256(rom).hexdigest(),'rom_routine':'$EFAE',
         'isolated_oracle_cpu_sha256':hashlib.sha256(Path(cpu_source.__file__).read_bytes()).hexdigest(),
         'calls':calls,'positive_oracle_cases':positive,'negative_integer_oracle_cases':negative,'continuous_oracle_chains':chains}
    (ROOT/'tests/fixtures/random_original.json').write_text(json.dumps(out,indent=2)+'\n')
    print(f'Original random fixtures: {len(calls)} TAS calls, {len(positive)} positive seeds, {len(negative)} negative integer seeds')
if __name__=='__main__':main()
