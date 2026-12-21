"""Ensure the UI refresh changes only the title page and adds its resident bank."""
import hashlib,json
from pathlib import Path
import numpy as np
from walk_reference import unpack
R=Path(__file__).resolve().parents[1];O=R/'build/audio-fifo'
m=json.loads((O/'assets.json').read_text());pack=(O/'WALK.DAT').read_bytes()
previous=(R/'build/releases/SFA2-e20508249487.uze')
if not previous.exists():previous=R/'default/SFA2.uze'
old=previous.read_bytes()[61952:]
title=m['title_offset'];end=m['ui_disk_offset']
assert len(old)==end and pack[:title]==old[:title] and pack[title+25600:end]==old[title+25600:]
assert len(pack)==end+18*1152
assert pack[end:end+4*1152]==old[2363301:2363301+4*1152]
assert m['ui_slot']>=m['menu_idle_slot']+m['menu_idle_bytes'] if 'menu_idle_slot' in m else m['ui_slot']==0x3b0000
assert m['ui_slot']+m['ui_bytes']<0x3c0000
for i in range(18):
 a=unpack(pack[end+i*1152:end+(i+1)*1152],96);assert np.any(a)
 assert set(np.unique(a))<={0,1,2,14}
 if i<5:assert set(np.unique(a))=={0,2}
report=dict(passed=True,archive_sha256=hashlib.sha256(pack).hexdigest(),panels=18,appended_bytes=20736,title_bytes_changed=25600,all_other_archive_bytes_identical=True,ready_fight_unchanged=True,ko_source=m['ko_source'],ui_spi_slot=m['ui_slot'])
(O/'menu-assets-checks.json').write_text(json.dumps(report,indent=2));print(report)
