#!/usr/bin/env python3
"""Audit embedded WATCH streams and write a candidate DAT with valid proofs.

Keep winning embedded streams byte-for-byte. For failed streams, try original
replays for the same source level at offset -60 only, and require both engines
to win. Withdraw a WATCH entry if no replacement wins. Geometry/music bytes
are preserved; the input DAT is never overwritten by this tool.
"""
import argparse
import hashlib
import json
import os
from pathlib import Path
import struct
import subprocess
from build_solution_pack import parse_replay
from lix_source import level_paths
from scan_replay_corpus import norm_rel, replay_filename, parse_probe, replay_event_count

ROOT=Path(__file__).resolve().parent.parent

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('work',type=Path); p.add_argument('output',type=Path)
    a=p.parse_args(); work=a.work.resolve(); output=a.output.resolve()
    dat=ROOT/'default/MEGALEMM.DAT'
    if output==dat.resolve(): p.error('output must be a separate candidate file')
    original=dat.read_bytes(); b=bytearray(original)
    if b[:6]!=b'UZLP\x0f\x00': p.error('expected UZLP v15')
    off=int.from_bytes(b[20:24],'little'); tail=b[off:]
    if tail[:8]!=b'UZRS\x01\x10\x04\x00': p.error('expected UZRS v1')
    count=int.from_bytes(tail[8:10],'little'); dataoff=int.from_bytes(tail[12:16],'little')
    source=level_paths(work/'LixD')
    manifest=json.loads((ROOT/'tools/MegaLemmings_manifest.json').read_text())
    names={norm_rel(source[r['source_index']].relative_to(work/'LixD/levels').as_posix()):r['index']
           for r in manifest['levels'] if r.get('kind')=='preserved'}
    replays={}
    for rp in sorted((work/'replays').rglob('*.txt')):
        name=replay_filename(rp)
        if name and norm_rel(name) in names and replay_event_count(rp)<=200:
            replays.setdefault(names[norm_rel(name)],[]).append(rp)
    ref=json.loads((work/'reference.json').read_text())
    env=os.environ.copy(); env.pop('MEGALEMMINGS_TRACE',None)
    env['LD_LIBRARY_PATH']=ref['library_path']+':'+env.get('LD_LIBRARY_PATH','')
    probe=ROOT/'host/replay_probe'; records=[]; streams={}
    for i in range(count):
        rel,size=struct.unpack_from('<HH',tail,16+4*i)
        if not size: continue
        run=subprocess.run([str(probe),str(i),'0','--watch'],cwd=ROOT/'host',capture_output=True,text=True)
        status=parse_probe(run.stdout)
        if status is None: raise RuntimeError(run.stderr)
        record=dict(level=i,before=status,action='retain',attempts=[])
        record['previous_stream_hex']=tail[dataoff+rel:dataoff+rel+size].hex()
        if status['won']:
            streams[i]=tail[dataoff+rel:dataoff+rel+size]
        else:
            record['action']='withdraw'
            for rp in replays.get(i,[]):
                run=subprocess.run([str(probe),str(i),'-60',str(rp)],cwd=ROOT/'host',capture_output=True,text=True)
                status=parse_probe(run.stdout)
                record['attempts'].append(dict(replay=str(rp.relative_to(work/'replays')),result=status))
                if status is None or not status['won']: continue
                check=subprocess.run([ref['binary'],'--verify',str(rp)],cwd=work/'LixD',env=env,capture_output=True,text=True)
                if '\n(OK),' not in check.stdout: continue
                events=parse_replay(rp,-60)
                streams[i]=b''.join(struct.pack('<HBB',*e) for e in events)+b'\xff\xff\xff\x00'
                record.update(action='replace',replay=str(rp.relative_to(work/'replays')),offset=-60,
                              events=len(events),replay_sha256=hashlib.sha256(rp.read_bytes()).hexdigest(),
                              reference_result=check.stdout)
                break
        records.append(record)
        print(i,record['action'],flush=True)
    directory=bytearray(count*4); payload=bytearray()
    for i in range(count):
        pos=32+258*i+256
        flags=int.from_bytes(b[pos:pos+2],'little')&0x7fff
        if i in streams:
            st=streams[i]
            if len(st)>808: raise ValueError('proof exceeds existing SPI cache')
            struct.pack_into('<HH',directory,i*4,len(payload),len(st)); payload+=st; flags|=0x8000
        struct.pack_into('<H',b,pos,flags)
    candidate=b[:off]+tail[:16]+directory+payload
    output.write_bytes(candidate)
    report=dict(before_sha256=hashlib.sha256(original).hexdigest(),after_sha256=hashlib.sha256(candidate).hexdigest(),
                proof_count=len(streams),reference=ref,records=records)
    output.with_suffix('.audit.json').write_text(json.dumps(report,indent=2)+'\n')
    print('Candidate proofs:',len(streams))

if __name__=='__main__': main()
