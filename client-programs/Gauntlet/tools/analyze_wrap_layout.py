"""Geometry-only horizontal unfolding of a captured Gauntlet room.

This is not a progression solver: the permissive case treats every object cell
as passable, regardless of keys, switches, enemies, or boss state. It tests
whether even that superset of paths has a loop requiring horizontal wrapping.
No game assets or firmware are changed.
"""
from level_pack import read_level_pack
from collections import deque
from pathlib import Path
import argparse,csv,json

ROOT=Path(__file__).resolve().parents[1]

def explore(floor,start,cut=None):
    positions={start:start[0]};queue=deque([start]);conflicts=[]
    while queue:
        x,y=queue.popleft()
        for dx,dy in ((1,0),(-1,0),(0,1),(0,-1)):
            other=((x+dx)%32,y+dy)
            if dx and cut is not None and {x,other[0]}=={cut,(cut-1)%32}:continue
            if other not in floor:continue
            unwrapped=positions[x,y]+dx
            if other not in positions:
                positions[other]=unwrapped;queue.append(other)
            elif positions[other]!=unwrapped:
                conflicts.append([x,y,*other,unwrapped-positions[other]])
    return positions,conflicts

def components(floor):
    remaining=set(floor);result=[]
    while remaining:
        positions,conflicts=explore(floor,min(remaining))
        remaining.difference_update(positions)
        result.append(dict(cells=len(positions),winding=bool(conflicts),
            width_pixels=None if conflicts else (max(positions.values())-min(positions.values())+1)*16))
    return result

