"""Append fixed-size matchup records to the streamed fatality archive."""
import json,re,struct
from pathlib import Path
O=Path(__file__).resolve().parents[1]/'build/actors'
stride=68*1024
audio=json.loads((O/'audio.json').read_text())
assert audio['clips'][9]['offset']+2*stride<=audio['clips'][11]['offset'],'victim cache overlaps combat audio'
m=json.loads((O/'throw-victims.json').read_text());art=(O/'THROW_VICTIMS.DAT').read_bytes()
archive=bytearray();sizes=[]
for group in m['pairs']:
 for seq in group:
  ids=sorted(set(seq));remap={v:i for i,v in enumerate(ids)}
  record=bytearray(struct.pack('<104H',*(remap[i] for i in seq)))
  record.extend(bytes(len(ids)*8))
  for ident in ids:
   p=m['poses'][ident]
   assert 2<=38+p['y_offset'] and 38+p['y_offset']+p['height']<=126,'victim bounds exceed row storage'
   size=p['height']*(p['width']+4);offset=len(record)
   struct.pack_into('<IBbBb',record,208+remap[ident]*8,offset,p['width'],p['x_offset'],p['height'],p['y_offset'])
   record.extend(art[p['offset']:p['offset']+size])
  assert len(record)<=stride
  sizes.append(len(record));archive.extend(record);archive.extend(bytes(stride-len(record)))
# Preserve the exporter-defined original archive length on repeated runs.
stamp=O/'throw-victim-pack.json'
base=json.loads((O/'fatalities.json').read_text())['bytes']
assert len((O/'FATAL.DAT').read_bytes())>=base
data=(O/'FATAL.DAT').read_bytes()[:base]+archive
(O/'FATAL.DAT').write_bytes(data)
h=O/'fatality_assets.h';h.write_text(re.sub(r'#define MK_FATALITY_BYTES \d+UL',f'#define MK_FATALITY_BYTES {len(data)}UL',h.read_text()))
(O/'throw_victim_assets.h').write_text(f'#define MK_THROW_VICTIM_DISK {base}UL\n#define MK_THROW_VICTIM_SLOT MK_BOSS_BASE\n#define MK_THROW_VICTIM_RECORD_BYTES {stride}UL\n#define MK_THROW_VICTIM_CACHE_BYTES {2*stride}UL\n')
stamp.write_text(json.dumps(dict(fatality_base_bytes=base,archive_bytes=len(archive),record_bytes=sizes,cache_bytes=2*stride,record_stride=stride),indent=2))
print('victim cache',max(sizes),'per side; archive',len(archive))
