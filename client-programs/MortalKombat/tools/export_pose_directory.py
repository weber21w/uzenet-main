"""Keep pose descriptors in SPI RAM to free AVR flash for gameplay."""
import json,re,struct
from pathlib import Path
O=Path(__file__).resolve().parents[1]/'build/actors'
m=json.loads((O/'assets.json').read_text());base=m.get('pose_directory_base',m['asset_bytes'])
b=bytearray((O/'MK.DAT').read_bytes()[:base])
for p in m['combat_poses']:b.extend(struct.pack('<IBbBb',p['offset'],p['width'],p['x_offset'],p.get('height',84),p.get('y_offset',0)))
(O/'MK.DAT').write_bytes(b)
p=O/'combat_assets.h';s=p.read_text();s=re.sub(r'static const MkCombatPose mk_combat_poses\[\] PROGMEM=\{.*?\};',f'#define MK_POSE_DIRECTORY {base}UL',s);s=re.sub(r'#define MK_POSE_DIRECTORY \d+UL',f'#define MK_POSE_DIRECTORY {base}UL',s);p.write_text(s)
p=O/'assets.h';p.write_text(re.sub(r'#define MK_ASSET_BYTES \d+UL',f'#define MK_ASSET_BYTES {len(b)}UL',p.read_text()))
m.update(pose_directory_base=base,asset_bytes=len(b));(O/'assets.json').write_text(json.dumps(m,indent=2))
print({'bytes':len(b),'flash_reclaimed':len(m['combat_poses'])*8})

first=[];ending_start=len(m['poses'])+m['ending_base_pose_count']
for seq in m['ending_sequences']:
 bad=[i for i,(pose,ticks) in enumerate(seq[0]) if pose<ending_start or m['combat_poses'][pose-len(m['poses'])].get('height',84)>=70]
 first.append(max(bad)+1)
(O/'fall_assets.h').write_text('static const u8 mk_fall_first[7] PROGMEM={'+','.join(map(str,first))+'};\n')