def winding_witness(floor,start):
    """Return a closed, actually traversable path with a nonzero winding."""
    positions={start:start[0]};parents={start:None};queue=deque([start])
    while queue:
        cell=queue.popleft();x,y=cell
        for dx,dy in ((1,0),(-1,0),(0,1),(0,-1)):
            other=((x+dx)%32,y+dy)
            if other not in floor:continue
            expected=positions[cell]+dx
            if other not in positions:
                positions[other]=expected;parents[other]=cell;queue.append(other)
            elif positions[other]!=expected:
                def ancestors(c):
                    path=[]
                    while c is not None:path.append(c);c=parents[c]
                    return path
                a,b=ancestors(cell),ancestors(other)
                common=next(c for c in a if c in b)
                path=list(reversed(a[:a.index(common)+1]))+b[:b.index(common)+1]
                assert path[0]==path[-1]
                winding=0
                for p,q in zip(path,path[1:]):
                    delta=((q[0]-p[0]+16)%32)-16
                    assert abs(delta)+abs(q[1]-p[1])==1
                    winding+=delta
                assert winding and winding%32==0
                return dict(horizontal_turns=winding//32,metatile_path=path)
    return None

def audit_all():
    """Audit every captured room, including components unreachable at entry.

    The permissive graph opens all object cells. Initial-floor witnesses are
    stronger evidence: they require no assumptions about object removal.
    Bitmap totals deliberately exclude wall padding and any expanded metadata,
    so a total above 128K is already a failure of the full-bitmap approach.
    """
    folder=ROOT/'build/wrap-layout';folder.mkdir(exist_ok=True)
    rows=[];details=[]
    panorama_bytes=130*480
    # Highest live byte is the end of the pause backup. Includes internal gaps;
    # keeps all existing region addresses and assets when replacing the raster.
    fixed_spi_span=130690-panorama_bytes
    for level in range(1,102):
        meta=json.loads((ROOT/f'default/level{level}.json').read_text())
        pack=read_level_pack((ROOT/f'default/LVL{level-1:03}.DAT'))
        offset=meta['regions']['LEVEL_BLOCKED'];start=tuple(v//2 for v in meta['player_start'])
        for y in range(30):
            for x in range(32):
                assert len({pack[offset+(y*2+j)*64+x*2+i] for i in (0,1) for j in (0,1)})==1
        floor={(x,y) for y in range(30) for x in range(32) if not pack[offset+y*128+x*2]}
        permissive=floor|{(o['x']//2,o['y']//2) for o in meta['objects']}
        initial,initial_conflicts=explore(floor,start)
        positions,conflicts=explore(permissive,start)
        groups=components(permissive)
        width=None if conflicts else (max(positions.values())-min(positions.values())+1)*16
        bitmap=None if width is None else ((width+3)//4+2)*480
        total=None if bitmap is None else fixed_spi_span+bitmap
        row=dict(level=level,entry_open_cells=len(initial),entry_open_winding=bool(initial_conflicts),
            permissive_entry_cells=len(positions),permissive_all_cells=len(permissive),
            components=len(groups),winding_components=sum(c['winding'] for c in groups),
            entry_width_pixels=width,largest_finite_component_pixels=max((c['width_pixels'] or 0 for c in groups),default=0),
            bitmap_bytes_without_wall_padding=bitmap,spi_total_with_existing_layout=total,
            fits_128k_full_bitmap=total is not None and total<=131072 and not any(c['winding'] for c in groups))
        rows.append(row)
        details.append(dict(**row,component_details=groups,
            initial_floor_winding_witness=winding_witness(floor,start),
            permissive_winding_witness=winding_witness(permissive,start)))
    finite=[r for r in rows if r['entry_width_pixels'] is not None]
    summary=dict(numbered_levels=100,demo_levels=1,existing_spi_high_water=130690,
        existing_panorama_bytes=panorama_bytes,unchanged_layout_span_excluding_panorama=fixed_spi_span,
        widest_finite_entry_component=max(finite,key=lambda r:r['entry_width_pixels']),
        levels_with_initial_open_floor_winding=[r['level'] for r in rows if r['entry_open_winding']],
        levels_with_permissive_winding=[r['level'] for r in rows if r['winding_components']],
        limitations=['All object cells are passable in the permissive graph; this is not a progression solver.',
            'Disconnected components are audited individually; their combined placement is not solved.',
            'Finite widths exclude wall padding. SPI estimates retain 480 rows and existing metadata/assets.',
            'A winding component has no finite unique unfolding; no width estimate is reported for it.'])
    (folder/'all-levels.json').write_text(json.dumps(dict(summary=summary,levels=details),indent=2)+'\n')
    with (folder/'all-levels.csv').open('w',newline='') as f:
        writer=csv.DictWriter(f,fieldnames=list(rows[0]));writer.writeheader();writer.writerows(rows)
    (folder/'audit.txt').write_text(
        'Gauntlet horizontal unfolding audit: 100 numbered levels plus the demo\n\n'
        'Largest finite entry component: level 34, 2016 pixels (without wall padding).\n'
        'Its bitmap alone requires 242880 bytes at the current 480-row height.\n'
        'Level 100: 656 pixels; bitmap 79680 bytes; unchanged-layout total 147970 bytes.\n'
        'Current SPI high-water mark: 130690 / 131072 bytes.\n\n'
        'Initial open-floor winding levels: '+', '.join(map(str,summary['levels_with_initial_open_floor_winding']))+'\n'
        'These have closed paths with nonzero horizontal winding before removing any objects.\n'
        'They cannot be uniquely unfolded into any finite rectangle while preserving connections.\n\n'
        'A mirrored viewport cache fits the existing panorama space, but the prototype missed\n'
        'the frame deadline under two-player load. It is preserved in build/scroll-cache-prototype.\n'
        'Production firmware was restored; no failed cache implementation is shipped.\n\n'
        +'\n'.join(summary['limitations'])+'\n')
    print(json.dumps(summary,indent=2))

def main():
    parser=argparse.ArgumentParser();parser.add_argument('--level',type=int,default=100)
    parser.add_argument('--all',action='store_true')
    args=parser.parse_args()
    if args.all:return audit_all()
    index=args.level-1
    meta=json.loads((ROOT/f'default/level{args.level}.json').read_text())
    pack=read_level_pack((ROOT/f'default/LVL{index:03}.DAT'))
    offset=meta['regions']['LEVEL_BLOCKED'];start=tuple(v//2 for v in meta['player_start'])
    # Verify all cells are aligned 16x16 blocks before using a metatile graph.
    for y in range(30):
        for x in range(32):
            block=[pack[offset+(y*2+j)*64+x*2+i] for j in (0,1) for i in (0,1)]
            assert len(set(block))==1,(x,y,block)
    floor={(x,y) for y in range(30) for x in range(32) if not pack[offset+y*128+x*2]}
    objects={(o['x']//2,o['y']//2) for o in meta['objects']}
    permissive=floor|objects
    initial,_=explore(floor,start);flat,_=explore(floor,start,0)
    positions,conflicts=explore(permissive,start)
    cuts=[]
    for cut in range(32):
        reachable,_=explore(permissive,start,cut)
        cuts.append(dict(cut_column=cut,reachable_cells=len(reachable)))
    xmin,xmax=min(positions.values()),max(positions.values())
    report=dict(level=args.level,analysis='16x16 geometry; all object cells passable, not a progression simulation',
        initial_reachable_with_wrap=len(initial),initial_reachable_without_wrap=len(flat),
        permissive_reachable=len(positions),horizontal_winding_conflicts=conflicts,
        unwrapped_min_column=xmin,unwrapped_max_column=xmax,
        unwrapped_walkable_span_pixels=(xmax-xmin+1)*16,
        single_rotation_preserving_reachability=[c['cut_column'] for c in cuts if c['reachable_cells']==len(positions)],
        straight_cuts=cuts)
    folder=ROOT/'build/wrap-layout';folder.mkdir(exist_ok=True)
    (folder/f'level{args.level}.json').write_text(json.dumps(report,indent=2)+'\n')
    from PIL import Image,ImageDraw,ImageFont
    scale=18;gap=38;top=95;left=24;width=(32+xmax-xmin+3)*scale+gap+left*2
    image=Image.new('RGB',(width,top+30*scale+86),'#f7f8fa');draw=ImageDraw.Draw(image)
    title=ImageFont.load_default(size=24);font=ImageFont.load_default(size=16)
    draw.text((left,14),f'Level {args.level}: original storage and unfolded corridors',fill='#24303f',font=title)
    for unfold in (False,True):
        origin=left+(32*scale+gap if unfold else 0)
        columns=xmax-xmin+3 if unfold else 32
        draw.rectangle((origin,top,origin+columns*scale-1,top+30*scale-1),fill='#24303f')
        heading=f'Unfolded: {(xmax-xmin+1)*16} px walkable span' if unfold else 'Stored: 512 px; left/right edges connect'
        draw.text((origin,top-27),heading,fill='#24303f',font=font)
        for cell in positions:
            x,y=cell;dx=positions[cell]-xmin+1 if unfold else x
            color='#eab879' if cell not in floor else '#d7dfe7'
            draw.rectangle((origin+dx*scale,top+y*scale,origin+(dx+1)*scale-1,top+(y+1)*scale-1),fill=color,outline='#a4afba')
        markers=[(start,'S','#086c46')]+[((o['x']//2,o['y']//2),'E','#a12438') for o in meta['objects'] if o['kind'] in (16,17)]
        for cell,label,color in markers:
            if cell in positions:
                x,y=cell;dx=positions[cell]-xmin+1 if unfold else x
                draw.text((origin+dx*scale+3,top+y*scale),label,fill=color,font=font)
    y=top+30*scale+16
    draw.text((left,y),'Light = open floor; orange = object cell treated as passable; dark = wall or unused space. S = start; E = exit.',fill='#24303f',font=font)
    draw.text((left,y+27),'Geometry only: keys, switches, enemies and boss progression are not simulated.',fill='#24303f',font=font)
    image.save(folder/f'level{args.level}.png')
    print(json.dumps({k:v for k,v in report.items() if k!='straight_cuts'},indent=2))

if __name__=='__main__':main()
