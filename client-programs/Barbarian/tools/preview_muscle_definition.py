"""Trace the preferred shading study as connected native-pixel creases.

Preview only. Preserve all silhouettes, colors, faces, equipment and dimensions;
the generated study contributes proposed creases only inside original skin.
"""
from pathlib import Path
import json
from PIL import Image,ImageDraw,ImageFont
R=Path(__file__).resolve().parents[1];O=R/'build/muscle-definition'
names=['stand','walk1','walk2','front2'];skin=(255,182,145,255);shade=(109,109,145,255)
arms=[(8,35),(8,36),(9,37),(20,38),(20,39)]
paths={
 'stand':arms+[(11,55),(10,56),(10,57),(18,55),(18,56),(19,57),(9,61),(10,61),(21,62),(22,62)],
 'walk1':arms+[(12,55),(12,56),(11,57),(18,55),(19,56),(19,57),(11,60),(12,60),(20,61),(21,61)],
 'walk2':arms+[(12,54),(12,55),(13,56),(17,55),(17,56),(13,60),(14,60)],
 'front2':[(16,32),(17,32),(18,33),(12,53),(12,54),(11,55),(18,53),(18,54),(19,55),(10,59),(11,60),(22,60),(23,60)]
}
out=O/'candidates-connected';out.mkdir(exist_ok=True);changes={}
for i,name in enumerate(names):
    original=Image.open(R/f'resources/gfx/{name}.png').convert('RGBA');candidate=original.copy()
    picked=paths[name]
    for x,y in picked:
        assert original.getpixel((x,y))==skin,(name,x,y)
        candidate.putpixel((x,y),shade)
    for y in range(original.height):
        for x in range(original.width):
            a=original.getpixel((x,y));b=candidate.getpixel((x,y))
            if a!=b:assert a==skin and b==shade and 32<=y<67
    assert set(candidate.getdata())<=set(original.getdata())
    candidate.save(out/(name+'.png'));changes[name]=picked
font=ImageFont.truetype('C:/Windows/Fonts/segoeui.ttf',20)
small=ImageFont.truetype('C:/Windows/Fonts/segoeui.ttf',15)
board=Image.new('RGB',(780,820),'#202632');d=ImageDraw.Draw(board)
for row,label in enumerate(['Current','Connected muscle creases — following the pink-background study']):
    top=row*400;d.text((20,top+12),label,font=font,fill='white')
    for i,name in enumerate(names):
        d.text((i*190+24,top+46),name,font=small,fill='#c9d1df')
        p=(R/f'resources/gfx/{name}.png') if not row else out/(name+'.png')
        sprite=Image.open(p).convert('RGBA')
        display={skin:(255,182,170,255),shade:(73,73,85,255)}
        sprite.putdata([display.get(c,c) for c in sprite.getdata()])
        sprite=sprite.resize((sprite.width*4,sprite.height*4),Image.Resampling.NEAREST)
        board.paste(sprite,(i*190+25,top+72),sprite)
d.text((20,800),'Preview only. A full animation pass would apply the same treatment pose by pose.',font=small,fill='#c9d1df')
board.save(O/'comparison-pink.png');(O/'changes-connected.json').write_text(json.dumps(changes,indent=2)+'\n')
print({name:len(points) for name,points in changes.items()})
