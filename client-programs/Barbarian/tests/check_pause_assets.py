"""Check the menu insertion preserves every existing packed gameplay asset."""
from pathlib import Path
import hashlib,json
R=Path(__file__).resolve().parents[1]
old=(R/'build/pause-before/BARBARIA.uze').read_bytes()[61952:]
rom=(R/'default/BARBARIN.UZE').read_bytes();new=rom[61952:]
timeline=json.loads((R/'data/spi-timelines.json').read_text())
graphics=(R/'data/BARB-GFX.DAT').read_bytes()
menu=(R/'data/menu.raw').read_bytes()
at=len(graphics)+timeline['pose_bytes']+timeline['total_bytes']
assert new[:at]==old[:at],'Existing graphics, poses or runtime changed'
assert new[at:at+len(menu)]==menu
assert new[at+len(menu):]==old[at:],'Existing sounds/music changed'
layout=json.loads((R/'data/platform-layout.json').read_text())
regions=layout['regions']
for a,b in zip(regions,regions[1:]):assert a['address']+a['bytes']<=b['address']
assert regions[-1]['address']+regions[-1]['bytes']==131072
report=dict(passed=True,rom_sha256=hashlib.sha256(rom).hexdigest(),menu_bytes=len(menu),
    all_existing_assets_unchanged=True,regions_do_not_overlap=True,spi_reserved=layout['reserved'],
    spi_free=layout['free'])
(R/'build/pause-assets-check.json').write_text(json.dumps(report,indent=2)+'\n',encoding='utf-8',newline='\n')
print(json.dumps(report,indent=2))
