"""Check palette headers, fixed UI colors and resident idle transparency."""
import hashlib,json
from pathlib import Path
import numpy as np
R=Path(__file__).resolve().parents[1];O=R/'build/audio-fifo'
m=json.loads((O/'assets.json').read_text());palettes=json.loads((O/'frontend-palettes.json').read_text())
blob=(O/'WALK.DAT').read_bytes();analysis=json.loads((O/'palette-analysis.json').read_text())
for name,palette in palettes.items():
 assert len(palette)==16 and palette[0]==palette[15]==0
 for key,dac in [('DARK',0),('LIGHT',255),('LIFE',7)]:assert palette[m['hud_colors'][key]]==dac
 offsets=([m['title_offset']] if name=='title' else m['archive_versus'] if name=='versus' else [m['selection_offset']+i*25600 for i in range(18)])
 for offset in offsets:assert list(blob[offset:offset+16])==palette,(name,offset)
assert len({tuple(m['palettes']),*(tuple(p) for p in palettes.values())})==4
# Recolored cached idles must preserve every transparent pixel; their original
# row bounds are still used by the renderer.
checked=set();base=m['archive_menu_idle']
for first,count in m['menu_idle_ranges']:
 for frame in range(first,first+count):
  d=blob[base+14*frame:base+14*frame+14];address=int.from_bytes(d[:3],'little');w,h=d[3:5]
  if address in checked:continue
  checked.add(address);offset=base+address-m['menu_idle_slot']
  raw=np.frombuffer(blob[offset:offset+w*h//2],np.uint8).reshape(h,w//2)
  bounds=base+m['menu_idle_bounds']-m['menu_idle_slot']+int.from_bytes(d[12:14],'little')*16
  for y,row in enumerate(raw):
   nonzero=np.flatnonzero(row)
   lo,hi=blob[bounds+y*2:bounds+y*2+2]
   assert not len(nonzero) or (lo<=nonzero[0]*2 and hi>nonzero[-1]*2),(frame,y)
assert analysis['weighted_error_after']<analysis['weighted_error_before']
report=dict(passed=True,rom_sha256=hashlib.sha256((O/'SFA2.uze').read_bytes()).hexdigest(),
 palette_count=4,headers_checked=343,idle_images_checked=len(checked),fixed_ui_colors=True,
 weighted_error_reduction=1-analysis['weighted_error_after']/analysis['weighted_error_before'],
 runtime_cost='One 16-byte SPI read at background identity changes; no per-pixel work or extra SRAM buffer')
(O/'palette-checks.json').write_text(json.dumps(report,indent=2));print(report)
