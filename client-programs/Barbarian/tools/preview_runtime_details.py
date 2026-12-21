"""Compare actual packed fighters before/after the muscle and chest-blade fix."""
from pathlib import Path
from PIL import Image,ImageDraw,ImageFont
import re,json,zipfile
R=Path(__file__).resolve().parents[1];O=R/'build/fighter-details'
root='uzebox-master/demos/Barbarian/'
with zipfile.ZipFile(R/'build/publication-20261027-build15/barbarian-source-build15.zip') as z:
    old={n:z.read(root+'data/'+n) for n in ['sprite-spanfmt.inc','BARB-SPR.DAT','steel-masks.json']}
new={n:(R/'data'/n).read_bytes() for n in old}
palette=[int(x,16) for x in re.findall(r'0x([0-9a-fA-F]{2})',
         (R/'data/bg-defs.inc').read_text().split('bg_palettes',1)[1])][16:32]
enemy=json.loads((R/'data/enemy-palettes.json').read_text())[4]['dac']
palette[6],palette[9]=enemy
def draw(assets,name,player):
    header=assets['sprite-spanfmt.inc'].decode();blob=assets['BARB-SPR.DAT']
    frame_name=name.replace('-','_').upper()
    pos=int(re.search(r'#define BARB_SPR_'+frame_name+r'_OFFSET\s+(\d+)',header)[1])
    colors=list(map(int,re.search(r'\{\s*(\d+)u,\s*(\d+)u,\s*(\d+)u\s*\}, /\* '+name+r' \*/',header).groups()))
    w,h=Image.open(R/f'resources/gfx/{name}.png').size
    image=Image.new('RGB',(w,h),(255,0,218))
    def pixel(x,y,color):
        value=palette[color]
        image.putpixel((x,y),((value&7)*255//7,((value>>3)&7)*255//7,(value>>6)*85))
    for y in range(h):
        lo,hi=blob[pos:pos+2];pos+=2
        if lo==255:continue
        for x in range(lo,hi):
            code=(blob[pos+(x-lo)//4]>>(6-2*((x-lo)%4)))&3
            if not code:continue
            color=colors[code-1]
            if player and color==1:color=6
            if player and color==2:color=9
            pixel(x,y,color)
        pos+=(hi-lo+3)//4
    for x,y in json.loads(assets['steel-masks.json'])[name]:pixel(x,y,7)
    return image
font=ImageFont.truetype('C:/Windows/Fonts/segoeui.ttf',21)
small=ImageFont.truetype('C:/Windows/Fonts/segoeui.ttf',15)
board=Image.new('RGB',(820,790),'#202632');d=ImageDraw.Draw(board)
for row,(assets,title) in enumerate([(old,'Published build 15'),(new,'Updated local sprites: muscle creases + complete chest blade')]):
    top=row*385;d.text((16,top+9),title,fill='white',font=font)
    for i,(name,player,label) in enumerate([('stand',0,'Player: standing'),('stand',1,'Opponent: standing'),('walk1',0,'Walking'),('front2',0,'Sword raised')]):
        x=i*205+20;d.text((x,top+43),label,fill='#c9d1df',font=small)
        image=draw(assets,name,player)
        board.paste(image.resize((image.width*4,image.height*4),Image.Resampling.NEAREST),(x,top+65))
d.text((16,770),'Decoded from the packed sprite banks; 4x nearest-neighbor. Game palette, no AI redraw.',fill='#c9d1df',font=small)
board.save(O/'runtime-comparison.png')
print(O/'runtime-comparison.png')
