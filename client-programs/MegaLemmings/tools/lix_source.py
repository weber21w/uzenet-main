#!/usr/bin/env python3
"""Lix-source helpers for the resident UZLP v15 MegaLemmings converter.

The port keeps exact half-scale geometry, torus wrapping, arbitrary hatch/exit
lists, Munchers, Catapults and Steam while baking gadget art into the resident
visual world. Conservative curation still rejects populations above 60, worlds
larger than 608x200 after scaling, and missing assets. Current Lix ignores
#SECONDS in solo. All 14 assignable Lix skills are supported.
"""
from pathlib import Path
from PIL import Image, ImageChops, ImageDraw
import argparse, json, re, struct, sys, time
try:
    import numpy as np
except ImportError:
    np=None

WORLD_W=2048  # coordinate ceiling; streams use each level's actual half-scale size
WORLD_H=1024
MAGENTA=(255,0,255)
ENTRY_SIZE=144
HEADER_SIZE=32
VERSION=10
MAGIC=b'UZLP'

FLAG_UNSUPPORTED_SKILL=0x0001
FLAG_HAZARD=0x0002
FLAG_MULTI_HATCH=0x0004
FLAG_MULTI_GOAL=0x0008
FLAG_TORUS=0x0010
FLAG_POP_ADAPTED=0x0020
FLAG_MISSING_GADGET=0x0040
FLAG_GROUPS=0x0080
FLAG_TIMED=0x0100
FLAG_SCALE_ADAPTED=0x0200
FLAG_MISSING_ASSET=0x0400
FLAG_UNSUPPORTED_HAZARD=0x0800

# These are reasons not to put a level in the normal curated selector. Groups
# are fully rendered and are intentionally absent from this mask.
CURATED_EXCLUDE_MASK=(
    FLAG_UNSUPPORTED_SKILL|FLAG_UNSUPPORTED_HAZARD|
    FLAG_POP_ADAPTED|FLAG_MISSING_GADGET|FLAG_MISSING_ASSET
)

CLASSIC={
 'CLIMBER':0,'FLOATER':1,'EXPLODER':2,'EXPLODER2':2,'BOMBER':2,
 'BLOCKER':3,'BUILDER':4,'BASHER':5,'MINER':6,'DIGGER':7,
}
EXTENDED={'WALKER':8,'JUMPER':9,'RUNNER':10,'PLATFORMER':11,'BATTER':12,'CUBER':13}
KNOWN_NONCLASSIC={'STUNNER','BURNER','NOTHING'}

# Fixed display palette. Index 1 is the gameplay sky/background and is never
# assigned to solid terrain, which also lets the selector derive a 1bpp preview
# directly from the 4bpp visual stream.
PALETTE=[
 (0x00,0x00,0x00), (0x1D,0x2B,0x53), (0x7E,0x25,0x53), (0x00,0x87,0x51),
 (0xAB,0x52,0x36), (0x5F,0x57,0x4F), (0xC2,0xC3,0xC7), (0xFF,0xF1,0xE8),
 (0xFF,0x00,0x4D), (0xFF,0xA3,0x00), (0xFF,0xEC,0x27), (0x00,0xE4,0x36),
 (0x29,0xAD,0xFF), (0x83,0x76,0x9C), (0xFF,0x77,0xA8), (0xFF,0xCC,0xAA),
]
SKY_INDEX=1
SKY_RGB=PALETTE[SKY_INDEX]
TERRAIN_PALETTE=[i for i in range(16) if i!=SKY_INDEX]

ASSET_CACHE={}
GADGET_CACHE={}
COLOR_CACHE={}


def parse_level(path):
    props={}; top=[]; groups={}; group=None; hatches=[]; goals=[]; hazards=[]
    for raw in path.read_text(errors='replace').splitlines():
        line=raw.strip('\r\n')
        if line.startswith('$ENGLISH '): props['title']=line[9:].strip()
        elif line.startswith('$AUTHOR '): props['author']=line[8:].strip()
        elif line.startswith('$BEGIN_TILE_GROUP '):
            group=line[len('$BEGIN_TILE_GROUP '):].strip(); groups[group]=[]
        elif line.startswith('$END_TILE_GROUP'):
            group=None
        elif line.startswith('#'):
            parts=line[1:].split()
            if len(parts)>=2:
                try: props[parts[0]]=int(parts[1])
                except ValueError: pass
        elif line.startswith(':'):
            m=re.match(r':([^:]+):\s+(-?\d+)\s+(-?\d+)(?:\s+(\S+))?',line)
            if not m: continue
            item=(m.group(1),int(m.group(2)),int(m.group(3)),m.group(4) or '')
            if group is not None:
                groups[group].append(item); continue
            name=item[0]
            if name.endswith('.H'): hatches.append(item)
            elif name.endswith('.G'): goals.append(item)
            elif name.endswith(('.T','.W','.F')): hazards.append(item)
            else: top.append(item)
    return props,top,groups,hatches,goals,hazards


def asset_triplet(root,name):
    key=(str(root),name)
    if key in ASSET_CACHE: return ASSET_CACHE[key]
    fn=root/'images'/(name+'.png')
    im=Image.open(fn).convert('RGB')
    pix=im.load(); solid=Image.new('L',im.size,0); sp=solid.load()
    for y in range(im.height):
        for x in range(im.width):
            if pix[x,y] != MAGENTA: sp[x,y]=255
    steel=solid.copy() if name.endswith('.S') else Image.new('L',im.size,0)
    # Replace transparent-key pixels with sky so box downsampling cannot drag
    # magenta into the visible terrain edges.
    clean=Image.new('RGB',im.size,SKY_RGB); clean.paste(im,(0,0),solid)
    ASSET_CACHE[key]=(clean,solid,steel)
    return clean,solid,steel


def transform_triplet(triplet,mods):
    visual,solid,steel=triplet
    if 'f' in mods:
        visual=visual.transpose(Image.Transpose.FLIP_TOP_BOTTOM)
        solid=solid.transpose(Image.Transpose.FLIP_TOP_BOTTOM)
        steel=steel.transpose(Image.Transpose.FLIP_TOP_BOTTOM)
    r=(mods.count('r')&3)
    if r:
        visual=visual.rotate(-90*r,expand=True)
        solid=solid.rotate(-90*r,expand=True)
        steel=steel.rotate(-90*r,expand=True)
    return visual,solid,steel


