"""Reconstruct the ROM's scrolling tower from overlapping native captures."""
from pathlib import Path
from PIL import Image, ImageDraw
import numpy as np
from megadrive_graphics import VDP

def stone_background(vdp):
    """Native plane B contains the complete stone tower and portrait panels.

    The captured ladder uses whole-screen scroll and no shadow/highlight.
    Plane A supplies the labels; sprites supply the moving player marker.
    """
    assert vdp.r[11]&7==0 and not vdp.r[12]&8
    hscroll=int(vdp.words[((vdp.r[13]&63)*1024+2)//2])&1023
    plane,_=vdp.plane(1)
    xx=(np.arange(320)-hscroll)%plane.shape[1]
    yy=(np.arange(224)+vdp.vs[1])%plane.shape[0]
    pixels=plane[yy[:,None],xx[None,:]].copy()
    pixels[pixels%16==0]=vdp.r[7]&63
    return Image.fromarray(vdp.colors[pixels])


def build(root, names):
    tower=Image.new('RGB',(320,720));sources=[]
    for path in sorted((root/'build/battle-plan').glob('*.vdp')):
        if int(path.stem)<1560:continue
        vdp=VDP(path);scroll=int(vdp.vs[1]);background=stone_background(vdp)
        # These joins have no text or sprites in the reference capture.
        native=Image.open(path.with_suffix('.png')).convert('RGB')
        for box in [(24,0,40,224),(296,0,312,224)]:
            assert background.crop(box).tobytes()==native.crop(box).tobytes()
        tower.paste(background,(0,scroll))
        import hashlib
        sources.append(dict(frame=int(path.stem),scroll=scroll,
            sha256=hashlib.sha256(path.read_bytes()).hexdigest()))
    import hashlib,json
    provenance=dict(extraction='native plane B without lettering or marker sprites',
        sources=sources,pixel_sha256=hashlib.sha256(tower.tobytes()).hexdigest())
    (root/'build/actors/ladder-background-source.json').write_text(json.dumps(provenance,indent=2))
    tower.save(root/'build/actors/ladder-native-stone.png')
    # Native normal-match panel rows, in the port's fighter order.
    # Explicit source positions from the stitched native tower.
    ys=[424,376,568,616,472,520,664]
    portraits=[tower.crop((96,y+2,128,y+34)) for y in ys]
    portraits.extend([tower.crop((96,136,144,184)).resize((32,32),Image.Resampling.NEAREST),tower.crop((96,72,144,120)).resize((32,32),Image.Resampling.NEAREST),portraits[6].copy()])
    plans=[];orders=[];markers=[]
    # Native ladder order: Scorpion, Sonya, Sub-Zero, Liu, Raiden, Cage.
    base=[6,3,2,5,4,0,1]
    for player in range(len(names)):
        im=tower.copy();order=[f for f in base if f!=player][:6];orders.append(order)
        im.paste(portraits[player],(96,378))
        for rank,f in enumerate(order):
            y=664-rank*48
            im.paste(portraits[f],(96,y+2))
        marker=Image.new('RGB',(20,20),(0,0,0));ImageDraw.Draw(marker).rectangle((0,0,19,19),outline=(255,0,0))
        marker.paste(portraits[player].resize((16,18),Image.Resampling.NEAREST),(2,1));markers.append(marker)
        from ladder_text import redraw
        scaled=im.resize((160,412),Image.Resampling.NEAREST)
        scaled.save(root/f'build/actors/ladder-stone-{player}.png')
        plans.append(redraw(scaled,order,names))
    return plans,orders,markers
