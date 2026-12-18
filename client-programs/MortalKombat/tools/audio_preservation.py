"""Compare encoded clips independently of their SPI/disk relocation."""
import json
from pathlib import Path

def compare(before,after):
 before=Path(before);after=Path(after)
 old=json.loads((before/'audio.json').read_text());new=json.loads((after/'audio.json').read_text())
 return compare_banks(old,(before/'AUDIO.DAT').read_bytes(),new,(after/'AUDIO.DAT').read_bytes())

def compare_banks(old,a,new,b):
 assert len(old['clips']) in (64,65) and len(new['clips'])==69
 assert new['clips'][64]['native_id']==71 and new['clips'][64]['name']=='sweep-raiden-recovery'
 assert [c['native_id'] for c in new['clips'][65:]]==[81,84,85,82]
 for p,q in zip(old['clips'],new['clips']):
  if p['name']=='rush-sub-zero':assert q['trim_end_seconds']==1.35;continue # Only its fading tail was cut.
  assert all(p.get(k)==q.get(k) for k in ('name','source','source_sha256','bytes','pcm_sha256','decoded_sha256','codec','kind','trim_start_seconds','trim_end_seconds','native_id','source_kind')),('Audio metadata changed',p['name'])
  assert a[p['disk_offset']:p['disk_offset']+p['bytes']]==b[q['disk_offset']:q['disk_offset']+q['bytes']],('Encoded audio changed',p['name'])
 return len(old['clips'])
