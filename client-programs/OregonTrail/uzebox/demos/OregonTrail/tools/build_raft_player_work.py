#!/usr/bin/env python3
"""Exact generic FOR/player setup costs by dictionary slot and array bytes."""
import csv,gzip,hashlib,json
from zipfile import ZipFile
from raft_loss_oracle import loss_clock,ROOT
from build_raft_resume_vectors import tables
from applesoft_float import encode

def main():
 folder=ROOT/'tests/build/tas-replay/raft-resume74';rows=list(csv.DictReader((folder/'raft.tsv').open(),delimiter='\t'));row=next(r for r in rows if r['tick']=='16' and r['line']=='1170')
 with ZipFile(folder/'snapshots.zip') as z,loss_clock() as oracle:
  raw=z.read('raft/0016_1170.bin');card=z.read('raft_lc/0016_1170.bin');base,_=oracle(raw,card,row,32,stop_roll=True);begin=int.from_bytes(base[0x69:0x6b],'little');arr=int.from_bytes(base[0x6b:0x6d],'little');end=int.from_bytes(base[0x6d:0x6f],'little');arrays={};p=arr
  while p<end:
   a,b=base[p:p+2];name=chr(a&127)+(chr(b&127) if b&127 else '')+('$' if b&128 else '');n=int.from_bytes(base[p+2:p+4],'little');arrays[name]=base[p:p+n];p+=n
  data={};entries=[];body=None
  for slot in range(59,69):
   data[slot]=[]
   for mode in range(5):
    fresh=mode<4;flags=mode if fresh else 3;raw=bytearray(base);scalars=base[begin:begin+55*7]
    for i in range(55,slot):scalars+=bytes((ord('J'),ord('0123456789ABCD'[i-55])))+encode(0)
    if not fresh:scalars+=b'S1'+encode(4)
    ab=b''.join(v for k,v in arrays.items() if k not in ('H1','T$') or (k=='T$' and flags&1) or (k=='H1' and flags&2));raw[begin:begin+len(scalars)+len(ab)]=scalars+ab;raw[0x6b:0x6d]=(begin+len(scalars)).to_bytes(2,'little');raw[0x6d:0x6f]=(begin+len(scalars)+len(ab)).to_bytes(2,'little');r={'pc':0xd805,'sp':241,'a':0,'x':0,'y':0}
    # Start at the real740 token, before its IF/first FOR dispatch.
    after,ph=oracle(raw,card,r);notes=oracle.notes;assert len(notes)==84
    lead=notes[0]['start'];rel=[dict(pitch=n['pitch'],duration=n['duration'],start=n['start']-lead,end=n['end']-lead) for n in notes];total=ph[1]-lead
    if body is None:body=dict(notes=rel,cpu_cycles=total)
    assert body==dict(notes=rel,cpu_cycles=total),(slot,mode)
    data[slot].append(lead);entries.append(dict(slot=slot,new=fresh,array_bytes=len(ab),lead_cycles=lead))
  report=dict(status='EXACT_SOURCE_COMPONENT',source=oracle.provenance,lead_by_slot=data,body=body,cases=entries,scope='Unmodified source740 setup with independently rebuilt legal scalar/array tables. Keys are variable ordinal and array sizes, not movie tick, input seed or replay period. Audio waveform/analogue duty remain separate.')
 path=ROOT/'tests/fixtures/raft_player_work.json';path.write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items() if k not in ('body','cases')},indent=2))
if __name__=='__main__':main()
