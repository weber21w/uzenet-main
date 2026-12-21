"""Measure observed poses; all timing figures are analytical, not AVR benchmarks."""
import hashlib,json,math,zlib
from collections import Counter
from pathlib import Path
import numpy as np
from PIL import Image,ImageDraw
from graphics import sprites,screen,snapshot,background

ROOT=Path(__file__).resolve().parents[1]
OUT=ROOT/'build/extracted';OUT.mkdir(exist_ok=True)

def packed(a):
    a=np.asarray(a,dtype=np.uint8).reshape(-1)
    if len(a)%2:a=np.r_[a,0]
    return bytes((a[::2]<<4)|a[1::2])

def rgb332(p):
    p=p.astype(np.uint16)
    return ((p[:,0]*7+127)//255)|(((p[:,1]*7+127)//255)<<3)|(((p[:,2]*3+127)//255)<<6)

def measure(name):
    folder=OUT/name;folder.mkdir(exist_ok=True)
    poses={};timeline=[];tiles={};palette_sets=set();rgb_colors=set();quant_colors=set();previous=None;source_tiles=set()
    for path in sorted((ROOT/'build'/name).glob('*.json')):
        frame=int(path.stem)
        if frame<2400:continue
        base=path.with_suffix('');ss,p=sprites(base)
        ss=[s for s in ss if s['palette']==6]
        canvas=np.zeros((256,256),dtype=np.uint8)
        for s in reversed(ss):
            x,y=s['x'],s['y'];a=s['pixels'];h,w=a.shape
            x0,y0=max(0,x),max(0,y);x1,y1=min(256,x+w),min(256,y+h)
            if x1<=x0 or y1<=y0:continue
            a=a[y0-y:y1-y,x0-x:x1-x];dest=canvas[y0:y1,x0:x1];mask=a!=0;dest[mask]=a[mask]
        yy,xx=np.where(canvas!=0)
        if not len(xx):continue
        x,y=int(xx.min()),int(yy.min());a=canvas[y:yy.max()+1,x:xx.max()+1].copy();h,w=a.shape
        pal=p[224:240];used=np.unique(a[a!=0]);palette_sets.add(bytes(pal));rgb_colors.update(tuple(c) for c in pal[used]);quant_colors.update(int(c) for c in rgb332(pal)[used])
        key=(h,w,a.tobytes(),bytes(pal))
        if key not in poses:
            idx=len(poses);img=np.concatenate([pal[a],((a!=0)*255).astype(np.uint8)[...,None]],axis=-1)
            Image.fromarray(img).save(folder/f'pose-{idx:03}.png')
            raw=packed(a);(folder/f'pose-{idx:03}.4bpp').write_bytes(raw)
            span_bytes=2*(h+1);runs=0
            for row in a:
                xs=np.where(row!=0)[0]
                if len(xs):
                    chunks=np.split(xs,np.where(np.diff(xs)>1)[0]+1)
                    span_bytes+=sum(2+(len(c)+1)//2 for c in chunks);runs+=len(chunks)
            tile_ids=[]
            padded=np.pad(a,((0,(-h)%8),(0,(-w)%8)))
            for ty in range(0,padded.shape[0],8):
                for tx in range(0,padded.shape[1],8):
                    b=packed(padded[ty:ty+8,tx:tx+8]);tiles.setdefault(b,len(tiles));tile_ids.append(tiles[b])
            poses[key]=dict(id=idx,frame=frame,scenario=(frame-2400)//150,width=w,height=h,opaque=int((a!=0).sum()),raw_bytes=len(raw),span_bytes=span_bytes,runs=runs,tile_ids=tile_ids,max_row_opaque=int((a!=0).sum(axis=1).max()),colors=len(used),palette=pal.tolist(),x=x,y=y)
        pose=poses[key]
        if previous!=pose['id']:timeline.append(dict(frame=frame,scenario=(frame-2400)//150,pose=pose['id'],x=x,y=y));previous=pose['id']
    ps=list(poses.values());(folder/'poses.json').write_text(json.dumps(ps,indent=2));(folder/'timeline.json').write_text(json.dumps(timeline,indent=2))
    (folder/'tiles.4bpp').write_bytes(b''.join(tiles))
    thumb=Image.new('RGB',(800,math.ceil(len(ps)/10)*112),(34,37,43));draw=ImageDraw.Draw(thumb)
    for i,r in enumerate(ps):
        im=Image.open(folder/f'pose-{i:03}.png');im.thumbnail((78,92));tx=(i%10)*80+(80-im.width)//2;ty=(i//10)*112;thumb.paste(im,(tx,ty+12),im);draw.text(((i%10)*80+3,ty+99),f'{i}: {r["width"]}x{r["height"]}',fill='white')
    thumb.save(folder/'contact-sheet.png')
    summary=dict(frames=7500,observed_frames=sum(1 for f in (ROOT/'build'/name).glob('*.json') if int(f.stem)>=2400),unique_poses=len(ps),raw_pose_bytes=sum(r['raw_bytes'] for r in ps),span_pose_bytes=sum(r['span_bytes'] for r in ps),unique_tiles=len(tiles),tile_bytes=len(tiles)*32,tile_map_bytes=sum(len(r['tile_ids'])*2+8 for r in ps),palette_variants=len(palette_sets),rgb_colors=len(rgb_colors),rgb332_colors=len(quant_colors),max_width=max(r['width'] for r in ps),max_height=max(r['height'] for r in ps),max_opaque=max(r['opaque'] for r in ps),max_row_opaque=max(r['max_row_opaque'] for r in ps),max_bbox_bytes=max(r['raw_bytes'] for r in ps),max_pose_colors=max(r['colors'] for r in ps),rgb332_values=sorted(quant_colors))
    (folder/'summary.json').write_text(json.dumps(summary,indent=2));print(name,json.dumps(summary),flush=True)
    return summary

def stage():
    base=ROOT/'build/ryu/002400';m,v,p=snapshot(base);folder=OUT/'stage';folder.mkdir(exist_ok=True)
    screen(base).save(folder/'reference.png');maps=[];alltiles=set();colors=set();counts=[]
    for bg in range(3):
        a,img=background(base,bg);img.save(folder/f'bg{bg+1}.png');maps.append(a)
        b=m['bg'][bg];cols=64 if b['size']&1 else 32;rows=64 if b['size']&2 else 32;size=cols*rows*2;addr=b['map']*2
        raw=v[addr:addr+size];(folder/f'bg{bg+1}.tilemap').write_bytes(raw)
        refs=np.frombuffer(raw,dtype='<u2')&1023;bpp=2 if bg==2 else 4
        bank={v[(b['tiles']*2+int(t)*8*bpp)&65535:((b['tiles']*2+int(t)*8*bpp)&65535)+8*bpp] for t in refs}
        alltiles.update(bank);colors.update(tuple(c) for c in p[np.unique(a)]);counts.append(dict(layer=bg+1,width=a.shape[1],height=a.shape[0],bpp=bpp,map_bytes=size,unique_tiles=len(bank),tile_bytes=sum(map(len,bank))))
    (folder/'vram.bin').write_bytes(v);(folder/'palette.rgb').write_bytes(p.tobytes());(folder/'registers.json').write_text(json.dumps(m,indent=2))
    summary=dict(layers=counts,deduplicated_tile_bytes=sum(map(len,alltiles)),map_bytes=sum(c['map_bytes'] for c in counts),palette_bytes=512,rgb_colors=len(colors),rgb332_colors=len(set(map(int,rgb332(np.array(list(colors)))))),snapshot_only=True)
    (folder/'summary.json').write_text(json.dumps(summary,indent=2));print('stage',json.dumps(summary),flush=True);return summary

if __name__=='__main__':
    data={'ryu':measure('ryu'),'ken':measure('ken'),'stage':stage()}
    data['fighter_rgb332_union']=len(set(data['ryu']['rgb332_values'])|set(data['ken']['rgb332_values']))
    (OUT/'measurements.json').write_text(json.dumps(data,indent=2))
