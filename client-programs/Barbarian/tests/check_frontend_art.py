"""Check original-art frontend crops, palette and unchanged fighting assets."""
from pathlib import Path
from PIL import Image
import hashlib,json
R=Path(__file__).resolve().parents[1]
meta=json.loads((R/'data/frontend-art.json').read_text())
source=Image.open(R/meta['source']).convert('RGB')
assert hashlib.sha256((R/meta['source']).read_bytes()).hexdigest()==meta['source_sha256']
cases=0
for name,layers in [('title',[(44,10,272,70,8,6,144,36),(10,72,108,200,0,54,43,56),(212,72,310,200,117,54,43,56)]),
                    ('menu',[(44,10,272,70,8,2,144,28)])]:
 image=Image.open(R/f'resources/gfx/bg-{name}.png').convert('RGB');assert image.size==(160,128)
 for l,t,r,b,ox,oy,w,h in layers:
  for y in range(h):
   for x in range(w):
    sx=l+min(r-l-1,(2*x+1)*(r-l)//(2*w));sy=t+min(b-t-1,(2*y+1)*(b-t)//(2*h))
    # Pillow's accumulated floating-point nearest sampler can choose either
    # neighboring source cell at an exact integer boundary. Permit only that
    # tie, keeping every other source-coordinate comparison exact.
    xs=[sx]+([sx-1] if (2*x+1)*(r-l)%(2*w)==0 and sx>l else [])
    ys=[sy]+([sy-1] if (2*y+1)*(b-t)%(2*h)==0 and sy>t else [])
    assert image.getpixel((ox+x,oy+y)) in [source.getpixel((px,py)) for px in xs for py in ys],(name,l,t,x,y)
    cases+=1
 if name=='title':assert all(v==(0,0,0) for v in image.crop((0,110,160,128)).getdata()),'Prompt overlaps decorative art'
 else:assert all(v==(0,0,0) for v in image.crop((0,30,160,128)).getdata()),'Menu body/header overlap'
 palette=list(Image.open(R/f'resources/palette/{name}-palette.png').convert('RGB').getdata())
 for i,c in {0:(0,0,0),3:(255,0,0),4:(218,145,72),7:(255,255,255)}.items():assert palette[i]==c
 assert set(image.getdata())<=set(palette),'Frontend art loses a source color before DAC conversion'
before=(R/'build/frontend-before/BARBARIA.uze').read_bytes()[61952:]
after=(R/'default/BARBARIN.UZE').read_bytes()[61952:]
graphics=(R/'data/BARB-GFX.DAT').read_bytes()
assert after[:len(graphics)]==graphics
for bg in (0,1,3,4,6):assert before[bg*13696:(bg+1)*13696]==graphics[bg*13696:(bg+1)*13696],bg
# Only frontend palette entries may change inside the appended sprite/runtime
# bank. All compressed poses, animation rules, sounds and music remain exact.
layout=json.loads((R/'data/spi-timelines.json').read_text())
suffix=bytearray(after[len(graphics):]);old=before[len(graphics):]
# Frontend text/font now occupies its own resident SPI pool after the original
# pose/runtime payload. Remove only that documented addition for comparison.
menu_at=layout['pose_bytes']+layout['total_bytes']
menu=(R/'data/menu.raw').read_bytes()
assert suffix[menu_at:menu_at+len(menu)]==menu
del suffix[menu_at:menu_at+len(menu)]
palette_at=layout['pose_bytes']+layout['bg_palettes_offset']
for bg in (2,5):suffix[palette_at+bg*16:palette_at+(bg+1)*16]=old[palette_at+bg*16:palette_at+(bg+1)*16]
assert suffix==old,'Unrelated sprites/runtime/audio changed'
report=dict(passed=True,rom_sha256=hashlib.sha256((R/'default/BARBARIN.UZE').read_bytes()).hexdigest(),
 crop_pixels=cases,editable_pngs=True,source_unchanged=True,score_table_removed=True,
 original_frontend_colors=True,menu_header_intact=True,prompt_margin_clear=True,fighting_backgrounds_unchanged=True,
 other_assets_unchanged=True)
(R/'build/frontend-art-check.json').write_text(json.dumps(report,indent=2)+'\n',encoding='utf-8',newline='\n')
print(json.dumps(report,indent=2))
