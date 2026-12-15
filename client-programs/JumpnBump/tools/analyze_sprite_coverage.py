"""Offline destination-cell counts; does not modify assets or the ROM."""
from pathlib import Path
import itertools,json,re
root=Path(__file__).resolve().parents[1]
source=(root/'data/mode18_sprites.inc').read_text()
body=source.split('jnb_m18_player_masks[',1)[1].split('{',1)[1].split('}',1)[0]
data=bytes(int(v,16) for v in re.findall(r'0x([0-9a-fA-F]{2})',body))
assert len(data)==9*32
def cells(rects,ax,ay):
    return {(tx,ty) for x,y,w,h in rects
            for tx in range((ax+x)//8,(ax+x+w-1)//8+1)
            for ty in range((ay+y)//8,(ay+y+h-1)//8+1)}
def counts(rects):
    return [len(cells(rects,x,y)) for y in range(8) for x in range(8)]
def stats(values):return {'minimum':min(values),'maximum':max(values),'mean':sum(values)/len(values)}
frames=[]
for image in range(9):
    mask=data[image*32:(image+1)*32]
    opaque={(x,y) for y in range(16) for x in range(16) if mask[y*2+x//8]&(128>>(x%8))}
    x0=min(x for x,y in opaque);x1=max(x for x,y in opaque)
    y0=min(y for x,y in opaque);y1=max(y for x,y in opaque)
    inward=[];options=[]
    for qy in (0,8):
        for qx in (0,8):
            piece={(x-qx,y-qy) for x,y in opaque if qx<=x<qx+8 and qy<=y<qy+8}
            if not piece:continue
            a=min(x for x,y in piece);b=max(x for x,y in piece)
            c=min(y for x,y in piece);d=max(y for x,y in piece)
            dx= -a if qx==0 else 7-b;dy= -c if qy==0 else 7-d
            inward.append((qx-dx,qy-dy,8,8))
            alternatives=set()
            for sx in (-a,7-b):
                for sy in (-c,7-d):
                    rect=(qx-sx,qy-sy,8,8);alternatives.add(rect)
                    assert all(0<=x+sx<8 and 0<=y+sy<8 for x,y in piece)
                    # Moving source pixels and compensating the origin must
                    # preserve every visible pixel, including clipped padding.
                    assert {(qx-sx+x+sx,qy-sy+y+sy) for x,y in piece}=={(qx+x,qy+y) for x,y in piece}
            options.append(sorted(alternatives))
    candidates=[(counts(rects),rects) for rects in itertools.product(*options)]
    best,rects=min(candidates,key=lambda item:(max(item[0]),sum(item[0])))
    exact=[len({((ax+x)//8,(ay+y)//8) for x,y in opaque}) for ay in range(8) for ax in range(8)]
    frames.append({'image':image,'opaque_pixels':len(opaque),'bounds':[x0,y0,x1-x0+1,y1-y0+1],
        'full_rectangle':stats(counts([(0,0,16,16)])),
        'whole_crop':stats(counts([(x0,y0,x1-x0+1,y1-y0+1)])),
        'inward_pieces':stats(counts(inward)),'inward_rectangles':inward,
        'best_fixed_corner_packing':stats(best),'best_rectangles':rects,
        'exact_mask_cells':stats(exact)})
cases=[]
case28=json.loads((root/'tests/render_deadline_worst28.json').read_text())
online=json.loads((root/'tests/render_deadline_network30.json').read_text())
inputs=[('saved_local',case28['camera'],[(s['x'],s['y'],s['image'],s['flip_x']) for s in case28['sprites']])]
inputs += [(mode,online[mode]['camera'],online[mode]['sprites']) for mode in ('host','client')]
for name,(cx,cy),sprites in inputs:
    combined={k:set() for k in ('full_rectangle','whole_crop','inward_pieces','exact_mask_cells')}
    for x,y,image,flip in sprites:
        f=frames[image];bx,by,bw,bh=f['bounds']
        shapes={'full_rectangle':[(0,0,16,16)],'whole_crop':[(bx,by,bw,bh)],'inward_pieces':f['inward_rectangles']}
        for key,rects in shapes.items():
            if flip:rects=[(16-rx-w,ry,w,h) for rx,ry,w,h in rects]
            combined[key].update(cells(rects,cx+x,cy+y))
        mask=data[image*32:(image+1)*32]
        combined['exact_mask_cells'].update(((cx+x+(15-rx if flip else rx))//8,(cy+y+ry)//8)
            for ry in range(16) for rx in range(16) if mask[ry*2+rx//8]&(128>>(rx%8)))
    cases.append({'name':name,**{k:len(v) for k,v in combined.items()}})
report={'phase_count_per_frame':64,'scope':'Single fully visible rabbit, no foreground occlusion; exact destination-cell unions. Fixed corner packing minimizes worst count then mean over all phases. No AVR timing claim.', 'frames':frames,'saved_cases':cases}
out=root/'tests/build/sprite-coverage-analysis.json';out.write_text(json.dumps(report,indent=2)+'\n')
for f in frames:
    print(f['image'], 'bounds',f['bounds'],
          *[f"{k}: max={f[k]['maximum']} mean={f[k]['mean']:.3f}" for k in ('full_rectangle','whole_crop','inward_pieces','best_fixed_corner_packing','exact_mask_cells')])
for case in cases:print(case)
