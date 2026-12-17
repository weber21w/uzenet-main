#!/usr/bin/env python3
"""Lossless clock-table narrowing. Generators may call pack_one after fitting."""
import json,re
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
def packed(value):
 value=int(value);assert -(1<<23)<=value<(1<<23),('signed24 overflow',value)
 raw=value.to_bytes(3,'little',signed=True);assert int.from_bytes(raw,'little',signed=True)==value
 return '{{'+','.join(map(str,raw))+'}}'
def pack_one(path):
 text=path.read_text()
 if 'OregonRaftS24'in text:return
 if path.name=='progress_coefficients.inc':
  pattern=r'static const int32_t raft_progress_text\[\] PROGMEM=\{([^}]+)\};';m=re.search(pattern,text);assert m
  values=list(map(int,m[1].split(',')));replacement='static const OregonRaftS24 raft_progress_text[] PROGMEM={'+','.join(packed(v)for v in values)+'};';text=text[:m.start()]+replacement+text[m.end():]
 else:
  assert path.name in ('work_coefficients.inc','resume_coefficients.inc')
  text=text.replace('int32_t weight;','OregonRaftS24 weight;');text=re.sub(r'\{(-?\d+),(\d+)\}',lambda m:'{'+packed(m[1])+','+m[2]+'}',text)
 path.write_text(text)
def main():
 for name in ('progress','work','resume'):pack_one(ROOT/f'data/generated/raft/{name}_coefficients.inc')
 print('PASS: signed24 clock packing; every coefficient round-trips exactly')
if __name__=='__main__':main()
