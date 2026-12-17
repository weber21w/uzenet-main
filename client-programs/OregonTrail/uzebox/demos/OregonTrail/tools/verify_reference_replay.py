#!/usr/bin/env python3
"""Verify capture provenance and deterministic original replay, ignoring archive timestamps."""
import argparse
import gzip
import hashlib
import json
from pathlib import Path
import zipfile
from analyze_reference_tas import ROOT


def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--capture',type=Path,default=ROOT/'tests/build/tas-replay/full')
    p.add_argument('--repeat',type=Path,default=ROOT/'tests/build/tas-replay/repeat')
    a=p.parse_args();manifest=json.loads((a.capture/'replay_manifest.json').read_text())
    sha=lambda raw:hashlib.sha256(raw).hexdigest()
    for name,want in manifest['capture_files'].items():assert sha((a.capture/name).read_bytes())==want,name
    for item in manifest['firmware'].values():assert hashlib.sha1(Path(item['path']).read_bytes()).hexdigest()==item['sha1']
    frames=manifest['movie_frames']+manifest['tail_frames']
    ram=gzip.decompress((a.capture/'lowram.bin.gz').read_bytes())
    assert len(ram)==frames*4096
    assert ram==gzip.decompress((a.repeat/'lowram.bin.gz').read_bytes())
    log=(a.capture/'frames.tsv').read_bytes();assert log==(a.repeat/'frames.tsv').read_bytes()
    rows=log.decode().splitlines()[1:];assert len(rows)==frames
    assert [int(s.split('\t')[0]) for s in rows]==list(range(1,frames+1))
    final=ram[-4096:];assert list(final[900:904])==[5,48,7,9] and final[916]==2
    with zipfile.ZipFile(a.capture/'snapshots.zip') as za,zipfile.ZipFile(a.repeat/'snapshots.zip') as zb:
        assert za.namelist()==zb.namelist()
        assert all(za.read(n)==zb.read(n) for n in za.namelist())
        count=len(za.namelist())
    report={'result':'MATCH','capture_directories':[str(a.capture.relative_to(ROOT)),str(a.repeat.relative_to(ROOT))],
            'frames':frames,'lowram_bytes_per_frame':4096,'lowram_uncompressed_sha256':sha(ram),
            'frames_tsv_sha256':sha(log),'snapshot_entries_compared':count,
            'all_ram_and_video_snapshot_contents_identical':True,
            'excluded_from_comparison':'ZIP/GZIP container timestamps; emulated bytes and frame logs compared exactly'}
    output=ROOT/'tests/results/tas_accuracy';(output/'determinism.json').write_text(json.dumps(report,indent=2)+'\n')
    comparison=json.loads((output/'port_comparison.json').read_text())
    assert comparison['original_baseline_sha256']==sha((output/'original_tas_baseline.json').read_bytes())
    assert comparison['rom_sha256']==sha((ROOT/'default/OREGON85.UZE').read_bytes())
    print(f'Original replay: PASS (verified capture/firmware hashes, {frames} identical frames, {count} matching RAM/video snapshots)')
    print('Port comparison baseline and tested single-file release hashes: PASS')

if __name__=='__main__':main()
