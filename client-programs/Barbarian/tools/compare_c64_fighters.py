"""Faithful pixel comparison: packed runtime sprite versus C64 screenshot crop."""
from pathlib import Path
import re,json
from PIL import Image,ImageDraw,ImageFont
R=Path(__file__).resolve().parents[1];O=R/'build/c64-fighter-comparison';O.mkdir(exist_ok=True)
text=(R/'data/sprite-spanfmt.inc').read_text()
offset=int(re.search(r'#define BARB_SPR_STAND_OFFSET\s+(\d+)',text)[1])
pal=list(map(int,re.search(r'\{\s*(\d+)u,\s*(\d+)u,\s*(\d+)u\s*\}, /\* stand \*/',text).groups()))
palette_text=(R/'data/bg-defs.inc').read_text().split('bg_palettes',1)[1]
dac=[int(v,16) for v in re.findall(r'0x([0-9a-fA-F]{2})',palette_text)][:16]
def rgb(v):return (round((v&7)*255/7),round(((v>>3)&7)*255/7),round((v>>6)*255/3))
png=Image.open(R/'resources/gfx/stand.png');w,h=png.size
ours=Image.new('RGBA',(w,h));raw=(R/'data/BARB-SPR.DAT').read_bytes();a=offset
for y in range(h):
    x0,x1=raw[a:a+2];a+=2
    if x0==255:continue
    for x in range(x0,x1):
        code=(raw[a+(x-x0)//4]>>(6-2*((x-x0)%4)))&3
        if code:ours.putpixel((x,y),(*rgb(dac[pal[code-1]]),255))
    a+=(x1-x0+3)//4
ours.save(O/'uzebox-stand-runtime.png')
c64=Image.open(O/'c64-19.png').convert('RGB').crop((144,50,464,250))
c64_crop=c64.crop((46,104,112,180));c64_crop.save(O/'c64-standing-native.png')
ours_bg=Image.open(R/'resources/gfx/bg-forest.png').convert('RGB').crop((20,38,86,114))
ours_bg.paste(ours,(15,-10),ours);ours_bg.save(O/'uzebox-standing-native.png')
font_path='C:/Windows/Fonts/segoeui.ttf'
title=ImageFont.truetype(font_path,26);label=ImageFont.truetype(font_path,21);small=ImageFont.truetype(font_path,15)
for matched in (False,True):
    board=Image.new('RGB',(760,490),'#171c26');d=ImageDraw.Draw(board)
    d.text((26,14),'Barbarian fighters: Uzebox vs C64',font=title,fill='#f1f3f7')
    d.text((26,52),'Matched fighter height (C64 enlarged about 3%)' if matched else 'Same pixel zoom: 4x, with no smoothing',font=small,fill='#b9c2d3')
    for x,im,name,detail in [(64,ours_bg,'Our Uzebox version','Current packed runtime sprite'),
                            (430,c64_crop,'Original C64','Captured from your disk image')]:
        d.text((x,82),name,font=label,fill='white')
        if matched and x==430:
            im=im.resize((round(im.width*62/60),round(im.height*62/60)),Image.Resampling.NEAREST)
        shown=im.resize((im.width*4,im.height*4),Image.Resampling.NEAREST)
        y=431-shown.height;board.paste(shown,(x,y))
        d.text((x,439),detail,font=small,fill='#b9c2d3')
    d.text((26,468),'Different idle poses. Original background pixels are retained; no AI redraw or retouching.',font=small,fill='#b9c2d3')
    board.save(O/('comparison-height-matched.png' if matched else 'comparison-native.png'))
(O/'comparison.json').write_text(json.dumps(dict(our_source='data/BARB-SPR.DAT',our_pose='stand',
    c64_source='build/c64-fighter-comparison/c64-19.png',c64_active_crop=[144,50,464,250],
    c64_fighter_crop=[46,104,112,180],native_zoom=4,interpolation='nearest',
    matched_height_scale=62/60,game_assets_modified=False),indent=2)+'\n')
print(O/'comparison-native.png')
