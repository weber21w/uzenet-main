#!/usr/bin/env python3
"""Original FLOAT body matrix with explicit new RNG/input checkpoints.

These are independently executed source expressions, not complete new games.
Recorded original runs remain separate continuous holdout fixtures.
"""
import argparse,csv,gzip,hashlib,json,random,zipfile
from pathlib import Path
from analyze_reference_tas import variables
from raft_timing_oracle import original_clock,ROOT

def scalar_indices(raw):
 begin=int.from_bytes(raw[0x69:0x6b],'little');end=int.from_bytes(raw[0x6b:0x6d],'little');result={}
 for i,address in enumerate(range(begin,end,7)):
  a,b=raw[address:address+2]
  if not (a&128 or b&128):result[chr(a)+(chr(b) if b else '')]=i
 return result,(end-begin)//7

def main():
 ap=argparse.ArgumentParser();ap.add_argument('--cases',type=int,default=1536);args=ap.parse_args();gen=random.Random(0x10701090);cases=[]
 with original_clock() as oracle:
  for capture in ('raft-work-probe70','raft-work-drift70'):
   folder=ROOT/'tests/build/tas-replay'/capture;manifest=json.loads((folder/'replay_manifest.json').read_text());assert not manifest['core_modified']
   assert hashlib.sha256((folder/'snapshots.zip').read_bytes()).hexdigest()==manifest['capture_files']['snapshots.zip']
   rows={int(r['tick']):r for r in csv.DictReader((folder/'raft.tsv').open(),delimiter='\t') if r['line']=='1070'}
   with zipfile.ZipFile(folder/'snapshots.zip') as z:
    for index in range(args.cases//2):
     tick=1 if index<24 else gen.choice(list(rows));row=rows[tick];name=f'raft/{tick:04}_1070.bin';before=bytearray(z.read(name));card=z.read(f'raft_lc/{tick:04}_1070.bin')
     # Only replace the RND seed and supplied input, preserving live machine
     # sprite/background history and the source variable/array layout.
     before[0xc9:0xce]=bytes((gen.randrange(118,129),gen.randrange(128),gen.randrange(256),gen.randrange(256),gen.randrange(256)))
     key=gen.choice((0,8,10,11,21,32,128,136,138,139,149,160))
     after,phases=oracle(before,card,row,key);state=variables(before);result=variables(after);indices,count=scalar_indices(before);end_indices,end_count=scalar_indices(after)
     cases.append(dict(capture=capture,checkpoint_tick=tick,checkpoint_snapshot=name,mutations=['RND seed','raw input latch'],before=state,after=result,before_indices=indices,before_count=count,after_indices=end_indices,after_count=end_count,before_dpb=bytes(before[0x3a85:0x3ab5]).hex(),after_dpb=after[0x3a85:0x3ab5].hex(),terminal_line=int.from_bytes(after[0x75:0x77],'little'),line_phase_cycles={'1090':phases[0],'1140':phases[1],'1115':phases[3]},cycles_to_1170=phases[2],graphics_cycles=oracle.graphics_cycles))
   print(capture,len(cases),'source work cases',flush=True)
  continuous=[]
  reference=json.loads(gzip.decompress((ROOT/'tests/fixtures/raft_timing_original.json.gz').read_bytes()))
  for scenario in reference['scenarios']:
   folder=ROOT/'tests/build/tas-replay'/scenario['capture'];rows={int(r['tick']):r for r in csv.DictReader((folder/'raft.tsv').open(),delimiter='\t') if r['line']=='1070'};entries=[]
   with zipfile.ZipFile(folder/'snapshots.zip') as z:
    for entry in scenario['entries']:
     tick=entry['tick'];before=z.read(entry['source_before']);expected=z.read(entry['source_after']);state=variables(before);key=int(variables(expected)['scalars']['KE']);after,phases=oracle(before,z.read(f'raft_lc/{tick:04}_1070.bin'),rows[tick],key)
     assert variables(after)==variables(expected)
     assert phases[:3]==[entry['line_phase_cycles']['1090'],entry['line_phase_cycles']['1140'],entry['cycles_to_1170']]
     entries.append(dict(before=state,after=variables(after),before_dpb=before[0x3a85:0x3ab5].hex(),after_dpb=after[0x3a85:0x3ab5].hex(),graphics_cycles=oracle.graphics_cycles,tick=tick,line_phase_cycles={**entry['line_phase_cycles'],'1115':phases[3]},cycles_to_1170=entry['cycles_to_1170'],scalar_table_bytes=entry['scalar_table_bytes']))
   continuous.append(dict(capture=scenario['capture'],entries=entries))
   print(scenario['capture'],len(entries),'unchanged original bodies',flush=True)
  data=dict(cases=cases,continuous=continuous,provenance=oracle.provenance,scope='Independent original-code body runs from labeled original checkpoints, with new RND seeds and raw input values. Sprite history/variable layout retained. No runtime period list; no complete new input-only games claimed.')
 path=ROOT/'tests/fixtures/raft_work_original.json.gz';path.write_bytes(gzip.compress(json.dumps(data,separators=(',',':')).encode(),mtime=0));print('Work fixture:',len(cases),'cases,',path.stat().st_size,'bytes')
if __name__=='__main__':main()
