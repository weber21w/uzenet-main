"""Small source-art adaptations, applied before the existing camera transform."""
from PIL import Image,ImageDraw
import hashlib

EDGE_BOXES=((40,72,56,188),(264,72,280,188),
            (40,188,64,200),(256,188,280,200))
WOMAN_BOX=(184,110,234,148)
WOMAN_CROP=(113,29,147,63)
# Row bounds isolate the user's seated figure from the old brickwork/steps.
# Inside the bounds only her skin, skin shadow, purple cloth and black outline
# are retained; every colored pixel is copied from the custom source.
WOMAN_ROWS=[(3,11)]*11+[(1,12),(1,12),(0,13),(0,13),(0,14),(0,14),
    (0,14),(0,14),(0,14),(0,17),(0,17),(0,18),(0,19),(0,18),(1,20),
    (9,22),(18,23),(20,25),(24,27),(26,29),(27,32)]

def seated_woman(original):
    path=original.parent/'custom-assets/80-bg-throne.png'
    source=Image.open(path).convert('RGB').crop(WOMAN_CROP)
    art=Image.new('RGBA',source.size)
    colors={(255,182,145),(218,145,72),(109,36,218),(0,0,0)}
    for y,(left,right) in enumerate(WOMAN_ROWS):
        for x in range(left,right+1):
            c=source.getpixel((x,y))
            if c in colors:art.putpixel((x,y),c+(255,))
    return art,path

def adapt_display(name,image,original):
    """Scale the user's complete custom balcony composition coherently."""
    patches=[]
    if name in ('bg-arena','bg-boss'):
        path=original.parent/'custom-assets/bg-arena.png'
        custom=Image.open(path).convert('RGB')
        rectangles=[(60,25,68,31),(54,32,77,46)] if name=='bg-boss' else []
        for rect in rectangles:ImageDraw.Draw(custom).rectangle(rect,fill=(0,0,0))
        crop=(0,3,192,116) # Discard the old palette swatches, keep the scene.
        image=custom.crop(crop).resize((160,128),Image.Resampling.NEAREST)
        patches.append(dict(source='reference/custom-assets/bg-arena.png',
            source_sha256=hashlib.sha256(path.read_bytes()).hexdigest(),
            crop=list(crop),at=[0,0],size=[160,128],resampled=True,
            black_rectangles=[list(r) for r in rectangles],treatment='custom_scene_scaled'))
    return image,patches

def coil_color(c):
    return c[2]>c[0]+30 and (c[2]>c[1]+20 or (c[2]>=c[1] and c[1]>c[0]+40))

def adapt_stage(name,image,original):
    image=image.copy();source=image.copy();removed=0
    if name not in ('bg-title','bg-menu'):
        # Only the cropped pillar slivers. Sample nearby stone/tree/ground
        # from the immutable source, never feed painted pixels back in.
        for left,top,right,bottom in EDGE_BOXES:
            for y in range(top,bottom):
                for x in range(left,right):
                    if not coil_color(source.getpixel((x,y))):continue
                    candidates=[]
                    for dy in range(-12,13):
                        for dx in range(-12,13):
                            px,py=x+dx,y+dy
                            if not (left<=px<right and top<=py<bottom):continue
                            c=source.getpixel((px,py))
                            if not coil_color(c) and max(c)>24:
                                candidates.append((dx*dx+dy*dy,abs(dx),py,px,c))
                    image.putpixel((x,y),min(candidates)[-1] if candidates else (0,0,0));removed+=1
    woman=None
    if name=='bg-throne':
        art,path=seated_woman(original)
        left,top,right,bottom=WOMAN_BOX
        art=art.resize((right-left,bottom-top),Image.Resampling.NEAREST)
        image.paste(art,(left,top),art)
        woman=dict(source='reference/custom-assets/80-bg-throne.png',
                   source_sha256=hashlib.sha256(path.read_bytes()).hexdigest(),
                   source_crop=list(WOMAN_CROP),box=list(WOMAN_BOX),pose='seated')
    return image,dict(coil_pixels=removed,edge_boxes=[list(b) for b in EDGE_BOXES],woman=woman)
