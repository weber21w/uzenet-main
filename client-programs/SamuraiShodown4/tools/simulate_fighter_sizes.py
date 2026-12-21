"""Compare larger ROM-derived fighters at the same 160x192 resolution."""
import json
from PIL import Image,ImageDraw,ImageFont
import simulate_screenshot as sim

base=Image.open(sim.OUT/'stage16-background.png').convert('RGB')
sheet=Image.new('RGB',(1280,1040),(20,25,32))
draw=ImageDraw.Draw(sheet)
try:
    font=ImageFont.truetype('C:/Windows/Fonts/segoeui.ttf',21)
except OSError:
    font=ImageFont.load_default(size=21)
entries=[]
for i,(label,scale,centers) in enumerate((
    ('Current size',1.0,(50.5,110.5)),
    ('25% larger — same positions',1.25,(50.5,110.5)),
    ('50% larger — same positions',1.5,(50.5,110.5)),
    ('50% larger — partial off-screen edges',1.5,(6,154)),
)):
    canvas=base.copy()
    sizes={}
    for name,cx,flip in (('ryu',centers[0],False),('ken',centers[1],True)):
        sizes[name]=sim.add_fighter(canvas,name,cx,169,flip,scale,True)
    stem=('current','larger125','larger150','larger150-edges')[i]
    canvas.save(sim.OUT/f'{stem}-160x192.png')
    display=canvas.resize((640,480),Image.Resampling.NEAREST)
    display.save(sim.OUT/f'{stem}-display.png')
    x=(i%2)*640;y=(i//2)*520
    draw.text((x+14,y+7),label,font=font,fill='white')
    sheet.paste(display,(x,y+40))
    entries.append(dict(label=label,scale=scale,centers=centers,sprite_sizes=sizes))
sheet.save(sim.OUT/'fighter-size-comparison.png')
(sim.OUT/'fighter-size-comparison.json').write_text(json.dumps(dict(
    profiles=entries,
    notes=['Same 160x192 background and nominal 4:3 display in every panel.',
           'Scale applies to both sprite dimensions before nearest-neighbor sampling from source pixels.',
           'Feet share the same baseline; fighter centers are fixed except in the edge example.',
           'Edge placement is illustrative; eye visibility is not enforced across animation poses.',
           'Larger poses require new SRAM and raster budgeting; previous cache sizes do not apply.']),indent=2))
print(sim.OUT/'fighter-size-comparison.png')
