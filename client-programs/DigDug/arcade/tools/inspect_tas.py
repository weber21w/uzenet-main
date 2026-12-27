#!/usr/bin/env python3
"""Inspect a BizHawk BK2 (or ZIP containing one) before choosing a parity oracle."""
import argparse,hashlib,io,json,zipfile
from collections import Counter
from decimal import Decimal
from pathlib import Path
p=argparse.ArgumentParser(description=__doc__)
p.add_argument('movie',type=Path)
p.add_argument('--output',type=Path)
p.add_argument('--inputs-output',type=Path,help='Write lossless named-controller input runs; no target/timing conversion')
a=p.parse_args();data=a.movie.read_bytes();source_sha=hashlib.sha256(data).hexdigest();member=None
with zipfile.ZipFile(io.BytesIO(data)) as outer:
    if 'Header.txt' in outer.namelist():movie_data=data
    else:
        members=[n for n in outer.namelist() if n.lower().endswith('.bk2')]
        if len(members)!=1:raise ValueError('Expected one BK2 movie in archive')
        member=members[0];movie_data=outer.read(member)
with zipfile.ZipFile(io.BytesIO(movie_data)) as movie:
    header={}
    for line in movie.read('Header.txt').decode('utf-8-sig').splitlines():
        if line.strip():
            key,_,value=line.partition(' ');header[key]=value
    sync=json.loads(movie.read('SyncSettings.json'))
    lines=movie.read('Input Log.txt').decode('utf-8-sig').splitlines()
    logkey=next(line.removeprefix('LogKey:') for line in lines if line.startswith('LogKey:'))
    groups=[[name for name in group.split('|') if name] for group in logkey.split('#') if group]
    names=[name for group in groups for name in group]
    if len(set(names))!=len(names):raise ValueError('Ambiguous duplicate controller names')
    rows=[line for line in lines if line.startswith('|')]
    runs=[];counts=Counter();first={}
    for frame,row in enumerate(rows):
        fields=row[1:-1].split('|')
        if len(fields)!=len(groups) or any(len(values)!=len(keys) for values,keys in zip(fields,groups)):
            raise ValueError(f'Controller layout mismatch at frame {frame}')
        pressed=[key for values,keys in zip(fields,groups) for char,key in zip(values,keys) if char!='.']
        for key in pressed:counts[key]+=1;first.setdefault(key,frame)
        if runs and runs[-1]['pressed']==pressed:runs[-1]['frames']+=1
        else:runs.append(dict(start_frame=frame,frames=1,pressed=pressed))
    attoseconds=Decimal(header['VsyncAttoseconds'])
    mismatch=header.get('GameName')!='Dig Dug (rev 2)'
    report={'source':str(a.movie),'source_sha256':source_sha,'archive_member':member,
            'movie_sha256':hashlib.sha256(movie_data).hexdigest(),'header':header,'sync_settings':sync,
            'frames':len(rows),'fps':float(Decimal(10)**18/attoseconds),
            'duration_seconds':float(len(rows)*attoseconds/Decimal(10)**18),
            'controller_groups':groups,'pressed_frame_counts':dict(counts),'first_pressed_frame':first,
            'input_runs':len(runs),'target':'Original 1982 Dig Dug, Namco rev 2',
            'game_name_matches_target':not mismatch,'parity_verified':False,
            'reason':('Movie identifies a different game/driver; inputs cannot establish parity for the 1982 rev-2 port.' if mismatch else
                      'Game name alone is insufficient: verify ROM identity, DIP settings, reset state, input sampling and native tick alignment before replay.')}
if a.output:a.output.write_text(json.dumps(report,indent=2)+'\n')
if a.inputs_output:a.inputs_output.write_text(json.dumps({'movie_sha256':report['movie_sha256'],'vsync_attoseconds':header['VsyncAttoseconds'],'controls':names,'runs':runs},indent=2)+'\n')
print(json.dumps(report,indent=2))
