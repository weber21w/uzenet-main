#!/usr/bin/env python3
"""Index a BizHawk BK2 without pretending to replay or convert its inputs."""
import argparse
from collections import Counter
import hashlib
import json
from pathlib import Path
import zipfile

ROOT=Path(__file__).resolve().parents[1]

def index(path):
    with zipfile.ZipFile(path) as movie:
        header=dict(line.split(' ',1) for line in movie.read('Header.txt').decode('utf-8-sig').splitlines() if ' ' in line)
        lines=movie.read('Input Log.txt').decode('utf-8-sig').splitlines()
        keyline=next(line for line in lines if line.startswith('LogKey:'))
        keys=keyline.split('#',1)[1].rstrip('|').split('|')
        counts=Counter(); presses=[]; segments=[]; previous=set(); frame=0
        for line in lines:
            if not line.startswith('|'): continue
            state=line.strip('|')
            if len(state)<len(keys) or any(c!='.' for c in state[len(keys):]):
                raise ValueError(f'unsupported active controller fields at frame {frame}')
            active={key for key,value in zip(keys,state) if value!='.'}
            counts.update(active)
            if active!=previous:
                segments.append({'frame':frame,'keys':sorted(active)})
                pressed=sorted(active-previous)
                if pressed: presses.append({'frame':frame,'keys':pressed})
            previous=active; frame+=1
        disks={p.name:hashlib.sha1(p.read_bytes()).hexdigest().upper() for p in sorted((ROOT/'reference/disks').glob('*.dsk'))}
        game_hash=header.get('SHA1')
        bundled=hashlib.sha1(b''.join(bytes.fromhex(h) for h in disks.values())).hexdigest().upper()
        return {'movie':str(path.relative_to(ROOT)) if path.is_relative_to(ROOT) else path.name,
                'movie_sha256':hashlib.sha256(path.read_bytes()).hexdigest(),'header':header,
                'frame_numbering':'zero-based input frames; no assumed video rate',
                'frames':frame,'pressed_frames_by_key':dict(sorted(counts.items())),
                'disk_switches':[e for e in presses if any('Disk' in k for k in e['keys'])],
                'reference_disk_sha1':disks,'header_matches_individual_disk':game_hash in disks.values(),
                'bundled_game_sha1':bundled,'header_matches_bundled_game':game_hash==bundled,
                'bundled_hash_scheme':'BizHawk 1.10 XmlGame: SHA1(binary SHA1(disk1) + binary SHA1(disk2))',
                'limitations':['Input index only; original replay evidence is recorded separately under tests/results/tas_accuracy.',
                    'The header identifies the two-disk bundle, not an individual disk.',
                    'No direction inputs occur; the completed original replay uses Barlow and does not establish raft cadence.'],
                'keypress_events':presses,'input_changes':segments}

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('movie',nargs='?',type=Path,default=ROOT/'reference/adelikat-oregontrail.bk2')
    parser.add_argument('--output',type=Path,default=ROOT/'tests/results/reference_tas_index.json')
    args=parser.parse_args(); report=index(args.movie.resolve())
    args.output.parent.mkdir(parents=True,exist_ok=True)
    args.output.write_text(json.dumps(report,indent=2)+'\n')
    print(json.dumps({k:report[k] for k in ('movie','frames','disk_switches','pressed_frames_by_key','limitations')},indent=2))

if __name__=='__main__': main()
