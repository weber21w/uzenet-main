"""Read-only comparison of numbered track PNGs against the shipped flash tiles."""
from pathlib import Path
import json, re
import numpy as np
from PIL import Image, ImageDraw
R=Path(__file__).resolve().parents[1]
OUT=R/'assets/track_comparison'
OUT.mkdir(exist_ok=True)
s=(R/'assets/track_assets.c').read_text().split('rcproam_track_tiles',1)[1].split('{',1)[1].split('#include',1)[0]
tiles=np.array([int(v,16) for v in re.findall(r'0x([0-9a-fA-F]{2})',s)],np.uint8).reshape(-1,64)[:195]
def rgb(a):
    a=a.astype(np.int32)
    return np.stack(((a&7)*255//7,((a>>3)&7)*255//7,(a>>6)*255//3),-1)
flash=rgb(tiles)
exact={bytes(t):i for i,t in enumerate(tiles)}
def pattern(tile):
    labels={}
    return bytes(labels.setdefault(int(v),len(labels)) for v in tile)
patterns={}
for i,tile in enumerate(tiles): patterns.setdefault(pattern(tile),[]).append(i)
def raw_patterns(image):
    a=np.asarray(image).astype(np.int32)
    codes=(a[:,:,0]<<16)|(a[:,:,1]<<8)|a[:,:,2]
    cells=codes.reshape(128,8,128,8).transpose(0,2,1,3).reshape(-1,64)
    counts={}
    for tile in cells:
        key=pattern(tile); counts[key]=counts.get(key,0)+1
    return counts
reference_patterns=raw_patterns(Image.open(R/'assets/track_source1.png').convert('RGB'))
overview=Image.new('RGB',(7*256,280)); draw=ImageDraw.Draw(overview)
report=[]; samples=[]
for track in range(1,8):
    path=R/'assets'/f'track_source{track}.png'
    image=Image.open(path).convert('RGB'); assert image.size==(1024,1024)
    source_patterns=raw_patterns(image)
    new_shapes={p:n for p,n in source_patterns.items() if p not in reference_patterns}
    overview.paste(image.resize((256,256)),((track-1)*256,0))
    draw.text(((track-1)*256+4,260),f'TRACK {track}',fill='white')
    a=np.asarray(image).astype(np.int32)
    quant=((np.rint(a[:,:,2]*3/255).astype(int)<<6)|(np.rint(a[:,:,1]*7/255).astype(int)<<3)|np.rint(a[:,:,0]*7/255).astype(int)).astype(np.uint8)
    cells=quant.reshape(128,8,128,8).transpose(0,2,1,3).reshape(-1,64)
    unique,counts=np.unique(cells,axis=0,return_counts=True)
    # Infer one consistent palette conversion from matching pixel patterns.
    # This avoids replacing a textured road tile with a flat tile just because
    # the latter's RGB values happen to be closer before palette normalization.
    votes=np.zeros((256,256),np.int64)
    pattern_cells=0
    for tile,count in zip(unique,counts):
        candidates=patterns.get(pattern(tile),[])
        if not candidates: continue
        pattern_cells+=int(count)
        scores=np.mean((flash[candidates]-rgb(tile))**2,axis=(1,2))
        target=tiles[candidates[int(scores.argmin())]]
        np.add.at(votes,(tile.astype(int),target.astype(int)),int(count))
    palette=np.arange(256,dtype=np.uint8)
    for color in np.unique(cells):
        if votes[color].max(): palette[color]=votes[color].argmax()
    converted=palette[cells]
    normalized_unique,normalized_counts=np.unique(converted,axis=0,return_counts=True)
    residual=[(t,int(n)) for t,n in zip(normalized_unique,normalized_counts) if bytes(t) not in exact]
    changes=[]; mapped={}
    for tile,count in zip(unique,counts):
        key=bytes(tile)
        if key in exact: mapped[key]=exact[key]; continue
        distance=np.mean((flash-rgb(tile))**2,axis=(1,2))
        best=int(distance.argmin()); ranked=np.argsort(distance)
        error=float(np.sqrt(distance[best])); changed=int(np.count_nonzero(tile!=tiles[best]))
        changes.append(dict(existing_tile=best,cells=int(count),changed_pixels=changed,rgb_rmse=round(error,2),second_best=int(ranked[1])))
        mapped[key]=best
        samples.append((track,int(count),error,tile.copy(),tiles[best].copy(),best))
    remapped=np.array([mapped[bytes(t)] for t in cells]).reshape(128,128)
    normalized=rgb(tiles[remapped]).reshape(128,128,8,8,3).transpose(0,2,1,3,4).reshape(1024,1024,3).astype(np.uint8)
    Image.fromarray(normalized).save(OUT/f'track{track}_nearest_preview.png')
    result=dict(track=track,unique_tiles=len(unique),unmatched_unique=len(changes),unmatched_cells=sum(c['cells'] for c in changes),
                worst_rgb_rmse=max((c['rgb_rmse'] for c in changes),default=0),differences=sorted(changes,key=lambda c:-c['cells']),
                pattern_match_cells=pattern_cells,palette_conversion={str(int(c)):int(palette[c]) for c in np.unique(cells)},
                after_palette_unmatched_unique=len(residual),after_palette_unmatched_cells=sum(n for _,n in residual))
    result['raw_new_patterns']=len(new_shapes)
    result['raw_new_pattern_cells']=sum(new_shapes.values())
    geometry_map=[]
    geometry_lookup={}
    for tile in normalized_unique:
        key=bytes(tile)
        geometry_lookup[key]=exact[key] if key in exact else int(np.mean((flash-rgb(tile))**2,axis=(1,2)).argmin())
    for tile in converted: geometry_map.append(geometry_lookup[bytes(tile)])
    geometry_map=np.array(geometry_map).reshape(128,128)
    preview=rgb(tiles[geometry_map]).reshape(128,128,8,8,3).transpose(0,2,1,3,4).reshape(1024,1024,3).astype(np.uint8)
    Image.fromarray(preview).save(OUT/f'track{track}_palette_then_nearest_preview.png')
    report.append(result)
    print(f"Track {track}: {len(unique)} unique, {len(changes)} unmatched, {result['unmatched_cells']} / 16384 cells, worst RGB RMSE {result['worst_rgb_rmse']}")
    print(f"  Palette-normalized: {len(residual)} unmatched patterns, {result['after_palette_unmatched_cells']} cells; identical pattern coverage {pattern_cells}/16384")
    print(f"  Before DAC quantization: {len(new_shapes)} new pixel patterns, {sum(new_shapes.values())} cells")
overview.save(OUT/'tracks_1_to_7.png')
# Include every unmatched pattern once. Each row has source / nearest existing.
samples.sort(key=lambda t:(t[0],-t[1]))
sheet=Image.new('RGB',(720,max(1,(len(samples)+3)//4)*86),(32,32,32)); draw=ImageDraw.Draw(sheet)
for i,(track,count,error,source,target,best) in enumerate(samples):
    x=(i%4)*180; y=(i//4)*86
    for offset,tile in [(0,source),(68,target)]:
        pic=Image.fromarray(rgb(tile).reshape(8,8,3).astype(np.uint8)).resize((64,64),Image.Resampling.NEAREST)
        sheet.paste(pic,(x+offset,y))
    draw.text((x,y+66),f'T{track} n{count} -> {best} e{error:.0f}',fill='white')
sheet.save(OUT/'tile_differences.png')
(OUT/'report.json').write_text(json.dumps(dict(flash_tiles=195,tracks=report),indent=2)+'\n')
print('Diagnostic previews only: sources, catalog, collision surfaces and flash artwork are unchanged.')
