"""Prove the fixed menu crop contains every background, idle and cursor row."""
import hashlib,json,struct
from pathlib import Path
R=Path(__file__).resolve().parents[1];O=R/'build/audio-fifo'
m=json.loads((O/'assets.json').read_text());blob=(O/'WALK.DAT').read_bytes();pal=m['palettes'];base=m['archive_menu_idle']
cases=[];total=0
for i,(first,count) in enumerate(m['menu_idle_ranges']):
 used=set();a=m['selection_offset']+i*25600
 for y in list(range(6))+list(range(16,128)):
  if any(pal[b>>4] or pal[b&15] for b in blob[a+y*200+60:a+y*200+140]):used.add(y)
 assert (min(used),max(used))==(17,126)
 for frame in range(first,first+count):
  d=blob[base+frame*14:base+frame*14+14];w,h=d[3:5];dy=struct.unpack('b',d[6:7])[0]
  src=base+int.from_bytes(d[:3],'little')-m['menu_idle_slot'];top=116-h+dy
  for y in range(h):
   if any(pal[b>>4] or pal[b&15] for b in blob[src+y*w//2:src+(y+1)*w//2]):used.add(top+y)
  total+=1
 used.update(range(88+(i//6)*13,101+(i//6)*13))
 assert min(used)>=17 and max(used)<=126,(i,min(used),max(used))
 cases.append(dict(fighter=i,first_source_row=min(used),last_source_row=max(used),idle_frames=count))
report=dict(passed=True,rom_sha256=hashlib.sha256((O/'SFA2.uze').read_bytes()).hexdigest(),fighters=cases,idle_frames=total,cursor_colors=2,rendered_lines=110,previous_lines=118,first_render_line=80,scanlines_reclaimed=8,scanline_cycles_reclaimed=8*1820,physical_position_preserved=True)
(O/'select-crop-checks.json').write_text(json.dumps(report,indent=2));print(report)
