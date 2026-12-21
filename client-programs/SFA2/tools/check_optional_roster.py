"""Validate build-profile navigation and recovered input continuations."""
import hashlib,json,subprocess
from pathlib import Path
R=Path(__file__).resolve().parents[1];O=R/'build/audio-fifo'
outputs=[]
for source,define,suffix in [('test_roster_profiles','0','default'),('test_roster_profiles','1','full'),('test_final_continuations','1','moves'),('test_adon_endings','0','adon-default'),('test_adon_endings','1','adon-full')]:
 exe=R/f'build/optional-roster-{suffix}.exe'
 subprocess.run(['C:/mingw32/bin/gcc.exe','-std=c99','-Wall','-Wextra','-Werror','-O2','-DSFA2_FULL_ROSTER='+define,f'tools/{source}.c','-o',str(exe)],cwd=R,check=True)
 p=subprocess.run([str(exe)],cwd=R,text=True,capture_output=True);print(p.stdout+p.stderr);p.check_returncode();outputs.append(p.stdout.strip())
profile=json.loads((O/'build-profile.json').read_text());assert not profile['full_roster']
meta=json.loads((O/'assets.json').read_text());page=(O/'select-backgrounds.bin').read_bytes()[:25600]
from walk_reference import unpack
from graphics import screen
from frontend_palette import indexer
from selection_assets import EXCLUDED
from PIL import Image
import numpy as np
pixels=unpack(page,400);mapping=json.loads((R/'assets/portraits.json').read_text())
assert mapping['boxes']['Ryu']==[76,104,94,125]
assert mapping['boxes']['Dhalsim']==[76,128,94,149]
assert mapping['boxes']['Zangief']==[163,128,181,149]
source=screen(R/mapping['source']);roster=json.loads((R/'assets/fighters.json').read_text())
indices=indexer(json.loads((O/'frontend-palettes.json').read_text())['select'])
enabled=[i for i in range(len(roster)) if i not in EXCLUDED]
for cell,identity in enumerate(enabled):
 x=124+cell%7*14;y=88+cell//7*13
 assert np.all(pixels[y,x:x+14]==meta['hud_colors']['LIFE'])
 expected=indices(source.crop(mapping['boxes'][roster[identity]['name']]).resize((12,11),Image.Resampling.NEAREST))
 assert np.array_equal(pixels[y+1:y+12,x+1:x+13],expected),(cell,identity)
assert np.all(pixels[88:114,222:236]==meta['hud_colors']['DARK'])
paths=['fifo_display/game.c','fifo_display/roster_config.h','fifo_display/fighter_registry.h','fifo_display/fighter_registry_data.h','tools/test_roster_profiles.c','tools/test_final_continuations.c','tools/test_adon_endings.c','tools/export_next_specials.py','tools/selection_assets.py','assets/portraits.json']
report=dict(passed=True,rom_sha256=hashlib.sha256((O/'SFA2.uze').read_bytes()).hexdigest(),outputs=outputs,default_fighters=14,grid=[2,7],portrait_cells_verified=14,
 sha256={p:hashlib.sha256((R/p).read_bytes()).hexdigest() for p in paths})
(O/'optional-roster-checks.json').write_text(json.dumps(report,indent=2))
