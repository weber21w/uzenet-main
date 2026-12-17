#!/usr/bin/env python3
"""Preserve work/phase evidence for a future native FLOAT cost counter.

These test fixtures must never be used as a sequence of runtime tick periods.
A correct clock must calculate work for new party states, RNG and inputs.
"""
import csv,gzip,hashlib,json,zipfile
from pathlib import Path
from analyze_reference_tas import variables
ROOT=Path(__file__).resolve().parents[1]
def main():
 scenarios=[]
 for capture in ('raft-work-probe70','raft-work-drift70'):
  folder=ROOT/'tests/build/tas-replay'/capture;manifest=json.loads((folder/'replay_manifest.json').read_text())
  for n in ('snapshots.zip','raft.tsv','raft_detail.tsv'):assert hashlib.sha256((folder/n).read_bytes()).hexdigest()==manifest['capture_files'][n]
  rows=list(csv.DictReader((folder/'raft.tsv').open(),delimiter='\t'));starts={int(r['tick']):r for r in rows if r['line']=='1070'};ends={int(r['tick']):r for r in rows if r['line']=='1170'}
  details=list(csv.DictReader((folder/'raft_detail.tsv').open(),delimiter='\t'));entries=[]
  with zipfile.ZipFile(folder/'snapshots.zip') as z:
   for tick in sorted(starts.keys()&ends.keys()):
    raw=z.read(f'raft/{tick:04}_1070.bin');after=z.read(f'raft/{tick:04}_1170.bin');before=variables(raw);result=variables(after);assert result['scalars']['TC']==before['scalars']['TC']+1
    base=int(starts[tick]['cycles']);phases={}
    for d in details:
     line=int(d['line'])
     if int(d['tick'])==tick and d['kind']=='line' and line in (1090,1100,1140,1150,1170) and str(line) not in phases:phases[str(line)]=int(d['cycles'])-base
    vartab=int.from_bytes(raw[0x69:0x6b],'little');varend=int.from_bytes(raw[0x6b:0x6d],'little')
    entries.append({'tick':tick,'cycles_to_1170':int(ends[tick]['cycles'])-base,'line_phase_cycles':phases,'before':before,'after':result,'scalar_table_start':vartab,'scalar_table_bytes':raw[vartab:varend].hex(),'source_before':f'raft/{tick:04}_1070.bin','source_after':f'raft/{tick:04}_1170.bin'})
  scenarios.append({'capture':capture,'source_movie_sha256':manifest['movie_sha256'],'source_snapshots_sha256':manifest['capture_files']['snapshots.zip'],'core_dll_sha256':manifest['core_dll_sha256'],'core_modified':manifest['core_modified'],'entries':entries})
 data={'scenarios':scenarios,'scope':'Original D805 statement-dispatch clocks and public BASIC states; independent timing oracle for native work accounting. Not a runtime replay-period table. Collision dialogs and disk/transition waits are outside these body intervals.'}
 path=ROOT/'tests/fixtures/raft_timing_original.json.gz';path.write_bytes(gzip.compress(json.dumps(data,separators=(',',':')).encode(),mtime=0));print('Original timing cases:',sum(len(s['entries']) for s in scenarios),'fixture bytes:',path.stat().st_size)
if __name__=='__main__':main()
