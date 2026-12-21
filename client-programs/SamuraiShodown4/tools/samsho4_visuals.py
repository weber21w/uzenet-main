"""Recover original sprite effects and finishing poses in native actor coordinates."""
from collections import deque
from pathlib import Path
import struct

import numpy as np
from PIL import Image

from samsho4_combat import action, word

FX_PALETTES = set(range(0x84, 0xa0))


def scene(neo, raw, actor, fallback=None, side=1):
    sprites = raw[4096:].reshape(382, 67)
    roots = np.flatnonzero((sprites[:, 1] & 64) == 0)
    chains = []
    for first, end in zip(roots, (*roots[1:], 382)):
        zoom, vertical, horizontal = map(int, sprites[first, :3])
        if first < 111 or not vertical & 63 or vertical == 0x5555:
            continue
        height = neo.native_height(zoom, vertical & 63)
        active = sprites[first:end, 4:4+((height+15)//16)*2:2] >> 8
        body=0x80 if side==1 else 0xa0
        score = np.count_nonzero((active >= body) & (active < body+4))
        chains.append((int(first), int(end), horizontal >> 7, (- (vertical >> 7)) & 511,
                       (zoom & 255)+1, height, score))
    def primary(c,actor):
        shape=word(actor,0x5e)
        return bool(c[-1]) and c[1]-c[0]==(shape>>8)+1 and c[5]==((shape&255)+1)*16
    root = max(chains, key=lambda c: (primary(c,actor),c[-1]))
    original=actor
    if not root[-1] and fallback is not None:
        actor=fallback
        root=max(chains,key=lambda c:np.count_nonzero((sprites[c[0]:c[1],4::2]>>8>=0xa0)&(sprites[c[0]:c[1],4::2]>>8<0xa4)))
    elif not root[-1]:
        raise ValueError("No original actor origin in effect snapshot")
    lo, hi, x, y, zoom, _, _ = root
    native = [(a,b,round((((cx-x+256)&511)-256)*256/zoom),
               round((((cy-y+256)&511)-256)*256/zoom),height)
              for a,b,cx,cy,_,height,_ in chains]
    face = bool(actor[0xf] & 2)
    pivot = word(actor,0x64,True)+(hi-lo)*16 if face else -word(actor,0x64,True)
    floor = word(actor,0x66,True)+word(actor,0x32,True)
    pivot+=word(original,0x2e,True)-word(actor,0x2e,True)
    # Center the native canvas on the actor's ground plane. During No
    # Contest Haohmaru can rise more than 256 pixels; unwrap the victim and
    # blood around the floor rather than around the airborne attacker.
    normalized=[]
    for first,end,dx,dy,height in native:
        banks=sprites[first:end,4::2]>>8
        if np.any(((banks>=0xa0)&(banks<0xa4))|(banks==0x30)):
            dy+=512*round((floor-80-dy)/512)
        normalized.append((first,end,dx+100-pivot,dy+100-floor,height))
    return normalized,100,100


def artwork(images, bbox, pivot, floor, face, height=0, effect=True):
    left, top, right, bottom = bbox
    if effect:
        # Clip an oversized effect at native scale, as the arcade viewport
        # does. Never shrink a sprite to make a frame fit the effect layer.
        if right-left>320:
            left=max(left,round(96+pivot-160));right=min(right,left+320)
        bottom=min(bottom,top+239)
        bbox=(left,top,right,bottom)
    scaled_width=max(1,round((right-left)/2))
    scaled_rows=max(1,round((bottom-top)*15/28))
    width=max(8,(scaled_width+1)&~1)
    rows=max(8,scaled_rows)
    if width > 160 or rows > 128:
        raise ValueError(f"Arcade effect exceeds the viewport: {width}x{rows}")
    colors = []
    for image in images:
        pixels=image.crop(bbox).resize((scaled_width,scaled_rows),Image.Resampling.NEAREST)
        part=Image.new('RGBA',(width,rows));part.paste(pixels,(0,0))
        if face:part=part.transpose(Image.Transpose.FLIP_LEFT_RIGHT)
        colors.append(np.asarray(part))
    dx = round((left-96-pivot)/2+width/2) * (-1 if face else 1)
    dy = round(((top if effect else bottom)-160-floor+(height if effect else 0))*15/28)
    if not effect:dy+=rows-scaled_rows
    if not -128 <= dx <= 127 or not -256 <= dy <= 255:
        raise ValueError(f"Arcade effect origin exceeds signed metadata: {dx},{dy}, box={bbox}, pivot={pivot}, floor={floor}, height={height}")
    return ((width,rows),0 if effect else dx,0 if effect else dy,tuple(colors)),dx,dy


def add_art(exporter, art):
    size,x,y,colors=art
    key=(size,x,y,*(rgba.tobytes() for rgba in colors))
    if key not in exporter.art_ids:
        exporter.art_ids[key]=len(exporter.art);exporter.art.append(art)
    return exporter.art_ids[key]


def descriptor(pose, dx, dy, sound=0):
    if pose>=32768:raise ValueError('Effect pose exceeds tagged index range')
    # Flagged offsets reach a whole screen: -256..-129 store +256, 128..255 store -256.
    if dy < -128:pose|=0x8000;dy+=256
    elif dy > 127:pose|=0x8000;dy-=256
    return struct.pack('<HbbB',pose,dx,dy,sound)


def effect(exporter, raw, actor, fallback=None, palettes=FX_PALETTES):
    native,pivot,floor=scene(exporter.neo,raw,actor,fallback)
    image=exporter.neo.render(raw,transparent=True,overscan=True,native_chains=native,
                              include_palettes=palettes)
    image.paste((0,0,0,0),(0,400,512,512))
    bbox=image.getbbox()
    if not bbox:return b"\xff\xff\0\0\0"
    art,dx,dy=artwork((image,image),bbox,pivot,floor,bool(actor[0xf]&2),word(actor,0x32))
    return descriptor(add_art(exporter,art),dx,dy)


def attach_visuals(exporter, directory, cases):
    """Associate each original animation field with its contemporaneous LSPC effect."""
    result={}
    data=(directory/'visual.bin').read_bytes()
    for pos in range(0,len(data),262):
        case,tick,snapshot=struct.unpack_from('<3H',data,pos)
        actor=data[pos+6:pos+262]
        if snapshot:
            result[(case,tick)]=(directory/f'visual-{case:02d}-{snapshot:03d}.bin',actor)
    for case,rows in cases.items():
        for tick,_,actor,victim in rows:
            if (case,tick) in result:
                exporter.field_visuals[id(actor)]=(*result[(case,tick)],victim)


def components(image):
    """Separate detached body pieces without changing the captured pixels."""
    pixels=np.asarray(image);mask=pixels[:,:,3]!=0;seen=np.zeros(mask.shape,dtype=bool);parts=[]
    for yy,xx in zip(*np.nonzero(mask)):
        if seen[yy,xx]:continue
        todo=deque([(int(xx),int(yy))]);seen[yy,xx]=True;points=[]
        while todo:
            x,y=todo.popleft();points.append((x,y))
            for dy in (-1,0,1):
                for dx in (-1,0,1):
                    a,b=x+dx,y+dy
                    if 0<=b<mask.shape[0] and 0<=a<mask.shape[1] and mask[b,a] and not seen[b,a]:
                        seen[b,a]=True;todo.append((a,b))
        if len(points)>3:parts.append(points)
    return parts


def finish_render_key(raw,native,pivot,execution):
    """Identify the victim's exact visible strips, excluding the other actor."""
    sprites=raw[4096:].reshape(382,67);parts=[]
    for first,end,dx,dy,height in native:
        count=(height+15)//16
        tiles=sprites[first:end,3:3+count*2].copy().reshape(end-first,count,2)
        banks=tiles[:,:,1]>>8
        selected=(banks>=0xa0)&(banks<0xa4)
        if not execution:selected|=banks==0x30
        tiles[~selected]=0
        nonempty=np.flatnonzero(np.any(tiles!=0,axis=(1,2)))
        if not len(nonempty):continue
        lo,hi=int(nonempty[0]),int(nonempty[-1])+1
        parts.append((dx+lo*16+100-pivot,dy,height,int(sprites[first,1]&63),tiles[lo:hi].tobytes()))
    palette=raw[0x800:0x840].tobytes()+raw[0xa00:0xa40].tobytes()
    if not execution:palette+=raw[0x300:0x310].tobytes()
    return palette,tuple(parts)


def _finishing_clip(exporter, directory, out, name, start=None, end=None, side=2, execution=False):
    from samsho4_combat import trace
    rows=trace(directory,1)[1]
    death=next(new[0] for old,new in zip(rows,rows[1:]) if new[0]>700 and old[1]>0 and new[1]==0)
    win=end if end is not None else next(t for t,_,a,_ in rows if t>death and action(a) in (0x8a,0x2eb))
    first=death if start is None else start
    origin=next(word(b,0x2e,True) for t,_,_,b in rows if t==death)
    frames=[]
    previous=None;anchor={};render_cache={};cache_verified=set();cache_hits=0
    baseline=np.fromfile(directory/'finish-0700.bin',dtype='<u2',count=4096) if execution else None
    for tick,_,attacker,victim in rows:
        if not first<=tick<win:continue
        # Snapshots are taken every second field. Retain each for two fields.
        snapshot=directory/f'finish-{tick+(tick&1):04d}.bin'
        if previous and snapshot==previous[0]:frames.append(previous[1]);continue
        raw=np.fromfile(snapshot,dtype='<u2')
        live=raw[(0x800 if side==1 else 0xa00):(0x840 if side==1 else 0xa40)].copy()
        raw[0x800:0x840]=exporter.palette_source[0x800:0x840]
        raw[0xa00:0xa40]=exporter.palette_source[0xa00:0xa40]
        if execution:
            source=baseline[(0x800 if side==1 else 0xa00):(0x840 if side==1 else 0xa40)]
            for bank in range(4):
                colors=live[bank*16:(bank+1)*16]
                solid_red=np.all(colors[1:]==0x4f00)
                for color in range(16):
                    index=bank*16+color
                    if live[index]!=source[index] and (not solid_red or side==2 and action(victim)==0x2db):
                        raw[0x800+index]=raw[0xa00+index]=live[index]
        if word(victim,0x1e)==13:
            raw[0x800:0x820]=exporter.neo.zankuro_palettes[:32]
            raw[0xa00:0xa20]=exporter.neo.zankuro_palettes[32:]
        native,pivot,floor=(execution_scene(exporter.neo,raw,attacker,anchor) if execution else scene(exporter.neo,raw,attacker))
        pivot+=origin-word(attacker,0x2e,True)
        # Rasterize in the fixed victim-origin canvas, so an invisible or
        # airborne attacker cannot wrap a stationary corpse off the canvas.
        native=[(lo,hi,dx+100-pivot,dy,height) for lo,hi,dx,dy,height in native]
        pivot=100
        render_key=finish_render_key(raw,native,pivot,execution) if side==2 else None
        if render_key is not None and render_key in cache_verified:
            frame=render_cache[render_key];frames.append(frame);previous=(snapshot,frame);cache_hits+=1
            continue
        images=[exporter.neo.render(raw,fighter=True,side=side,alternate=alt,overscan=True,native_chains=native)
                for alt in (False,True)]
        def viewport(image):
            left=max(0,min(512,round(96+pivot-160)))
            right=max(left,min(512,round(96+pivot+160)))
            image.paste((0,0,0,0),(0,0,left,512))
            image.paste((0,0,0,0),(right,0,512,512))
            image.paste((0,0,0,0),(0,400,512,512))
            return image
        images=[viewport(image) for image in images]
        # The LSPC wraps vertical coordinates at 512. Strips entering from
        # the lower seam are offscreen; they are not detached corpse pieces.
        for image in images:
            image.paste((0,0,0,0),(0,400,512,512))
        parts=components(images[0])
        # A piece at the original floor remains the primary actor. Detached
        # upper pieces use the existing second effect layer.
        bottom=max(parts,key=lambda p:max(y for x,y in p),default=[])
        lowest=max((max(y for x,y in p) for p in parts),default=0)
        lower_parts=[p for p in parts if max(y for x,y in p)>=lowest-8]
        lower_points=[point for part in lower_parts for point in part]
        upper_points=[point for part in parts if all(part is not p for p in lower_parts) for point in part]
        if side==1:
            lower_points=[point for part in parts for point in part];upper_points=[]
        if upper_points and min(y for x,y in lower_points)-max(y for x,y in upper_points)<3 and max(y for x,y in lower_points)-min(y for x,y in upper_points)<239:
            lower_points=[point for part in parts for point in part];upper_points=[]
        def isolate(points):
            mask=np.zeros((512,512),dtype=bool)
            for x,y in points:mask[y,x]=True
            selected=[]
            for image in images:
                rgba=np.asarray(image).copy();rgba[~mask]=0;selected.append(Image.fromarray(rgba))
            return selected
        lower=isolate(lower_points);bbox=lower[0].getbbox()
        if bbox:
            art,_,_=artwork(lower,bbox,pivot,floor,side==2,effect=False)
        else:
            blank=np.zeros((8,8,4),dtype=np.uint8);art=((8,8),0,0,(blank,blank))
        lift=max(0,min(255,round(-art[2]*28/15)))
        shift=(lift*15+14)//28
        art=(art[0],art[1],art[2]+shift,art[3])
        pose=add_art(exporter,art)
        upper=b'\xff\xff\0\0\0'
        if upper_points:
            top=isolate(upper_points);bbox=top[0].getbbox()
            art,dx,dy=artwork(top,bbox,pivot,floor,side==2)
            dy+=shift
            upper=descriptor(add_art(exporter,art),dx,dy)
        # Blood uses its original shared palette, independent of costumes.
        blood=exporter.neo.render(raw,transparent=True,overscan=True,native_chains=native,include_palettes=(set() if execution and side==2 else {0x30,*range(0x84,0xa0),*range(0xa4,0xc0)} if execution else {0x30} if side==2 else FX_PALETTES-{0x30}))
        blood=viewport(blood)
        bbox=blood.getbbox();spray=b'\xff\xff\0\0\0'
        if bbox:
            art,dx,dy=artwork((blood,blood),bbox,pivot,floor,side==2)
            dy+=shift
            spray=descriptor(add_art(exporter,art),dx,dy)
        frame=struct.pack('<BHBbB',1,pose,lift,0,0x20)+bytes(25)+(upper+spray if side==2 else spray+b'\xff\xff\0\0\0')
        frames.append(frame);previous=(snapshot,frame)
        if render_key is not None:
            if render_key in render_cache:
                if render_cache[render_key]!=frame:raise ValueError(f'Victim strip cache changed rendered pixels: {directory}/{tick}')
                cache_verified.add(render_key)
            render_cache[render_key]=frame
    if side==2 and not execution:
        from samsho4_sound import samples
        bounces={event[0] for event in samples(directory/'sound.txt',10000)[1] if event[1]==0xdf}
        for index,record in enumerate(frames):
            if first+index in bounces:
                record=bytearray(record);record[5]|=128;frames[index]=bytes(record)
    sheet=Image.new('RGBA',(160*4,128*2),(32,40,48,255))
    for panel,index in enumerate(np.linspace(0,len(frames)-1,8,dtype=int)):
        record=frames[index];pose=struct.unpack_from('<H',record,1)[0]
        lift=(record[3]*15+14)//28
        size,dx,dy,variants=exporter.art[pose]
        rgba=Image.fromarray(variants[0])
        if side==2:rgba=rgba.transpose(Image.Transpose.FLIP_LEFT_RIGHT)
        canvas=Image.new('RGBA',(160,128),(32,40,48,255))
        canvas.alpha_composite(rgba,(round(80-size[0]/2+(-dx if side==2 else dx)),113-size[1]+dy-lift))
        for offset in (31,36):
            fx,x,y,_=struct.unpack_from('<HbbB',record,offset)
            if fx==65535:continue
            if fx&32768:fx&=32767;y+=256 if y<0 else -256
            size,_,_,variants=exporter.art[fx];rgba=Image.fromarray(variants[0])
            if side==2:rgba=rgba.transpose(Image.Transpose.FLIP_LEFT_RIGHT)
            canvas.alpha_composite(rgba,(round(80-size[0]/2+(-x if side==2 else x)),113+y-lift))
        sheet.alpha_composite(canvas,((panel%4)*160,(panel//4)*128))
    sheet.save(out/f'finish-preview-{name}-{side}-{first}.png')
    return exporter.add_records(frames),dict(death=death,win=win,state=hex(action(next(b for t,_,_,b in rows if t==death))),fields=len(frames),render_cache_hits=cache_hits,render_cache_verified=len(cache_verified))


def finishing_clip(exporter, directory, out, name, start=None, end=None, side=2, execution=False):
    # Cache the expensive LSPC extraction independently of global pose IDs.
    import hashlib,pickle,inspect,os
    from types import SimpleNamespace
    key=hashlib.sha256(''.join(inspect.getsource(f) for f in (scene,execution_scene,finish_render_key,artwork,descriptor,components,_finishing_clip)).encode()+exporter.palette_source.tobytes()+
                       (directory/'combat.bin').read_bytes()+str((start,end,side,execution)).encode()).hexdigest()
    cache=directory/f'export-{key}.pkl'
    cached=None
    if cache.exists():
        try:cached=pickle.loads(cache.read_bytes())
        except (EOFError,pickle.UnpicklingError):pass
    if cached is not None:
        art,records,report=cached
    else:
        local=SimpleNamespace(neo=exporter.neo,palette_source=exporter.palette_source,art=[],art_ids={})
        records=[]
        def retain(frames): records.extend(frames);return 0
        local.add_records=retain
        _,report=_finishing_clip(local,directory,out,name,start,end,side,execution)
        art=local.art
        temporary=cache.with_name(cache.name+f'.{os.getpid()}.tmp')
        temporary.write_bytes(pickle.dumps((art,records,report)));temporary.replace(cache)
    poses=[add_art(exporter,(entry[0],0,entry[2],entry[3]) if execution and side==1 else entry) for entry in art]
    converted=[]
    for record in records:
        record=bytearray(record)
        local_pose=struct.unpack_from('<H',record,1)[0]
        if execution and side==1:struct.pack_into('b',record,4,art[local_pose][1])
        struct.pack_into('<H',record,1,poses[local_pose])
        for offset in (31,36):
            pose=struct.unpack_from('<H',record,offset)[0]
            if pose!=65535:struct.pack_into('<H',record,offset,poses[pose&32767]|(pose&32768))
        converted.append(bytes(record))
    if execution and side==1:
        from samsho4_combat import trace
        rows=trace(directory,1)[1]
        death=next(n for o,n in zip(rows,rows[1:]) if n[0]>700 and o[1]>0 and n[1]==0)
        last=next(a for t,_,a,b in rows if t==report['win']-1)
        ending=round((word(last,0x2e,True)-word(death[3],0x2e,True))/2)
        if not -128<=ending<=127:raise ValueError('Execution ending exceeds its arena displacement')
        record=bytearray(converted[-1]);struct.pack_into('b',record,38,ending)
        if last[0xf]&2:record[5]|=64
        converted[-1]=bytes(record)
    return exporter.add_records(converted),report


def execution_scene(neo,raw,actor,anchor):
    """Keep the arcade camera basis while an execution hides its attacker."""
    sprites=raw[4096:].reshape(382,67);roots=np.flatnonzero((sprites[:,1]&64)==0);chains=[]
    for first,end in zip(roots,(*roots[1:],382)):
        zoom,vertical,horizontal=map(int,sprites[first,:3])
        if first<111 or not vertical&63 or vertical==0x5555:continue
        height=neo.native_height(zoom,vertical&63)
        banks=sprites[first:end,4:4+((height+15)//16)*2:2]>>8
        score=np.count_nonzero((banks>=0x80)&(banks<0x84))
        chains.append((int(first),int(end),horizontal>>7,(-(vertical>>7))&511,(zoom&255)+1,height,score))
    root=max(chains,key=lambda c:c[-1],default=None)
    missing=root is None or not root[-1]
    if not missing:
        lo,hi,x,y,zoom,_,_=root
        pivot=word(actor,0x64,True)+(hi-lo)*16 if actor[0xf]&2 else -word(actor,0x64,True)
        floor=word(actor,0x66,True)+word(actor,0x32,True)
        anchor.update(x=x,y=y,zoom=zoom,pivot=pivot,floor=floor,actor_x=word(actor,0x2e,True))
    else:
        if not anchor:raise ValueError('Execution begins without an arcade actor origin')
        x,y,zoom=anchor['x'],anchor['y'],anchor['zoom']
        pivot=anchor['pivot']+word(actor,0x2e,True)-anchor['actor_x'];floor=anchor['floor']
        if zoom!=256:raise ValueError('Hidden execution actor has an unverified zoomed camera')
    native=[]
    for first,end,cx,cy,_,height,_ in chains:
        dx=round((((cx-x+256)&511)-256)*256/zoom)
        dy=round((((cy-y+256)&511)-256)*256/zoom)
        banks=sprites[first:end,4::2]>>8
        if missing or np.any(((banks>=0xa0)&(banks<0xa4))|(banks==0x30)):
            dy+=512*round((floor-80-dy)/512)
        native.append((first,end,dx+100-pivot,dy+100-floor,height))
    return native,100,100