def add_occ(dst_v,dst_s,dst_t,child_v,child_s,child_t,pos,dark=False,noow=False):
    x,y=pos
    if child_s.width<=0 or child_s.height<=0: return
    if dark:
        dst_v.paste(SKY_RGB,(x,y),child_s)
        dst_s.paste(0,(x,y),child_s)
        dst_t.paste(0,(x,y),child_s)
        return
    mask=child_s
    if noow:
        box=(x,y,x+child_s.width,y+child_s.height)
        cur=dst_s.crop(box)
        mask=ImageChops.multiply(child_s,ImageChops.invert(cur))
    dst_v.paste(child_v,(x,y),mask)
    dst_s.paste(255,(x,y),mask)
    dst_t.paste(0,(x,y),mask)
    if child_t.getbbox():
        st=ImageChops.multiply(child_t,mask)
        dst_t.paste(255,(x,y),st)


def wrapped_positions(x,y,cw,ch,sw,sh,wrap_x,wrap_y):
    """Placement origins whose rectangle intersects the torus base cell."""
    def axis(v,span,obj,wrap):
        if not wrap: return [v]
        base=v%span
        out=[]; q=base
        while q<span:
            out.append(q); q+=span
        q=base-span
        while q+obj>0:
            out.append(q); q-=span
        return out
    xs=axis(x,sw,cw,wrap_x); ys=axis(y,sh,ch,wrap_y)
    return [(xx,yy) for yy in ys for xx in xs]


def group_triplet(root,groups,name,stack=None,cache=None):
    if cache is None: cache={}
    if name in cache: return cache[name]
    if stack is None: stack=[]
    if name in stack: raise RuntimeError('recursive tile group: '+' -> '.join(stack+[name]))
    items=groups.get(name)
    if items is None: raise KeyError('missing tile group '+name)
    stack=stack+[name]
    resolved=[]; minx=miny=10**9; maxx=maxy=-10**9
    for child,cx,cy,mods in items:
        tri=group_triplet(root,groups,child[6:],stack,cache) if child.startswith('Group-') else asset_triplet(root,child)
        cv,cs,ct=transform_triplet(tri,mods)
        resolved.append((cv,cs,ct,cx,cy,mods))
        minx=min(minx,cx); miny=min(miny,cy)
        maxx=max(maxx,cx+cs.width); maxy=max(maxy,cy+cs.height)
    if not resolved or maxx<=minx or maxy<=miny:
        ret=(Image.new('RGB',(1,1),SKY_RGB),Image.new('L',(1,1),0),Image.new('L',(1,1),0))
        cache[name]=ret; return ret
    v=Image.new('RGB',(maxx-minx,maxy-miny),SKY_RGB)
    s=Image.new('L',v.size,0); t=Image.new('L',v.size,0)
    for cv,cs,ct,cx,cy,mods in resolved:
        add_occ(v,s,t,cv,cs,ct,(cx-minx,cy-miny),'d' in mods,'n' in mods)
    bbox=s.getbbox()
    if not bbox:
        ret=(Image.new('RGB',(1,1),SKY_RGB),Image.new('L',(1,1),0),Image.new('L',(1,1),0))
    else:
        ret=(v.crop(bbox),s.crop(bbox),t.crop(bbox))
    cache[name]=ret
    return ret


def triggered_gadget_is_flinger(root,name):
    """Return True when a .T definition is a Catapult/Steam rather than Muncher.

    Current Lix starts .T gadgets as Munchers. Any FLING_* directive retypes
    the tile to a Catapult or constant flinger; Pass 71 preserves that
    distinction instead of treating every .T as a lethal trap.
    """
    if not name.endswith('.T'): return False
    txt=root/'images'/(name+'.txt')
    if not txt.exists(): return False
    for line in txt.read_text(errors='replace').splitlines():
        a=line.split()
        if not a: continue
        if a[0].startswith('#FLING_'): return True
    return False


def triggered_gadget_definition(root,name):
    """Return Lix .T fling behavior or None for an ordinary Muncher."""
    if not name.endswith('.T'): return None
    txt=root/'images'/(name+'.txt')
    if not txt.exists(): return None
    vx=vy=0; fling=False; nonpermanent=False; forward=True
    for line in txt.read_text(errors='replace').splitlines():
        a=line.split()
        if not a: continue
        k=a[0]
        if k=='#FLING_NONPERMANENT': nonpermanent=True; fling=True
        elif k=='#FLING_IGNORE_X_ORIENTATION': forward=False; fling=True
        elif k=='#FLING_SPEED_X' and len(a)>=2:
            try: vx=int(a[1]); fling=True
            except ValueError: pass
        elif k=='#FLING_SPEED_Y' and len(a)>=2:
            try: vy=int(a[1]); fling=True
            except ValueError: pass
    if not fling: return None
    return dict(vx=max(-127,min(127,vx)),vy=max(-127,min(127,vy)),
                catapult=nonpermanent,forward=forward)


def unsupported_triggered_gadgets(root,hazards):
    # Pass 71 supports both ordinary Munchers and every current Lix FLING_ .T
    # form. Keep this hook for future .T definition extensions.
    return False


def lethal_trigger_count(root,hazards):
    return sum(1 for name,_x,_y,_mods in hazards
               if name.endswith('.T') and not triggered_gadget_is_flinger(root,name))


