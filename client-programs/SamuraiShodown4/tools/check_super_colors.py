"""Check recovered color provenance and linked normal/dark palette isolation."""
import hashlib,json,numpy as np
from pathlib import Path
R=Path(__file__).resolve().parents[1];O=R/'build/audio-fifo';m=json.loads((O/'assets.json').read_text());p=(O/'WALK.DAT').read_bytes();r=json.loads((R/'build/recovered-combat/super-colors.json').read_text())
assert r['passed'] and len(r['cases'])==12
for name,digest in r['source_sha256'].items():assert hashlib.sha256((R/name).read_bytes()).hexdigest()==digest
# The archive exporter installs Ken's stage as the initial resident backdrop.
# The older super-background.bin is the preliminary export_walk stage.
a=m['super_background_offset'];dark=p[a:a+25600];assert dark==(O/'stage-ken.bin').read_bytes()[25600:]
assert all(c['channel_subtract']==12 and c['caster_palette_unchanged'] for c in r['cases'])
for image in [dict(offset=m['bg_offset'],bytes=25600),dict(offset=m['hud_offset'],bytes=1280)]+m['pose_library']:
 b=np.frombuffer(p[image['offset']:image['offset']+image['bytes']],dtype=np.uint8)
 assert not np.any((b&15)==15) and not np.any((b>>4)==15)
colors=m['hud_colors'];palette=m['palettes']
assert [palette[colors[k]] for k in ('DARK','LIGHT','LIFE','SUPER0','SUPER1')]==[0,255,7,7,7]
assert palette[colors['EMPTY']]==255
report=dict(passed=True,rom_sha256=hashlib.sha256((O/'SFA2.uze').read_bytes()).hexdigest(),original_super_cases=12,source_palettes=len(r['source_sha256']),dark_stage_bytes=25600,normal_images_preserve_reserved_color=True,hud_height=m['hud_top'],exact_hud_dac_colors=True)
(O/'super-color-checks.json').write_text(json.dumps(report,indent=2));print(report)
