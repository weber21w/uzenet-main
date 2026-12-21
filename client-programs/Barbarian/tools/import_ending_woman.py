"""Import the generated reference through the game's fixed sprite palette."""
from pathlib import Path
from PIL import Image
import hashlib,json,shutil
R=Path(__file__).resolve().parents[1];out=R/'build/ending-woman-red';out.mkdir(exist_ok=True)
source=R/'reference/generated/marianna-red-reference.png'
image=Image.open(source).convert('RGBA')
alpha=image.getchannel('A').point(lambda v:255 if v>=128 else 0)
box=alpha.getbbox();assert box
# Existing ending feet stay on canvas row 79. Preserve the local centre at 33
# so the wide-sprite reflection keeps her established world-space placement.
figure=image.crop(box).resize((21,56),Image.Resampling.NEAREST)
palette=((0,0,0),(255,182,145),(255,0,0));transparent=(255,0,218,255)
pixels=[]
for r,g,b,a in figure.getdata():
 if a<128:pixels.append(transparent)
 else:pixels.append(min(palette,key=lambda c:(r-c[0])**2+(g-c[1])**2+(b-c[2])**2)+(255,))
figure.putdata(pixels)
canvas=Image.new('RGBA',(48,80),transparent);canvas.paste(figure,(23,24))
for name in ('marianna1','marianna2'):
 p=R/'resources/gfx'/(name+'.png')
 if not (out/(name+'-before.png')).exists():shutil.copyfile(p,out/(name+'-before.png'))
 canvas.save(p)
(out/'import.json').write_text(json.dumps(dict(source=source.relative_to(R).as_posix(),
 source_sha256=hashlib.sha256(source.read_bytes()).hexdigest(),source_crop=list(box),
 logical_size=[21,56],canvas=[48,80],placement=[23,24],foot_row=79,
 colors=[list(p) for p in palette],outfit='shared blood red, palette slot 3',
 prompt='Adult rescued woman based on the rightmost figure in the supplied screenshot; fuller proportions, hand behind head, black hair/outline, peach skin, red two-piece outfit, transparent pixel art.'),indent=2)+'\n')
print('Imported both ending poses: 21x56 figure, black/skin/red only')