def base_flags(props,groups,hatches,goals,hazards):
    sw=max(1,props.get('SIZE_X',320)); sh=max(1,props.get('SIZE_Y',160))
    scale=0.5
    flags=0
    if groups: flags|=FLAG_GROUPS
    if hazards:
        flags|=FLAG_HAZARD
        if any(h[0].endswith('.T') for h in hazards): flags|=FLAG_UNSUPPORTED_HAZARD
    if not hatches: flags|=FLAG_MISSING_GADGET
    elif len(hatches)>1: flags|=FLAG_MULTI_HATCH
    if not goals: flags|=FLAG_MISSING_GADGET
    elif len(goals)>1: flags|=FLAG_MULTI_GOAL
    if props.get('TORUS_X',0) or props.get('TORUS_Y',0): flags|=FLAG_TORUS
    if props.get('SECONDS',0)>0: flags|=FLAG_TIMED

    skills=[0]*14
    for k,v in props.items():
        if not isinstance(v,int) or v==0: continue
        if k in CLASSIC:
            amount=99 if v<0 else min(99,v)
            skills[CLASSIC[k]]=min(99,skills[CLASSIC[k]]+amount)
        elif k in EXTENDED:
            amount=99 if v<0 else min(99,v)
            skills[EXTENDED[k]]=min(99,skills[EXTENDED[k]]+amount)
        elif k in KNOWN_NONCLASSIC and k!='NOTHING':
            flags|=FLAG_UNSUPPORTED_SKILL

    oi=max(1,props.get('INITIAL',10)); orq=max(0,min(oi,props.get('REQUIRED',1)))
    initial=min(60,oi)
    required=min(initial,(orq*initial+oi-1)//oi)
    if oi!=initial or orq!=required: flags|=FLAG_POP_ADAPTED
    return flags,skills,scale,oi,orq,initial,required


def gadget_files_present(root,hatches,goals,hazards=()):
    for item in list(hatches)+list(goals)+list(hazards):
        if not (root/'images'/(item[0]+'.png')).exists(): return False
    return True


def gadget_frame(root,name):
    """Return the first visual animation frame and its opaque mask.

    Gadget PNGs can be frame grids. Lix's Cutbit strips the 1-pixel grid and
    uses individual frames; using the entire spritesheet here would make water
    hundreds of pixels wide after scaling.
    """
    key=(str(root),name)
    if key in GADGET_CACHE: return GADGET_CACHE[key]
    im=Image.open(root/'images'/(name+'.png')).convert('RGB')
    fw,fh=frame_size(im)
    if (fw,fh)==im.size: fr=im
    else: fr=im.crop((1,1,1+fw,1+fh))
    mask=Image.new('L',fr.size,0); mp=mask.load(); fp=fr.load()
    for yy in range(fr.height):
        for xx in range(fr.width):
            if fp[xx,yy] != MAGENTA: mp[xx,yy]=255
    clean=Image.new('RGB',fr.size,SKY_RGB); clean.paste(fr,(0,0),mask)
    GADGET_CACHE[key]=(clean,mask,fw,fh)
    return GADGET_CACHE[key]


def hazard_trigger_rect(root,name,fw,fh):
    """Mirror Lix trigger defaults/overrides for permanent hazards + Munchers."""
    is_water=name.endswith('.W'); is_fire=name.endswith('.F'); is_munch=name.endswith('.T')
    if not (is_water or is_fire or is_munch): return None
    if is_water:
        tx,ty,tw,th=0,20,fw,max(0,fh-20); txc=tyc=False
    elif is_fire:
        tx,ty,tw,th=0,0,fw,fh; txc=tyc=False
    else:
        # GadgetTile::set_nice_defaults_based_on_type(), Type.muncher.
        tx,ty,tw,th=fw//2,(fh*4)//5,4,6; txc=tyc=True
    txt=root/'images'/(name+'.txt')
    if txt.exists():
        for line in txt.read_text(errors='replace').splitlines():
            a=line.split()
            if len(a)<2: continue
            try: v=int(a[1])
            except ValueError: continue
            k=a[0]
            if k=='#TRIGGER_AREA_POSITION_ABSOLUTE_X': tx=v; txc=False
            elif k=='#TRIGGER_AREA_POSITION_ABSOLUTE_Y': ty=v; tyc=False
            elif k=='#TRIGGER_AREA_POSITION_FROM_CENTER_X': tx=fw//2+v; txc=True
            elif k=='#TRIGGER_AREA_POSITION_FROM_CENTER_Y': ty=fh//2+v; tyc=True
            elif k=='#TRIGGER_AREA_POSITION_FROM_BOTTOM_Y': ty=fh-2+v; tyc=True
            elif k=='#TRIGGER_AREA_SIZE_X': tw=max(0,v)
            elif k=='#TRIGGER_AREA_SIZE_Y': th=max(0,v)
    # Lix extends fire trigger areas 12 px downward to preserve the historical
    # body-contact behavior after its physics switched to foot encounters.
    if is_fire:
        if tyc: ty+=6
        th+=12
    left=tx-(tw//2 if txc else 0)
    top =ty-(th//2 if tyc else 0)
    return left,top,tw,th,(1 if is_water else (2 if is_fire else 3))


def render_level(root,path,parsed=None):
    props,placements,groups,hatches,goals,hazards=parsed or parse_level(path)
    sw=max(1,props.get('SIZE_X',320)); sh=max(1,props.get('SIZE_Y',160))
    visual=Image.new('RGB',(sw,sh),SKY_RGB)
    solid=Image.new('L',(sw,sh),0); steel=Image.new('L',(sw,sh),0)
    hazard_vis=Image.new('L',(sw,sh),0); hazard_type=Image.new('L',(sw,sh),0)
    gadget_vis=Image.new('L',(sw,sh),0)
    gcache={}; missing=False
    for name,x,y,mods in placements:
        try:
            tri=group_triplet(root,groups,name[6:],cache=gcache) if name.startswith('Group-') else asset_triplet(root,name)
        except Exception as e:
            print(f'WARN missing/invalid terrain {path}: {name}: {e}',file=sys.stderr)
            missing=True; continue
        cv,cs,ct=transform_triplet(tri,mods)
        wrap_x=bool(props.get('TORUS_X',0)); wrap_y=bool(props.get('TORUS_Y',0))
        for px,py in wrapped_positions(x,y,cs.width,cs.height,sw,sh,wrap_x,wrap_y):
            add_occ(visual,solid,steel,cv,cs,ct,(px,py),'d' in mods,'n' in mods)

    # Static hatch/exit frame 0 is part of the visual cache. Runtime only needs
    # hatch spawn triggers and sparse exit-trigger tiles, so large gadget counts
    # add no per-frame draw loop.
    wrap_x=bool(props.get('TORUS_X',0)); wrap_y=bool(props.get('TORUS_Y',0))
    for item in list(hatches[4:])+list(goals[4:]):
        name,x,y,mods=item
        try:
            gv,gm,fw,fh=gadget_frame(root,name)
        except Exception as e:
            print(f'WARN missing/invalid gadget {path}: {name}: {e}',file=sys.stderr)
            missing=True; continue
        if 'r' in mods:
            gv=gv.transpose(Image.Transpose.FLIP_LEFT_RIGHT)
            gm=gm.transpose(Image.Transpose.FLIP_LEFT_RIGHT)
        for px,py in wrapped_positions(x,y,gm.width,gm.height,sw,sh,wrap_x,wrap_y):
            visual.paste(gv,(px,py),gm); gadget_vis.paste(255,(px,py),gm)

    # Hazards and triggered .T gadgets are visual gadgets, not terrain.
    # Draw frame 0 on top of terrain and paint their trigger rectangles into the
    # resident type map. Pass 71 distinguishes Muncher/Catapult/Steam behavior
    # from exact resident occurrence records rather than from the 2bpp plane.
    hdraw=ImageDraw.Draw(hazard_type)
    for name,x,y,mods in hazards:
        if not name.endswith(('.W','.F','.T')): continue
        try:
            gv,gm,fw,fh=gadget_frame(root,name)
            rect=hazard_trigger_rect(root,name,fw,fh)
        except Exception as e:
            print(f'WARN missing/invalid hazard {path}: {name}: {e}',file=sys.stderr)
            missing=True; continue
        if 'r' in mods:
            gv=gv.transpose(Image.Transpose.FLIP_LEFT_RIGHT)
            gm=gm.transpose(Image.Transpose.FLIP_LEFT_RIGHT)
        wrap_x=bool(props.get('TORUS_X',0)); wrap_y=bool(props.get('TORUS_Y',0))
        for px,py in wrapped_positions(x,y,gm.width,gm.height,sw,sh,wrap_x,wrap_y):
            visual.paste(gv,(px,py),gm)
            hazard_vis.paste(255,(px,py),gm)
        if rect:
            rx,ry,rw,rh,ht=rect
            if 'r' in mods: rx=fw-rx-rw
            if rw>0 and rh>0:
                for px,py in wrapped_positions(x+rx,y+ry,rw,rh,sw,sh,wrap_x,wrap_y):
                    hdraw.rectangle((px,py,px+rw-1,py+rh-1),fill=ht)

    scale=0.5
    tw=max(1,round(sw*scale)); th=max(1,round(sh*scale))
    if tw>2047 or th>1023:
        raise RuntimeError(f'half-scale level exceeds v10 coordinate format: {tw}x{th}')
    visual=visual.resize((tw,th),Image.Resampling.BOX)
    solid=solid.resize((tw,th),Image.Resampling.BOX).point(lambda v:255 if v>=32 else 0)
    steel=steel.resize((tw,th),Image.Resampling.BOX).point(lambda v:255 if v>=32 else 0)
    hazard_vis=hazard_vis.resize((tw,th),Image.Resampling.BOX).point(lambda v:255 if v>=32 else 0)
    gadget_vis=gadget_vis.resize((tw,th),Image.Resampling.BOX).point(lambda v:255 if v>=32 else 0)
    water=hazard_type.point(lambda v:255 if v==1 else 0).resize((tw,th),Image.Resampling.BOX).point(lambda v:1 if v>=32 else 0)
    fire=hazard_type.point(lambda v:255 if v==2 else 0).resize((tw,th),Image.Resampling.BOX).point(lambda v:2 if v>=32 else 0)
    trap=hazard_type.point(lambda v:255 if v==3 else 0).resize((tw,th),Image.Resampling.BOX).point(lambda v:3 if v>=32 else 0)
    hazard_type=ImageChops.lighter(ImageChops.lighter(water,fire),trap)
    steel=ImageChops.multiply(steel,solid)
    ink=ImageChops.lighter(ImageChops.lighter(solid,hazard_vis),gadget_vis)
    return props,visual,ink,solid,steel,hazard_type,hazard_vis,tw,th,scale,groups,hatches,goals,hazards,missing

def frame_size(im):
    im=im.convert('RGB'); p=im.load(); xmax,ymax=im.size
    if xmax<=1 or ymax<=1: return xmax,ymax
    c=p[0,0]
    if p[0,1]!=c or p[1,0]!=c or p[1,1]==c: return xmax,ymax
    xl=xmax
    for x in range(2,xmax):
        if p[x,1]==c: xl=x-1; break
    yl=ymax
    for y in range(2,ymax):
        if p[1,y]==c: yl=y-1; break
    xf=max(1,(xmax-1)//(xl+1)); yf=max(1,(ymax-1)//(yl+1))
    return (xl,yl) if xf>1 or yf>1 else (xmax,ymax)


def triggered_gadget_cooldown(root,name):
    """Return Lix's eating-animation cooldown in 15 Hz physics updates.

    Triggered gadgets are expected to have two frame rows. Lix uses the number
    of existing frames in row 1; the legacy one-row compatibility case uses
    xfs-1. The resident renderer stays static, but collision availability keeps
    the source timing.
    """
    im=Image.open(root/'images'/(name+'.png')).convert('RGB')
    fw,fh=frame_size(im)
    if (fw,fh)==im.size:
        xfs=yfs=1
    else:
        xfs=max(1,(im.width-1)//(fw+1))
        yfs=max(1,(im.height-1)//(fh+1))
    eat=xfs if yfs>=2 else xfs-1
    return max(1,min(255,eat))


def lethal_trigger_records(root,hazards,scale,w,h,wrap_x=False,wrap_y=False):
    """Compact Muncher identity/cooldown records for the resident gadget blob.

    Code 3 in the trigger plane proves that a foot is in some triggered gadget.
    A center point identifies the nearest Muncher so each occurrence can retain
    its own cooldown without storing full trigger rectangles twice.
    """
    out=[]
    for name,x,y,mods in hazards:
        if not name.endswith('.T') or triggered_gadget_is_flinger(root,name): continue
        gv,gm,fw,fh=gadget_frame(root,name)
        rect=hazard_trigger_rect(root,name,fw,fh)
        if not rect: continue
        rx,ry,rw,rh,ht=rect
        if 'r' in mods: rx=fw-rx-rw
        # Trigger rectangles are source-coordinate integer rectangles. Their
        # center maps cleanly to the same half-scale world used by the plane.
        cx=round((x+rx+rw//2)*scale)
        cy=round((y+ry+rh//2)*scale)
        cx=(cx%w) if wrap_x else max(0,min(w-1,cx))
        cy=(cy%h) if wrap_y else max(0,min(h-1,cy))
        out.append((cx,cy,triggered_gadget_cooldown(root,name)))
    return out


def _half_trigger_geometry(x,y,rx,ry,rw,rh,w,h,wrap_x=False,wrap_y=False):
    """Map a source integer trigger rectangle to the half-resolution plane.

    BOX reduction with the resident >=32 threshold keeps an output pixel when
    either source pixel in a 2-wide/2-high cell is covered. Odd-aligned even
    rectangles can therefore become 17 pixels wide/high; encode the exact
    inclusive half-scale extent instead of rounding the authored size alone.
    """
    left=(x+rx)//2; top=(y+ry)//2
    right=(x+rx+rw-1)//2; bottom=(y+ry+rh-1)//2
    ww=max(1,right-left+1); hh=max(1,bottom-top+1)
    if ww>32 or hh>32:
        raise RuntimeError(f'trigger rectangle {ww}x{hh} exceeds v3 32x32 geometry')
    if wrap_x: left%=w
    else: left=max(0,min(w-1,left)); ww=min(ww,w-left)
    if wrap_y: top%=h
    else: top=max(0,min(h-1,top)); hh=min(hh,h-top)
    return left,top,max(1,ww),max(1,hh)


def triggered_gadget_records(root,hazards,scale,w,h,wrap_x=False,wrap_y=False):
    """Return v3 exact occurrences, behavior table, and mutable state count.

    Occurrence tuples are (x,y,width,height,kind,meta), where kind 0=Muncher,
    1=Steam, 2=Catapult. meta packs behavior index in the low nibble and the
    per-occurrence cooldown-state index in the high nibble for Munchers and
    Catapults. Steam has no mutable state.
    """
    occ=[]; behaviors=[]; behavior_index={}; state_count=0
    def behavior(key):
        nonlocal behaviors
        bi=behavior_index.get(key)
        if bi is None:
            bi=len(behaviors)
            if bi>=16: raise RuntimeError('more than 16 triggered behaviors in one level')
            behavior_index[key]=bi; behaviors.append(key)
        return bi
    for name,x,y,mods in hazards:
        if not name.endswith('.T'): continue
        gv,gm,fw,fh=gadget_frame(root,name)
        rect=hazard_trigger_rect(root,name,fw,fh)
        if not rect: continue
        rx,ry,rw,rh,_=rect
        if 'r' in mods: rx=fw-rx-rw
        gx,gy,gw,gh=_half_trigger_geometry(x,y,rx,ry,rw,rh,w,h,wrap_x,wrap_y)
        fd=triggered_gadget_definition(root,name)
        if fd is None:
            bi=behavior((0,0,0,triggered_gadget_cooldown(root,name)))
            if state_count>=16: raise RuntimeError('more than 16 triggered cooldown states in one level')
            meta=(state_count<<4)|bi; state_count+=1
            occ.append((gx,gy,gw,gh,0,meta)); continue
        key=(fd['vx'],fd['vy'],1 if fd['forward'] else 0,
             triggered_gadget_cooldown(root,name) if fd['catapult'] else 0)
        bi=behavior(key)
        if fd['catapult']:
            if state_count>=16: raise RuntimeError('more than 16 triggered cooldown states in one level')
            meta=(state_count<<4)|bi; state_count+=1; kind=2
        else:
            meta=bi; kind=1
        occ.append((gx,gy,gw,gh,kind,meta))
    return occ,behaviors,state_count


def gadget_trigger(root,item,is_goal,scale,w,h,wrap_x=False,wrap_y=False):
    if not item: return (8,8,1)
    name,x,y,mods=item
    im=Image.open(root/'images'/(name+'.png')).convert('RGB')
    fw,fh=frame_size(im); tx=fw//2; ty=fh-2 if is_goal else max(20,fh-24)
    txt=root/'images'/(name+'.txt')
    if txt.exists():
        for line in txt.read_text(errors='replace').splitlines():
            s=line.split()
            if len(s)<2: continue
            try: v=int(s[1])
            except ValueError: continue
            if s[0]=='#TRIGGER_AREA_POSITION_FROM_CENTER_X': tx=fw//2+v
            elif s[0]=='#TRIGGER_AREA_POSITION_FROM_BOTTOM_Y': ty=fh-2+v
            elif s[0]=='#TRIGGER_AREA_POSITION_ABSOLUTE_X': tx=v
            elif s[0]=='#TRIGGER_AREA_POSITION_ABSOLUTE_Y': ty=v
    gx=round((x+tx)*scale); gy=round((y+ty)*scale)
    gx=(gx%w) if wrap_x else max(0,min(w-1,gx))
    gy=(gy%h) if wrap_y else max(0,min(h-1,gy))
    return (gx,gy,-1 if 'r' in mods else 1)


def nearest_terrain_color(rgb):
    if rgb in COLOR_CACHE: return COLOR_CACHE[rgb]
    r,g,b=rgb; best=0; bestd=1<<62
    for i in TERRAIN_PALETTE:
        pr,pg,pb=PALETTE[i]
        # Slightly favor green precision: it helps grass survive the tiny scale.
        d=(r-pr)*(r-pr)*3 + (g-pg)*(g-pg)*4 + (b-pb)*(b-pb)*2
        if d<bestd: bestd=d; best=i
    COLOR_CACHE[rgb]=best
    return best


def pixel_color(visual,ink,x,y):
    if x<0 or y<0 or x>=visual.width or y>=visual.height or not ink.getpixel((x,y)):
        return SKY_INDEX
    return nearest_terrain_color(visual.getpixel((x,y)))


def preview_1bpp(visual,ink):
    out=bytearray(96)
    w,h=visual.size
    for py in range(16):
        sy=min(h-1,((py*2+1)*h)//32)
        for px in range(48):
            sx=min(w-1,((px*2+1)*w)//96)
            if ink.getpixel((sx,sy)):
                out[py*6+(px>>3)] |= 0x80>>(px&7)
    return bytes(out)


def visual_chunk_stream(visual,ink,wrap_x=False,wrap_y=False):
    """Random-access 64x64 base-art chunks.

    Torus levels store a small virtual overhang grid. Runtime cache blocks are
    aligned to 128x64 virtual coordinates, so the extra chunks bake exact
    wraparound pixels even when the level width/height is not a multiple of 64.
    """
    w,h=visual.size
    cxn=(2*((w+127)//128)+2) if wrap_x else ((w+63)//64)
    cyn=(((h+63)//64)+1) if wrap_y else ((h+63)//64)
    vw=cxn*64; vh=cyn*64
    if np is not None:
        rgb=np.asarray(visual,dtype=np.int16)
        mask=np.asarray(ink,dtype=np.uint8)>0
        best=np.zeros((h,w),dtype=np.uint8)
        bestd=np.full((h,w),2**31-1,dtype=np.int32)
        for pi in TERRAIN_PALETTE:
            pr,pg,pb=PALETTE[pi]
            dr=rgb[:,:,0]-pr; dg=rgb[:,:,1]-pg; db=rgb[:,:,2]-pb
            d=dr.astype(np.int32)*dr*3 + dg.astype(np.int32)*dg*4 + db.astype(np.int32)*db*2
            take=d<bestd
            bestd[take]=d[take]; best[take]=pi
        best[~mask]=SKY_INDEX
        xv=np.arange(vw,dtype=np.int32); yv=np.arange(vh,dtype=np.int32)
        xok=np.ones(vw,dtype=bool) if wrap_x else xv<w
        yok=np.ones(vh,dtype=bool) if wrap_y else yv<h
        xs=(xv%w) if wrap_x else xv
        ys=(yv%h) if wrap_y else yv
        q=np.full((vh,vw),SKY_INDEX,dtype=np.uint8)
        xi=np.nonzero(xok)[0]; yi=np.nonzero(yok)[0]
        q[np.ix_(yi,xi)]=best[np.ix_(ys[yi],xs[xi])]
        chunks=[]
        for cy in range(cyn):
            for cx in range(cxn):
                raw=bytearray()
                for ty in range(8):
                    for tx in range(8):
                        tile=q[cy*64+ty*8:cy*64+ty*8+8,cx*64+tx*8:cx*64+tx*8+8]
                        packed=((tile[:,0::2]<<4)|tile[:,1::2]).astype(np.uint8)
                        raw+=packed.tobytes()
                chunks.append(packbits(bytes(raw)))
    else:
        chunks=[]
        for cy in range(cyn):
            for cx in range(cxn):
                raw=bytearray()
                for ty in range(8):
                    for tx in range(8):
                        x0=cx*64+tx*8; y0=cy*64+ty*8
                        for ry in range(8):
                            vy=y0+ry
                            for px in range(0,8,2):
                                vals=[]
                                for add in (0,1):
                                    vx=x0+px+add
                                    if wrap_x: wx=vx%w
                                    elif vx<w: wx=vx
                                    else: vals.append(SKY_INDEX); continue
                                    if wrap_y: wy=vy%h
                                    elif vy<h: wy=vy
                                    else: vals.append(SKY_INDEX); continue
                                    vals.append(pixel_color(visual,ink,wx,wy))
                                raw.append((vals[0]<<4)|vals[1])
                chunks.append(packbits(bytes(raw)))
    header=bytearray(b'V8C1')
    header+=struct.pack('<HH',cxn,cyn)
    header+=preview_1bpp(visual,ink)
    dirbase=len(header); header+=b'\0'*(6*len(chunks))
    cursor=len(header); payload=bytearray()
    for i,ch in enumerate(chunks):
        struct.pack_into('<IH',header,dirbase+i*6,cursor,len(ch))
        payload+=ch; cursor+=len(ch)
    return bytes(header+payload)

def solid_tile_bytes(im):
    p=im.load(); w,h=im.size; out=bytearray()
    for ty in range((h+7)//8):
        for tx in range((w+7)//8):
            for ry in range(8):
                y=ty*8+ry; v=0
                if y<h:
                    for rx in range(8):
                        x=tx*8+rx
                        if x<w and p[x,y]: v|=0x80>>rx
                out.append(v)
    return bytes(out)


def sparse_steel_stream(im):
    raw=solid_tile_bytes(im); records=[]
    for ti in range(len(raw)//8):
        tile=raw[ti*8:ti*8+8]
        if any(tile): records.append((ti,tile))
    out=bytearray(struct.pack('<H',len(records)))
    for ti,tile in records: out+=struct.pack('<H',ti)+tile
    return bytes(out)


def hazard_tile_stream(hazard,hazard_vis):
    hp=hazard.load(); vp=hazard_vis.load(); w,h=hazard.size
    txc=(w+7)//8; tyc=(h+7)//8; n=txc*tyc
    lookup=[0xffff]*n; records=[]
    for ty in range(tyc):
        for tx in range(txc):
            typ=bytearray(16); vis=bytearray(8); anyv=False
            for ry in range(8):
                y=ty*8+ry
                for rx in range(8):
                    x=tx*8+rx
                    if x>=w or y>=h: continue
                    hv=hp[x,y]&3
                    if hv:
                        typ[ry*2+(rx>>2)] |= hv<<(6-((rx&3)*2)); anyv=True
                    if vp[x,y]: vis[ry]|=0x80>>rx; anyv=True
            if anyv:
                lookup[ty*txc+tx]=len(records); records.append(bytes(typ+vis))
    out=bytearray(struct.pack('<HH',n,len(records)))
    for v in lookup: out+=struct.pack('<H',v)
    for r in records: out+=r
    return bytes(out)


def exit_trigger_records(goals,w,h,wrap_x=False,wrap_y=False):
    """Sparse 2bpp exit trigger tiles. 0=no exit, 1/2 preserve link ownership,
    3 means any further solo exit. This is the broad historical prefilter;
    runtime checks the narrower source-sized rectangle around the goal center.
    """
    txc=(w+7)//8; tiles={}
    for gi,(gx,gy,_d) in enumerate(goals):
        code=min(3,gi+1)
        for dy in range(-4,9):
            yy=gy+dy
            if wrap_y: yy%=h
            elif yy<0 or yy>=h: continue
            for dx in range(-3,5):
                xx=gx+dx
                if wrap_x: xx%=w
                elif xx<0 or xx>=w: continue
                ti=(yy//8)*txc+(xx//8)
                rec=tiles.setdefault(ti,bytearray(16))
                o=(yy&7)*2+((xx&7)>>2); sh=6-(((xx&7)&3)*2)
                if ((rec[o]>>sh)&3)==0: rec[o]|=(code&3)<<sh
    return [(ti,bytes(tiles[ti])) for ti in sorted(tiles)]


def gadget_trailer(hatches,exit_count):
    if len(hatches)>63 or exit_count>31: raise RuntimeError('gadget count exceeds v10 packed metadata')
    out=bytearray(b'G10\0')
    out+=struct.pack('<BBH',len(hatches),exit_count,0)
    for x,y,d in hatches: out+=struct.pack('<HHb',x,y,d)
    return bytes(out)


def merge_hazard_exit_stream(hazard_core,hatches,goals,w,h,wrap_x=False,wrap_y=False):
    """v10 variable sparse world-trigger stream.

    Header: tileCount, gadgetOffset, recordCount, magic(0x1048), then one u16
    relative record offset per 8x8 tile. Each record begins with flags:
      bit0 hazard: 16 type bytes + 8 visual bytes
      bit1 exit:   16 bytes of 2bpp exit owner/trigger data
    This keeps hazard and exit probes O(1) while avoiding 16 exit bytes on every
    hazard-only tile.
    """
    n,hrc=struct.unpack_from('<HH',hazard_core,0)
    old_lookup=[struct.unpack_from('<H',hazard_core,4+i*2)[0] for i in range(n)]
    old_base=4+2*n
    assert len(hazard_core)==old_base+24*hrc
    exits={ti:pix for ti,pix in exit_trigger_records(goals,w,h,wrap_x,wrap_y)}
    lookup=[0xffff]*n; records=[]; cursor=8+2*n
    zero24=b'\0'*24
    for ti in range(n):
        hr=old_lookup[ti]; ep=exits.get(ti)
        if hr==0xffff and ep is None: continue
        flags=(1 if hr!=0xffff else 0)|(2 if ep is not None else 0)
        hp=zero24 if hr==0xffff else hazard_core[old_base+hr*24:old_base+(hr+1)*24]
        rec=bytes([flags])+(hp if flags&1 else b'')+(ep if flags&2 else b'')
        if cursor>0xfffe: raise RuntimeError('v10 trigger record offset overflow')
        lookup[ti]=cursor; records.append(rec); cursor+=len(rec)
    trailer=gadget_trailer(hatches,len(goals)); gadget_off=cursor
    if gadget_off>0xffff: raise RuntimeError('v10 gadget offset overflow')
    out=bytearray(struct.pack('<HHHH',n,gadget_off,len(records),0x1048))
    for v in lookup: out+=struct.pack('<H',v)
    for r in records: out+=r
    assert len(out)==gadget_off
    out+=trailer
    return bytes(out)


def hazard_gadget_stream(hazard,hazard_vis,hatches,goals,w,h,wrap_x=False,wrap_y=False):
    return merge_hazard_exit_stream(hazard_tile_stream(hazard,hazard_vis),hatches,goals,w,h,wrap_x,wrap_y)


def packbits(raw):
    out=bytearray(); i=0; nraw=len(raw)
    while i<nraw:
        run=1
        while i+run<nraw and raw[i+run]==raw[i] and run<128: run+=1
        if run>=3:
            out.extend((127+run,raw[i])); i+=run; continue
        start=i; i+=run
        while i<nraw and i-start<128:
            run=1
            while i+run<nraw and raw[i+run]==raw[i] and run<128: run+=1
            if run>=3: break
            if i-start+run>128:
                i=start+128; break
            i+=run
        out.append(i-start-1); out.extend(raw[start:i])
    return bytes(out)


def fixed(s,n):
    repl={'–':'-','—':'-','’':"'",'‘':"'",'“':'"','”':'"'}
    text=''.join(repl.get(ch,ch if 32<=ord(ch)<127 else '?') for ch in s)
    b=text.encode('ascii','replace')[:n-1]
    return b+b'\0'*(n-len(b))


def level_paths(root):
    lv=root/'levels'
    preferred=[lv/'tutorial/basic/bashers.txt',lv/'tutorial/basic/builders.txt',lv/'tutorial/basic/climbers-floaters.txt']
    seen=set(); out=[]
    for p in preferred:
        if p.exists(): out.append(p); seen.add(p.resolve())
    for sub in ('tutorial','single'):
        for p in sorted((lv/sub).rglob('*.txt'),key=lambda q:str(q).lower()):
            if p.resolve() in seen: continue
            text=p.read_text(errors='ignore')
            if '#SIZE_X' not in text or '#SIZE_Y' not in text: continue
            out.append(p); seen.add(p.resolve())
    return out


def make_entry(rec,stream_info):
    e=bytearray(ENTRY_SIZE)
    e[0:40]=fixed(rec['title'],40); e[40:56]=fixed(rec['author'],16)
    struct.pack_into('<H',e,56,rec['w']); e[58]=rec['h']&0xff; e[111]=(rec['h']>>8)&0xff
    e[59]=rec['initial']; e[60]=rec['required']; e[61]=rec['release']
    e[62:70]=bytes(rec['skills'][:8])
    e[70]=len(rec['hatches']); e[71]=len(rec['goals'])
    e[72]=(rec['ploder']&1) | (2 if rec.get('torus_x') else 0) | (4 if rec.get('torus_y') else 0)
    e[73:78]=bytes(rec['skills'][8:13])
    yhi=0
    for i,(x,y,d) in enumerate(rec['hatches'][:4]):
        o=78+i*4; struct.pack_into('<H',e,o,x); e[o+2]=y&0xff; struct.pack_into('<b',e,o+3,d)
        yhi|=((y>>8)&3)<<(i*2)
    for i,(x,y,_d) in enumerate(rec['goals'][:4]):
        o=94+i*3; struct.pack_into('<H',e,o,x); e[o+2]=y&0xff
        yhi|=((y>>8)&3)<<(8+i*2)
    struct.pack_into('<H',e,106,rec['source_index'])
    e[108]=rec['skills'][13]
    struct.pack_into('<H',e,109,yhi)
    for i,(off,ln) in enumerate(stream_info): struct.pack_into('<II',e,112+i*8,off,ln)
    return bytes(e)


def flag_names(flags):
    names=[]
    mapping=[
      (FLAG_UNSUPPORTED_SKILL,'skill'),(FLAG_HAZARD,'hazard'),(FLAG_MULTI_HATCH,'multi-hatch'),
      (FLAG_MULTI_GOAL,'multi-exit'),(FLAG_TORUS,'torus'),(FLAG_POP_ADAPTED,'population'),
      (FLAG_MISSING_GADGET,'missing-gadget'),(FLAG_TIMED,'timer'),(FLAG_SCALE_ADAPTED,'resize'),
      (FLAG_MISSING_ASSET,'missing-asset'),(FLAG_UNSUPPORTED_HAZARD,'triggered-trap')]
    for bit,name in mapping:
        if flags&bit: names.append(name)
    return names


def main():
    ap=argparse.ArgumentParser(); ap.add_argument('lix_root',type=Path); ap.add_argument('output',type=Path)
    ap.add_argument('--manifest',type=Path); ap.add_argument('--limit',type=int,default=0)
    ap.add_argument('--policy',choices=('curated','all'),default='curated')
    a=ap.parse_args(); root=a.lix_root.resolve(); paths=level_paths(root)
    if a.limit: paths=paths[:a.limit]
    print(f'MegaLemmings pack: scanning {len(paths)} single-player/tutorial Lix levels ({a.policy})')
    records=[]; blobs=[]; skipped=[]; t0=time.time()
    for source_index,path in enumerate(paths):
        parsed=parse_level(path)
        props,placements,groups,hatches,goals,hazards=parsed
        flags,skills,scale,oi,orq,initial,required=base_flags(props,groups,hatches,goals,hazards)
        if any(h[0].endswith('.T') for h in hazards) and not unsupported_triggered_gadgets(root,hazards):
            flags&=~FLAG_UNSUPPORTED_HAZARD
        if not gadget_files_present(root,hatches,goals,hazards): flags|=FLAG_MISSING_ASSET

        if a.policy=='curated' and flags&CURATED_EXCLUDE_MASK:
            skipped.append({'title':props.get('title',path.stem),'source':str(path.relative_to(root)).replace('\\','/'),
                            'flags':flags,'reasons':flag_names(flags&CURATED_EXCLUDE_MASK)})
            continue

        try:
            props,visual,ink,solid,steel,hazard_map,hazard_vis,w,h,scale,groups,hatches,goals,hazards,missing=render_level(root,path,parsed)
        except Exception as e:
            print('ERROR rendering',path,e,file=sys.stderr); raise
        if missing: flags|=FLAG_MISSING_ASSET
        if a.policy=='curated' and flags&CURATED_EXCLUDE_MASK:
            skipped.append({'title':props.get('title',path.stem),'source':str(path.relative_to(root)).replace('\\','/'),
                            'flags':flags,'reasons':flag_names(flags&CURATED_EXCLUDE_MASK)})
            continue

        release=max(1,min(96,props.get('SPAWN_INTERVAL',10)))
        torus_x=bool(props.get('TORUS_X',0)); torus_y=bool(props.get('TORUS_Y',0))
        hatch_triggers=[gadget_trigger(root,item,False,scale,w,h,torus_x,torus_y) for item in hatches]
        goal_triggers=[gadget_trigger(root,item,True,scale,w,h,torus_x,torus_y) for item in goals]
        # Lix EXPLODER is the non-flinging imploder. EXPLODER2 is the larger
        # fling explosion; levels expose either through the same HUD skill.
        ploder=1 if props.get('EXPLODER2',0)!=0 else 0
        streams=[visual_chunk_stream(visual,ink,torus_x,torus_y),packbits(solid_tile_bytes(solid)),sparse_steel_stream(steel),hazard_gadget_stream(hazard_map,hazard_vis,hatch_triggers,goal_triggers,w,h,torus_x,torus_y)]
        blobs.append(streams)
        rec=dict(title=props.get('title',path.stem),author=props.get('author','Lix'),w=w,h=h,initial=initial,required=required,
                 release=release,skills=skills,hatches=hatch_triggers,goals=goal_triggers,ploder=ploder,torus_x=torus_x,torus_y=torus_y,
                 scaleq8=max(1,min(255,round(scale*256))),flags=flags,orig_initial=oi,orig_required=orq,
                 source=str(path.relative_to(root)).replace('\\','/'),source_index=source_index,
                 stream_sizes=[len(x) for x in streams])
        records.append(rec)
        print(f'  KEEP {len(records):2d}: {rec["title"][:36]:36s} {sum(map(len,streams)):6d} B flags={flags:04x}',flush=True)

    if not records: raise SystemExit('ERROR: no levels matched pack policy')
    dir_offset=HEADER_SIZE; data_offset=HEADER_SIZE+ENTRY_SIZE*len(records); cursor=data_offset
    entries=[]; payload=bytearray()
    for rec,streams in zip(records,blobs):
        info=[]
        for b in streams:
            info.append((cursor,len(b))); payload.extend(b); cursor+=len(b)
        entries.append(make_entry(rec,info))
    header=struct.pack('<4sHHHHII12s',MAGIC,VERSION,HEADER_SIZE,ENTRY_SIZE,len(records),dir_offset,data_offset,b'\0'*12)
    a.output.write_bytes(header+b''.join(entries)+payload)
    manifest={'magic':'UZLP','version':VERSION,'policy':a.policy,'count':len(records),'source_candidates':len(paths),
              'pack_bytes':a.output.stat().st_size,'curated_exclude_mask':CURATED_EXCLUDE_MASK,
              'levels':records,'skipped':skipped}
    mp=a.manifest or a.output.with_suffix('.json'); mp.write_text(json.dumps(manifest,indent=2))
    print(f'DONE {len(records)} curated levels, skipped {len(skipped)}, {a.output.stat().st_size} bytes, {time.time()-t0:.1f}s')

if __name__=='__main__': main()
