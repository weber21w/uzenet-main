#!/usr/bin/env python3
"""Generate a compact static Build-engine map header for UzeDuke.

The Uzebox target keeps only what the wireframe renderer needs:
- sector/wall geometry and portal connectivity
- flat floor/ceiling heights (Build slopes are flattened; floor slopes use their midpoint height)
- Duke APLAYER deathmatch starts
- SE 7 static transporter pairs (needed by E1L1's silent start-shaft transfer)
- parallax-sky ceiling markers for wireframe seam suppression
- SE 11 swing-door leaves converted to fixed-XY vertical-door metadata
- sector lotag 17 lifts converted to simple vertical floor elevators
- gameplay-relevant wall switch/button markers, security viewscreens, and camera viewpoints

General moving sectors and other sector-effector behavior remain omitted. E1L1 bathroom stall swing leaves are intentionally removed. Textures and
most sprites/tags are otherwise not emitted.
The input GRP remains user-supplied and is never copied into the project.

Pass 43 packing/visibility:
- walls are exactly 32 bits: signed X11, signed Y11, next-sector9, loop-end1
- slope/sky state is sector-level, so those former per-wall bits buy 2x XY precision
- normal sectors are exactly 32 bits: first-wall11, wall-count5,
  floor8, ceiling8; the rare 32..63-wall sectors use a tiny overflow table
- point-location bounding boxes use four conservative signed bytes at a
  generator-selected power-of-two scale
- reciprocal projection scales use 16-bit values only through depth 64; all
  deeper values fit losslessly in 8 bits
"""
from __future__ import annotations
import argparse, math, struct
from fractions import Fraction
from pathlib import Path

GRP_MAGIC=b"KenSilverman"
SECTOR_FMT='<hhiihhhhbBBBhhbBBBBBhhh'
WALL_FMT='<iihhhhhhbBBBBBhhh'
SPRITE_FMT='<iiihhbBBBBBbbhhhhhhhhhh'
SECTOR_SIZE=struct.calcsize(SECTOR_FMT)
WALL_SIZE=struct.calcsize(WALL_FMT)
SPRITE_SIZE=struct.calcsize(SPRITE_FMT)
APLAYER=1405
SECTOREFFECTOR=1
SE_TRANSPORT=7
SE_SWING=11
XY_WORLD_DIV=16          # raw Build XY -> gameplay/world coordinate
XY_COMPACT_DIV=64        # raw Build XY -> collision/topology coordinate (4 world units)
BUILD_GEOM_PRESCALE=XY_COMPACT_DIV//XY_WORLD_DIV
Z_COMPACT_DIV=2048       # Build Z has 16x XY precision; gives same physical scale
PRESCALE=8
SOLID_SECTOR=0x1ff


def extract_grp(path:Path,name:str)->bytes:
    with path.open('rb') as f:
        if f.read(12)!=GRP_MAGIC:
            raise SystemExit(f'{path}: not a Ken Silverman GRP')
        n=struct.unpack('<I',f.read(4))[0]
        entries=[]
        for _ in range(n):
            nm=f.read(12).split(b'\0',1)[0].decode('ascii','replace')
            sz=struct.unpack('<I',f.read(4))[0]
            entries.append((nm,sz))
        off=16+n*16
        for nm,sz in entries:
            if nm.upper()==name.upper():
                f.seek(off)
                return f.read(sz)
            off+=sz
    raise SystemExit(f'{name} not found in {path}')


def parse_map(data:bytes):
    pos=0
    ver=struct.unpack_from('<i',data,pos)[0];pos+=4
    if ver!=7: raise SystemExit(f'unsupported Build map version {ver}; expected 7')
    px,py,pz=struct.unpack_from('<iii',data,pos);pos+=12
    ang,cursect=struct.unpack_from('<hh',data,pos);pos+=4
    ns=struct.unpack_from('<h',data,pos)[0];pos+=2
    sectors=[]
    for _ in range(ns): sectors.append(struct.unpack_from(SECTOR_FMT,data,pos));pos+=SECTOR_SIZE
    nw=struct.unpack_from('<h',data,pos)[0];pos+=2
    walls=[]
    for _ in range(nw): walls.append(struct.unpack_from(WALL_FMT,data,pos));pos+=WALL_SIZE
    nsp=struct.unpack_from('<h',data,pos)[0];pos+=2
    sprites=[]
    for _ in range(nsp): sprites.append(struct.unpack_from(SPRITE_FMT,data,pos));pos+=SPRITE_SIZE
    if pos!=len(data): raise SystemExit(f'map parse ended at {pos}, file has {len(data)} bytes')
    return (px,py,pz,ang,cursect),sectors,walls,sprites


def iround_div(v:int,d:int)->int:
    if v>=0: return (v+d//2)//d
    return -((-v+d//2)//d)


def clamp8(v:int)->int: return max(-127,min(127,v))

def signed11(v:int)->int:
    if not -1024<=v<=1023: raise SystemExit(f'compact coordinate {v} outside signed 11-bit range')
    return v&0x7ff


def pack_xy(x:int,y:int)->int:
    return signed11(x)|(signed11(y)<<11)


def floor_div(v:int,d:int)->int:
    return v//d


def ceil_div(v:int,d:int)->int:
    return -((-v)//d)


def rows(values,n,fmt=str):
    out=[]
    for i in range(0,len(values),n): out.append('    '+', '.join(fmt(v) for v in values[i:i+n])+',')
    return '\n'.join(out)


def bytes4(p:int)->tuple[int,int,int,int]:
    return p&255,(p>>8)&255,(p>>16)&255,(p>>24)&255


def slope_mid_z(sector,walls,is_floor:bool)->float:
    """Return the midpoint Z of a Build slope over this sector's vertices.

    Build slopes pivot on the sector's first wall.  We do this only in the
    host-side packer, so the AVR still sees one flat floor/ceiling height.
    """
    wallptr,wallnum=sector[0],sector[1]
    stat=sector[5] if is_floor else sector[4]
    base=sector[3] if is_floor else sector[2]
    heinum=sector[13] if is_floor else sector[7]
    if not (stat&2) or wallnum<=0 or heinum==0:
        return float(base)
    w0=walls[wallptr]; w1=walls[w0[2]]
    dx=w1[0]-w0[0]; dy=w1[1]-w0[1]
    length=math.hypot(dx,dy)
    if length==0:
        return float(base)
    zs=[]
    for wi in range(wallptr,wallptr+wallnum):
        x,y=walls[wi][0],walls[wi][1]
        cross=dx*(y-w0[1])-dy*(x-w0[0])
        zs.append(base + heinum*cross/(length*256.0))
    return (min(zs)+max(zs))*0.5


def slope_z_at(sector,walls,x:float,y:float,is_floor:bool)->float:
    """Return the original Build plane Z at one XY point.

    Used only by the converter to make sure flattening a low duct does not
    destroy an opening that was physically passable in the original map.
    """
    wallptr,wallnum=sector[0],sector[1]
    stat=sector[5] if is_floor else sector[4]
    base=sector[3] if is_floor else sector[2]
    heinum=sector[13] if is_floor else sector[7]
    if not (stat&2) or wallnum<=0 or heinum==0:
        return float(base)
    w0=walls[wallptr]; w1=walls[w0[2]]
    dx=w1[0]-w0[0]; dy=w1[1]-w0[1]
    length=math.hypot(dx,dy)
    if length==0:
        return float(base)
    cross=dx*(y-w0[1])-dy*(x-w0[0])
    return base + heinum*cross/(length*256.0)




def simplify_compact_walls(sectors,walls,compact_xy):
    """Simplify only geometry that is provably redundant after quantization.

    Sector IDs and portal neighbor IDs are preserved.  Within each Build loop we
    remove zero-length edges and merge adjacent collinear edges only when both
    edges have the same effective neighbour (including the solid sentinel).
    This is safe for the textureless wireframe target and leaves doors, SE7
    transport sectors, inner loops and all gameplay sector references intact.
    E1L1 mirror portals (tile 560) remain render-connected, but runtime collision
    blocks the mirror plane. Other masked walls retain their original blocking
    state; the real bathroom vent is handled by preserving the low-clearance
    slope opening rather than opening an unrelated monitor/mirror wall.
    """
    packed=[]
    sector_ranges=[]
    removed_zero=0
    removed_collinear=0
    for sid,sec in enumerate(sectors):
        wp,wn=sec[:2]
        first_new=len(packed)
        loop_start=wp
        loops=[]
        for wi in range(wp,wp+wn):
            if walls[wi][2] != wi+1:
                loops.append(list(range(loop_start,wi+1)))
                loop_start=wi+1
        if loop_start<wp+wn:
            loops.append(list(range(loop_start,wp+wn)))
        for loop in loops:
            items=[]
            for wi in loop:
                w=walls[wi]
                pair_over=walls[w[3]][7] if 0<=w[3]<len(walls) else 0
                special_open=(w[7] == 560 or pair_over == 560)
                ns=w[4] if (w[4]>=0 and (not (w[5]&1) or special_open)) else SOLID_SECTOR
                x,y=compact_xy[wi]
                items.append([x,y,ns])
            changed=True
            while changed and len(items)>3:
                changed=False
                n=len(items)
                for i in range(n):
                    j=(i+1)%n
                    if items[i][0]==items[j][0] and items[i][1]==items[j][1]:
                        items.pop(i)
                        removed_zero+=1
                        changed=True
                        break
                if changed:
                    continue
                n=len(items)
                for i in range(n):
                    j=(i+1)%n; k=(i+2)%n
                    if items[i][2]!=items[j][2]:
                        continue
                    ax,ay,_=items[i]; bx,by,_=items[j]; cx,cy,_=items[k]
                    abx,aby=bx-ax,by-ay; bcx,bcy=cx-bx,cy-by
                    if abx*bcy-aby*bcx==0 and abx*bcx+aby*bcy>0:
                        items.pop(j)
                        removed_collinear+=1
                        changed=True
                        break
            if len(items)<3:
                raise SystemExit(f'sector {sid} loop collapsed below three edges')
            for i,(x,y,ns) in enumerate(items):
                packed.append((x,y,ns,1 if i==len(items)-1 else 0,sid))
        sector_ranges.append((first_new,len(packed)-first_new))
    return packed,sector_ranges,removed_zero,removed_collinear



def build_render_bsp(simp_walls, sector_ranges, leaf_limit=16):
    """Build a compact render-only 2-D BSP over unique physical wall edges.

    Gameplay keeps the native Build sector/wall graph.  The BSP exists only to
    give the wireframe renderer a deterministic global front-to-back order.
    Physical two-sided edges are deduplicated; split fragments retain a source
    Build wall plus a 0..128 parameter interval so the AVR can reconstruct the
    rare split endpoints with shifts instead of storing a second vertex pool.
    """
    # Resolve each simplified wall's endpoint once.  A few quantized three-edge
    # loops still contain zero-length edges; they remain in gameplay topology
    # but are useless to rendering and must never be chosen as BSP splitters.
    point2=[0]*len(simp_walls)
    for sid,(first,count) in enumerate(sector_ranges):
        loop_start=first
        for wi in range(first,first+count):
            point2[wi]=loop_start if simp_walls[wi][3] else wi+1
            if simp_walls[wi][3]: loop_start=wi+1

    physical=[]; seen=set()
    for wi,(x1,y1,ns,_end,sid) in enumerate(simp_walls):
        p2=point2[wi]; x2,y2=simp_walls[p2][0],simp_walls[p2][1]
        if x1==x2 and y1==y2: continue
        geom=tuple(sorted(((x1,y1),(x2,y2))))
        pair=tuple(sorted((sid,ns if ns!=SOLID_SECTOR else -1)))
        key=(geom,pair)
        if key in seen: continue
        seen.add(key)
        physical.append((Fraction(x1),Fraction(y1),Fraction(x2),Fraction(y2),
                         wi,Fraction(0),Fraction(1)))

    def side(line,p):
        x1,y1,x2,y2=line; x,y=p
        return (x2-x1)*(y-y1)-(y2-y1)*(x-x1)

    def split_seg(seg,line):
        x1,y1,x2,y2,src,t0,t1=seg
        d1=side(line,(x1,y1)); d2=side(line,(x2,y2))
        if d1==0 and d2==0: return 'cop',[seg]
        if d1>=0 and d2>=0: return 'front',[seg]
        if d1<=0 and d2<=0: return 'back',[seg]
        u=d1/(d1-d2)
        xi=x1+(x2-x1)*u; yi=y1+(y2-y1)*u
        tm=t0+(t1-t0)*u
        a=(x1,y1,xi,yi,src,t0,tm)
        b=(xi,yi,x2,y2,src,tm,t1)
        return ('split',[a,b]) if d1>0 else ('splitrev',[a,b])

    nodes=[]; leaves=[]
    def build(items,depth=0):
        if len(items)<=leaf_limit or depth>=32:
            leaves.append(items)
            return ('leaf',len(leaves)-1)
        step=max(1,len(items)//24)
        candidates=items[::step][:24]
        best=None
        for cand in candidates:
            line=cand[:4]; front=back=cop=splits=0
            for seg in items:
                d1=side(line,(seg[0],seg[1])); d2=side(line,(seg[2],seg[3]))
                if d1==0 and d2==0: cop+=1
                elif d1>=0 and d2>=0: front+=1
                elif d1<=0 and d2<=0: back+=1
                else: splits+=1; front+=1; back+=1
            score=splits*12+abs(front-back)+cop*0.2
            if front==len(items) or back==len(items): score+=100000
            if best is None or score<best[0]: best=(score,cand)
        if best is None or best[0]>=100000:
            leaves.append(items)
            return ('leaf',len(leaves)-1)
        splitter=best[1]; line=splitter[:4]
        front=[]; back=[]; cop=[]
        for seg in items:
            typ,parts=split_seg(seg,line)
            if typ=='cop': cop.extend(parts)
            elif typ=='front': front.extend(parts)
            elif typ=='back': back.extend(parts)
            elif typ=='split': front.append(parts[0]); back.append(parts[1])
            else: back.append(parts[0]); front.append(parts[1])
        idx=len(nodes); nodes.append(None)
        fchild=build(front,depth+1) if front else None
        bchild=build(back,depth+1) if back else None
        nodes[idx]=(splitter[4],cop,fchild,bchild)
        return ('node',idx)

    root=build(physical)
    if root[0]!='node': raise SystemExit('render BSP unexpectedly collapsed to one leaf')
    if len(nodes)>=128 or len(leaves)>=128:
        raise SystemExit(f'render BSP child-byte limit exceeded: {len(nodes)} nodes/{len(leaves)} leaves')

    # Subtree bounds are used for a conservative frustum rejection before the
    # AVR touches leaf segment references.  Keep exact Fraction bounds here;
    # they are conservatively quantized later using the map bbox scale.
    def seg_bbox(items):
        if not items: return None
        xs=[]; ys=[]
        for seg in items:
            xs.extend((seg[0],seg[2])); ys.extend((seg[1],seg[3]))
        return (min(xs),max(xs),min(ys),max(ys))
    def bbox_union(a,b):
        if a is None: return b
        if b is None: return a
        return (min(a[0],b[0]),max(a[1],b[1]),min(a[2],b[2]),max(a[3],b[3]))
    node_bbox=[None]*len(nodes)
    leaf_bbox=[seg_bbox(items) for items in leaves]
    def calc_bbox(ref):
        kind,idx=ref
        if kind=='leaf': return leaf_bbox[idx]
        src,cop,fc,bc=nodes[idx]
        b=seg_bbox(cop)
        if fc is not None: b=bbox_union(b,calc_bbox(fc))
        if bc is not None: b=bbox_union(b,calc_bbox(bc))
        node_bbox[idx]=b
        return b
    calc_bbox(root)

    # Flatten each node's coplanar range followed by all leaves.  A 16-bit ref
    # is either a full source wall (bit15=0) or an index into the tiny fragment
    # table (bit15=1).  Split endpoints are quantized to 1/128 of the source
    # edge so runtime interpolation is a multiply + >>7.
    seg_refs=[]; fragments=[]
    range_sectors=[set() for _ in range(len(nodes)+len(leaves))]
    def append_range(items,rid):
        first=len(seg_refs)
        rs=range_sectors[rid]
        for seg in items:
            src=seg[4]; t0=seg[5]; t1=seg[6]
            owner=simp_walls[src][4]; back=simp_walls[src][2]
            rs.add(owner)
            if back!=SOLID_SECTOR: rs.add(back)
            if t0==0 and t1==1:
                seg_refs.append(src)
            else:
                q0=max(0,min(128,int(round(float(t0)*128.0))))
                q1=max(0,min(128,int(round(float(t1)*128.0))))
                if q1<=q0:
                    # Preserve a nonzero fragment after coarse endpoint packing.
                    q1=min(128,q0+1)
                    if q1<=q0: q0=max(0,q1-1)
                fi=len(fragments)
                if fi>=0x8000: raise SystemExit('too many render BSP fragments')
                fragments.append((src,q0,q1))
                seg_refs.append(0x8000|fi)
        count=len(seg_refs)-first
        if first>0x7ff or count>31:
            raise SystemExit(f'render BSP range packing overflow first={first} count={count}')
        return first|(count<<11)

    node_ranges=[append_range(n[1],i) for i,n in enumerate(nodes)]
    leaf_ranges=[append_range(l,len(nodes)+i) for i,l in enumerate(leaves)]
    if len(seg_refs)>2047: raise SystemExit('render BSP segment-ref limit exceeded')

    # Build a sector -> BSP-range CSR table.  Runtime portal visibility marks
    # only these tiny range ids active, so the BSP can preserve exact global
    # front-to-back order without examining all ~1200 generated segment refs.
    sector_range_ids=[]; sector_range_index=[]
    for sid in range(len(sector_ranges)):
        first=len(sector_range_ids)
        ids=[rid for rid,secs in enumerate(range_sectors) if sid in secs]
        ids.sort()
        if len(ids)>31 or first>0x7ff:
            raise SystemExit(f'sector BSP-range packing overflow sector={sid} first={first} count={len(ids)}')
        sector_range_ids.extend(ids)
        sector_range_index.append(first|(len(ids)<<11))
    if len(sector_range_ids)>2047:
        raise SystemExit(f'sector BSP-range list too large: {len(sector_range_ids)}')

    # Children use 0..127 for nodes and 0x80..0xff for leaves.
    def child_code(ref):
        if ref is None: return 0xff
        return ref[1] if ref[0]=='node' else 0x80|ref[1]
    packed_nodes=[]
    for i,(src,_cop,fc,bc) in enumerate(nodes):
        packed_nodes.append((src,point2[src]-src,child_code(fc),child_code(bc),node_ranges[i]))

    # Parent of every BSP range (node range ids first, then leaf range ids).
    # Runtime marks ancestors of active PVS ranges, so it can skip entire
    # inactive BSP subtrees instead of evaluating all splitter planes.
    range_parent=[0xff]*(len(nodes)+len(leaves))
    for ni,(_src,_p2d,fc,bc,_rg) in enumerate(packed_nodes):
        for cc in (fc,bc):
            if cc==0xff: continue
            rid=(cc if cc<0x80 else len(nodes)+(cc&0x7f))
            range_parent[rid]=ni

    return {
        'point2':point2,
        'physical_count':len(physical),
        'nodes':packed_nodes,
        'leaves':leaf_ranges,
        'seg_refs':seg_refs,
        'fragments':fragments,
        'node_bbox':node_bbox,
        'leaf_bbox':leaf_bbox,
        'sector_range_index':sector_range_index,
        'sector_range_ids':sector_range_ids,
        'range_count':len(range_sectors),
        'range_parent':range_parent,
        'root':root[1],
    }

def main():
    ap=argparse.ArgumentParser()
    ap.add_argument('--grp',type=Path,required=True)
    ap.add_argument('--map',dest='mapname',default='E1L1.MAP')
    ap.add_argument('--display-name',default='E1L1')
    ap.add_argument('--output',type=Path,required=True)
    args=ap.parse_args()
    data=extract_grp(args.grp,args.mapname)
    start,sectors,walls,sprites=parse_map(data)
    if len(walls)>2047: raise SystemExit('wireframe Build format currently supports <=2047 walls')
    if len(sectors)>511: raise SystemExit('wireframe Build format currently supports <=511 sectors')
    max_sector_walls=max((s[1] for s in sectors), default=1)

    # Build uses +Y south/down and clockwise-positive angles. UzeDuke's
    # inherited Doom math uses +Y north/up and counter-clockwise-positive
    # angles. Reflect Build Y once in the packer so the map is not mirrored.
    xs=[w[0] for w in walls]; ys=[-w[1] for w in walls]
    center_raw_x=(min(xs)+max(xs))//2
    center_raw_y=(min(ys)+max(ys))//2
    center_world_x=iround_div(center_raw_x,XY_WORLD_DIV)
    center_world_y=iround_div(center_raw_y,XY_WORLD_DIV)
    # Align the packing center to the world-coordinate grid used at runtime.
    pack_center_x=center_world_x*XY_WORLD_DIV
    pack_center_y=center_world_y*XY_WORLD_DIV

    # Cache compact wall coordinates; both the wall stream and conservative
    # sector bounds are derived from exactly the same quantized coordinates.
    compact_xy=[]
    for w in walls:
        compact_xy.append((iround_div(w[0]-pack_center_x,XY_COMPACT_DIV),
                           iround_div((-w[1])-pack_center_y,XY_COMPACT_DIV)))

    # Strip only redundant compact geometry.  Sector IDs are deliberately kept
    # unchanged because gameplay metadata (doors/transports) refers to them.
    simp_walls,sector_ranges,removed_zero,removed_collinear = \
        simplify_compact_walls(sectors,walls,compact_xy)
    if len(simp_walls)>2047:
        raise SystemExit('simplified wireframe Build format currently supports <=2047 walls')
    max_sector_walls=max((count for _first,count in sector_ranges), default=1)

    # Keep generating the old render-BSP only for host-side engineering data,
    # but Pass 43 no longer advertises it to the AVR. Hardware testing showed
    # the BSP path was slower and ordered E1L1's crate/dumpster worse than the
    # fast Pass 37/38 sector renderer.
    render_bsp=build_render_bsp(simp_walls,sector_ranges)

    # Pure island sectors have no solid wall and every portal returns to one
    # containing sector. Traversing into them cannot reveal another sector; it
    # merely emits the reverse copy of the same boundary. A one-bit PROGMEM
    # table lets the AVR skip that redundant traversal. This includes the crate
    # top, dumpster center, and the fixed-XY SE11 door leaves.
    terminal_island=[0]*len(sectors)
    for sid,(first,count) in enumerate(sector_ranges):
        ns_values=[simp_walls[i][2] for i in range(first,first+count)]
        if ns_values and SOLID_SECTOR not in ns_values and len(set(ns_values))==1:
            terminal_island[sid]=1
    terminal_island_packed=[]
    for i in range(0,len(terminal_island),8):
        v=0
        for j in range(8):
            if i+j<len(terminal_island) and terminal_island[i+j]: v|=1<<j
        terminal_island_packed.append(v)

    # Sectors with multiple polygon loops (outer boundary plus one or more inner
    # islands/holes) are the cases where one portal entry window is not always
    # sufficient. Runtime may render these sectors twice through independent
    # windows; all ordinary single-loop sectors remain first-visit-only.
    complex_sectors=[]
    inner_wall=[0]*len(simp_walls)
    for sid,(first,count) in enumerate(sector_ranges):
        loops=[]; loop_start=first
        for i in range(first,first+count):
            if simp_walls[i][3]:
                loops.append(list(range(loop_start,i+1))); loop_start=i+1
        if len(loops)>1:
            complex_sectors.append(sid)
            # After the Y reflection, outer and hole loops have opposite signed
            # areas.  Use the largest loop as the outer reference and mark only
            # opposite-winding loops as inner obstacles/holes.  The renderer uses
            # this solely as an ordering hint; topology and collision are unchanged.
            areas=[]
            for loop in loops:
                area=0
                for k,wi in enumerate(loop):
                    wj=loop[(k+1)%len(loop)]
                    x1,y1=simp_walls[wi][0],simp_walls[wi][1]
                    x2,y2=simp_walls[wj][0],simp_walls[wj][1]
                    area+=x1*y2-x2*y1
                areas.append(area)
            outer=max(range(len(loops)),key=lambda k:abs(areas[k]))
            outer_sign=1 if areas[outer]>=0 else -1
            for li,loop in enumerate(loops):
                sign=1 if areas[li]>=0 else -1
                if li!=outer and sign!=outer_sign:
                    for wi in loop: inner_wall[wi]=1
    # Inner-loop walls are contiguous runs inside the small set of complex
    # sectors.  Storing one bit for every wall cost 233 bytes on E1L1 and also
    # forced repeated LPMs inside the ordering insertion loop.  Store only the
    # 21 actual runs and an offset per complex sector instead.  Runtime expands
    # the current sector's runs while walking its walls and caches INNER in the
    # spare high bit of the depth-link byte.
    inner_runs=[]
    complex_inner_offsets=[0]
    for sid in complex_sectors:
        first,count=sector_ranges[sid]
        i=first
        end=first+count
        while i<end:
            if not inner_wall[i]:
                i+=1; continue
            j=i+1
            while j<end and inner_wall[j]: j+=1
            inner_runs.append((i,j-i))
            i=j
        complex_inner_offsets.append(len(inner_runs))

    # A 16-wall page hint turns source-wall -> owner-sector lookup from a
    # 317-sector binary search into one LPM plus a very short forward walk.
    owner_pages=[]
    sid=0
    for base in range(0,len(simp_walls),16):
        while sid+1<len(sector_ranges) and base>=sector_ranges[sid][0]+sector_ranges[sid][1]: sid+=1
        owner_pages.append(sid)

    wall_text=[]
    slope_ceil=sum(1 for s in sectors if s[4]&2)
    slope_floor=sum(1 for s in sectors if s[5]&2)
    sky_ceil=sum(1 for s in sectors if s[4]&1)
    for cx,cy,ns,loop_end,sid in simp_walls:
        # The sector-level hot flags already carry slope/sky state, so those
        # two duplicated wall bits are reclaimed for another XY precision bit.
        # X11 | Y11 | next-sector9 | loop-end = exactly 32 bits.
        p=pack_xy(cx,cy)|((ns&0x1ff)<<22)|(loop_end<<31)
        b0,b1,b2,b3=bytes4(p)
        wall_text.append(f'    {{{b0}u,{b1}u,{b2}u,{b3}u}},')

    # First collect exact compact bboxes so one bbox scale can be selected for
    # the entire map. Scaling is conservative: minima round down, maxima up.
    exact_bbox=[]
    for sid,(wallptr,wallnum) in enumerate(sector_ranges):
        if wallnum>63: raise SystemExit(f'sector {sid} has {wallnum} walls; packed limit is 63')
        sx=[simp_walls[i][0] for i in range(wallptr,wallptr+wallnum)]
        sy=[simp_walls[i][1] for i in range(wallptr,wallptr+wallnum)]
        exact_bbox.append((min(sx),max(sx),min(sy),max(sy)))

    bbox_shift=None
    for shift in range(0,8):
        d=1<<shift
        if all(-128<=floor_div(x0,d)<=127 and -128<=ceil_div(x1,d)<=127 and
               -128<=floor_div(y0,d)<=127 and -128<=ceil_div(y1,d)<=127
               for x0,x1,y0,y1 in exact_bbox):
            bbox_shift=shift
            break
    if bbox_shift is None: raise SystemExit('sector bounding boxes cannot fit conservative signed-byte packing')

    sector_text=[]; bbox_text=[]; count_overflow=[]
    sector_floor_compact=[]; sector_ceil_compact=[]
    for sid,s in enumerate(sectors):
        wallptr,wallnum=sector_ranges[sid]
        ceilingz,floorz=s[2],s[3]
        count_field=wallnum if wallnum<=31 else 0
        if wallnum>31: count_overflow.append((sid,wallnum))
        # A sloped floor flattened at Build's pivot edge can nearly disappear
        # (notably E1L1 sectors 234/235).  Flatten it at the midpoint of its
        # original plane instead.  Runtime remains completely slope-free.
        flat_floor_z=slope_mid_z(s,walls,True) if (s[5]&2) else float(floorz)
        floor=clamp8(iround_div(int(round(-flat_floor_z)),Z_COMPACT_DIV))
        ceil=clamp8(iround_div(-ceilingz,Z_COMPACT_DIV))
        # Degenerate/mover sectors remain closed rather than inventing motion.
        if ceil<floor: ceil=floor
        sector_floor_compact.append(floor)
        sector_ceil_compact.append(ceil)
        p=(wallptr&0x7ff)|((count_field&0x1f)<<11)|((floor&255)<<16)|((ceil&255)<<24)
        b0,b1,b2,b3=bytes4(p)
        sector_text.append(f'    {{{b0}u,{b1}u,{b2}u,{b3}u}},')
        x0,x1,y0,y1=exact_bbox[sid]; d=1<<bbox_shift
        bx0=floor_div(x0,d); bx1=ceil_div(x1,d)
        by0=floor_div(y0,d); by1=ceil_div(y1,d)
        bbox_text.append(f'    {{{bx0},{bx1},{by0},{by1}}},')

    # Flattening slopes at a representative height must not seal a passage that
    # was actually traversable in Build.  This matters for E1L1's bathroom duct:
    # the sloped duct ceiling and sloped receiving floor overlap correctly at the
    # shared wall, but their independent midpoint flats leave only ~2 units.
    # For any slope portal whose flattened opening fell below the three-unit
    # crouch capsule while the original midpoint had >=4 units, expand only the
    # sloped contributors toward their original wall height.  E1L1 currently has
    # exactly one such portal (the real bathroom vent path).
    wall_owner_raw=[0]*len(walls)
    for _sid,_sec in enumerate(sectors):
        for _wi in range(_sec[0],_sec[0]+_sec[1]): wall_owner_raw[_wi]=_sid
    low_portal_repairs=[]
    seen_raw_pairs=set()
    for wi,w in enumerate(walls):
        nb=w[4]; sid=wall_owner_raw[wi]
        if nb<0 or nb>=len(sectors): continue
        pair=tuple(sorted((wi,w[3]))) if w[3]>=0 else (min(sid,nb),max(sid,nb),wi)
        if pair in seen_raw_pairs: continue
        seen_raw_pairs.add(pair)
        if not ((sectors[sid][4]|sectors[sid][5]|sectors[nb][4]|sectors[nb][5])&2): continue
        flat_open=min(sector_ceil_compact[sid],sector_ceil_compact[nb])-max(sector_floor_compact[sid],sector_floor_compact[nb])
        if flat_open>=4: continue
        w2=walls[w[2]]; mx=(w[0]+w2[0])*0.5; my=(w[1]+w2[1])*0.5
        ff=-slope_z_at(sectors[sid],walls,mx,my,True)/Z_COMPACT_DIV
        fc=-slope_z_at(sectors[sid],walls,mx,my,False)/Z_COMPACT_DIV
        bf=-slope_z_at(sectors[nb],walls,mx,my,True)/Z_COMPACT_DIV
        bc=-slope_z_at(sectors[nb],walls,mx,my,False)/Z_COMPACT_DIV
        original_open=min(fc,bc)-max(ff,bf)
        if original_open<4.0: continue
        before=(sector_floor_compact[sid],sector_ceil_compact[sid],sector_floor_compact[nb],sector_ceil_compact[nb])
        if sectors[sid][5]&2: sector_floor_compact[sid]=min(sector_floor_compact[sid],math.floor(ff))
        if sectors[sid][4]&2: sector_ceil_compact[sid]=max(sector_ceil_compact[sid],math.ceil(fc))
        if sectors[nb][5]&2: sector_floor_compact[nb]=min(sector_floor_compact[nb],math.floor(bf))
        if sectors[nb][4]&2: sector_ceil_compact[nb]=max(sector_ceil_compact[nb],math.ceil(bc))
        low_portal_repairs.append((sid,nb,flat_open,original_open,before,
                                   (sector_floor_compact[sid],sector_ceil_compact[sid],sector_floor_compact[nb],sector_ceil_compact[nb])))

    if low_portal_repairs:
        repaired=set()
        for sid,nb,*_ in low_portal_repairs: repaired.update((sid,nb))
        for sid in repaired:
            wallptr,wallnum=sector_ranges[sid]
            count_field=wallnum if wallnum<=31 else 0
            p=(wallptr&0x7ff)|((count_field&0x1f)<<11)|((sector_floor_compact[sid]&255)<<16)|((sector_ceil_compact[sid]&255)<<24)
            b0,b1,b2,b3=bytes4(p)
            sector_text[sid]=f'    {{{b0}u,{b1}u,{b2}u,{b3}u}},'

    overflow_text=[]
    for sid,count in count_overflow:
        p=(sid&0x1ff)|((count&0x3f)<<9)
        overflow_text.append(f'    {p}u,')
    if not overflow_text: overflow_text=['    0u,']

    # Pack render-BSP metadata after the shared conservative bbox scale is
    # known.  BSP subtree bounds use the same signed-byte units as sectors.
    bsp_node_text=[]
    for src,p2d,fc,bc,rg in render_bsp['nodes']:
        bsp_node_text.append(f'    {{{src}u,{p2d},{fc}u,{bc}u,{rg}u}},')
    bsp_leaf_text=[f'    {rg}u,' for rg in render_bsp['leaves']]
    bsp_ref_text=[f'    {r}u,' for r in render_bsp['seg_refs']]
    bsp_frag_text=[f'    {{{src}u,{t0}u,{t1}u}},' for src,t0,t1 in render_bsp['fragments']]
    owner_page_text=[f'    {sid}u,' for sid in owner_pages]
    bsp_sector_range_index_text=[f'    {v}u,' for v in render_bsp['sector_range_index']]
    bsp_sector_range_id_text=[f'    {v}u,' for v in render_bsp['sector_range_ids']]
    bsp_range_parent_text=[f'    {v}u,' for v in render_bsp['range_parent']]

    def pack_bsp_bbox(b):
        d=1<<bbox_shift
        x0=floor_div(b[0].numerator,b[0].denominator*d)
        x1=ceil_div(b[1].numerator,b[1].denominator*d)
        y0=floor_div(b[2].numerator,b[2].denominator*d)
        y1=ceil_div(b[3].numerator,b[3].denominator*d)
        if not all(-128<=v<=127 for v in (x0,x1,y0,y1)):
            raise SystemExit(f'render BSP bbox outside signed-byte range: {(x0,x1,y0,y1)}')
        return f'    {{{x0},{x1},{y0},{y1}}},'
    bsp_node_bbox_text=[pack_bsp_bbox(b) for b in render_bsp['node_bbox']]
    bsp_leaf_bbox_text=[pack_bsp_bbox(b) for b in render_bsp['leaf_bbox']]

    # Duke's APLAYER lotag 1 entries are deathmatch starts. Fall back to all
    # APLAYER sprites, then to the map header start for unusual user maps.
    starts=[s for s in sprites if s[4]==APLAYER and s[20]==1]
    if not starts: starts=[s for s in sprites if s[4]==APLAYER]
    dm=[]
    for s in starts:
        x=iround_div(s[0],XY_WORLD_DIV); y=iround_div(-s[1],XY_WORLD_DIV)
        a=(-(s[15]//8))&255
        dm.append((x,y,a))
    if not dm:
        dm=[(iround_div(start[0],XY_WORLD_DIV),iround_div(-start[1],XY_WORLD_DIV),(-(start[3]//8))&255)]

    # Convert every Build SE 11 swinging leaf to a Doom-style vertical door.
    # Leaves sharing a hitag are one door group and therefore share ONE ceiling
    # state.  This removes all rotational behavior and guarantees paired leaves
    # (notably the theater entrance) move together rather than meeting/sticking
    # independently in the middle.
    raw_swing=[s for s in sprites if s[4]==SECTOREFFECTOR and s[20]==SE_SWING and
               0<=s[13]<len(sectors) and sectors[s[13]][20]==23]
    # Hollywood Holocaust's two bathroom stall leaves (hitags 193/194) add no
    # useful gameplay in the wireframe conversion and their very short travel
    # looks broken when represented as vertical doors. Leave those leaf sectors
    # statically open instead. Other SE11 leaves remain Doom-style up doors.
    removed_swing_hitags=set()
    if args.mapname.upper()=='E1L1.MAP':
        removed_swing_hitags={193,194}
        removed=[sp for sp in raw_swing if sp[21] in removed_swing_hitags]
        # Remove the stall leaves physically as well as logically: match their
        # flat floor/ceiling to the single surrounding bathroom sector. Simply
        # omitting the mover role would leave an 8-unit raised leaf sector that
        # still blocks the stall opening.
        for sp in removed:
            sid=sp[13]; sec=sectors[sid]; wp,wn=sec[:2]
            adjacent=sorted({walls[i][4] for i in range(wp,wp+wn) if 0<=walls[i][4]<len(sectors)})
            if adjacent:
                parent=adjacent[0]
                sector_floor_compact[sid]=sector_floor_compact[parent]
                sector_ceil_compact[sid]=sector_ceil_compact[parent]
                wallptr,wallnum=sector_ranges[sid]
                count_field=wallnum if wallnum<=31 else 0
                p=(wallptr&0x7ff)|((count_field&0x1f)<<11)|((sector_floor_compact[sid]&255)<<16)|((sector_ceil_compact[sid]&255)<<24)
                b0,b1,b2,b3=bytes4(p)
                sector_text[sid]=f'    {{{b0}u,{b1}u,{b2}u,{b3}u}},'
        raw_swing=[sp for sp in raw_swing if sp[21] not in removed_swing_hitags]
    swing_by_sector={}
    for sp in raw_swing: swing_by_sector.setdefault(sp[13],sp)
    swing_sectors=sorted(swing_by_sector)
    swing_groups={}
    for sid in swing_sectors:
        swing_groups.setdefault(swing_by_sector[sid][21],[]).append(sid)
    swing_hitags=sorted(swing_groups)

    # E1L1 also uses ordinary sector lotag 20 ceiling doors. Earlier passes only
    # converted SE11 swing leaves, which is why several doors worked while the
    # theater back/service door remained permanently collapsed. Treat every
    # lotag-20 sector as the same simple Doom-style vertical ceiling door.
    lotag20_sectors=[sid for sid,sec in enumerate(sectors) if sec[20]==20]

    door_index={}
    door_configs=[]
    door_uses=[]
    for hitag in swing_hitags:
        members=sorted(swing_groups[hitag])
        gi=len(door_configs)
        for sid in members: door_index[sid]=gi
        floors={sector_floor_compact[sid] for sid in members}
        if len(floors)!=1:
            raise SystemExit(f'SE11 hitag {hitag}: grouped leaves have mismatched floors {sorted(floors)}')
        floor=next(iter(floors))
        opened=floor+8
        for sid in members:
            sec=sectors[sid]; wp,wn=sec[:2]
            adjacent={walls[i][4] for i in range(wp,wp+wn) if 0<=walls[i][4]<len(sectors)}
            opened=max(opened,*[sector_ceil_compact[n] for n in adjacent])
        door_configs.append((members[0],floor,floor,clamp8(opened)))

    # Each lotag-20 sector is already a collapsed vertical slab. Give it its own
    # door state and open it to the tallest adjoining ceiling. One use point at
    # the sector centroid is sufficient from either side of these narrow doors.
    for sid in lotag20_sectors:
        gi=len(door_configs)
        door_index[sid]=gi
        floor=sector_floor_compact[sid]
        sec=sectors[sid]; wp,wn=sec[:2]
        adjacent={walls[i][4] for i in range(wp,wp+wn) if 0<=walls[i][4]<len(sectors)}
        opened=max([floor+8]+[sector_ceil_compact[n] for n in adjacent])
        door_configs.append((sid,floor,floor,clamp8(opened)))

    if len(door_configs)>12:
        raise SystemExit('simple Build mover nibble supports <=12 vertical door groups')

    # Keep one use point per physical SE11 leaf for generous interaction range.
    for sid in swing_sectors:
        sp=swing_by_sector[sid]
        x=iround_div(sp[0],XY_WORLD_DIV); y=iround_div(-sp[1],XY_WORLD_DIV)
        door_uses.append((x,y,1<<door_index[sid]))
    for sid in lotag20_sectors:
        sec=sectors[sid]; wp,wn=sec[:2]
        pts=[walls[i] for i in range(wp,wp+wn)]
        x=iround_div(sum(w[0] for w in pts),len(pts)*XY_WORLD_DIV)
        y=iround_div(-sum(w[1] for w in pts),len(pts)*XY_WORLD_DIV)
        door_uses.append((x,y,1<<door_index[sid]))

    # Preserve paired SE 7 coordinates, but UzeDuke intentionally treats each
    # pair as a one-way falling-shaft transfer. General Build room-over-room
    # transport is outside this simplified engine. Choose the endpoint nearest
    # the map-header start through ordinary sector portals as the entry side;
    # this identifies E1L1's isolated roof/start shaft without hard-coding a
    # sector number and prevents the main-level endpoint from firing in reverse.
    raw_transport=[s for s in sprites if s[4]==SECTOREFFECTOR and s[20]==SE_TRANSPORT]
    by_hitag={}
    for sp in raw_transport: by_hitag.setdefault(sp[21],[]).append(sp)
    adjacency=[set() for _ in sectors]
    for sid,sec in enumerate(sectors):
        wp,wn=sec[:2]
        for wi in range(wp,wp+wn):
            nb=walls[wi][4]
            if 0<=nb<len(sectors): adjacency[sid].add(nb)
    dist=[10**9]*len(sectors)
    if 0<=start[4]<len(sectors):
        dist[start[4]]=0; q=[start[4]]
        for sid in q:
            for nb in adjacency[sid]:
                if dist[nb]>dist[sid]+1:
                    dist[nb]=dist[sid]+1; q.append(nb)
    transport=[]; transport_entry_mask=0
    for hitag,group in sorted(by_hitag.items()):
        if len(group)!=2:
            print(f'warning: SE 7 hitag {hitag} has {len(group)} members; ignoring non-pair',file=__import__('sys').stderr)
            continue
        base=len(transport)
        entry=min(range(2),key=lambda i: dist[group[i][13]] if 0<=group[i][13]<len(sectors) else 10**9)
        transport_entry_mask |= 1 << (base+entry)
        for pair,sp in enumerate(group):
            transport.append((iround_div(sp[0],XY_WORLD_DIV),
                              iround_div(-sp[1],XY_WORLD_DIV),
                              clamp8(iround_div(-sp[2],Z_COMPACT_DIV)),
                              sp[13],base+(1-pair)))

    # Sector lotag 17 is used by E1L1's simple elevators.  Keep this
    # deliberately narrow: only the floor moves, between the lowest and highest
    # adjacent floor levels, and USE toggles the direction.  This is enough for
    # the arcade lift without implementing arbitrary Build moving sectors.
    lift_configs=[]
    lift_uses=[]
    for sid,sec in enumerate(sectors):
        if sec[20] != 17:
            continue
        wp,wn=sec[:2]
        adjacent={walls[i][4] for i in range(wp,wp+wn) if 0<=walls[i][4]<len(sectors)}
        levels=[sector_floor_compact[sid]]+[sector_floor_compact[n] for n in adjacent]
        bottom=min(levels); top=max(levels)
        if top==bottom:
            continue
        # bit2 means the original map starts this lift at the bottom endpoint.
        flags=4 if sector_floor_compact[sid]==bottom else 0
        lift_configs.append((sid,top,bottom,flags))
        pts=[walls[i] for i in range(wp,wp+wn)]
        cx=iround_div(sum(w[0] for w in pts),len(pts)*XY_WORLD_DIV)
        cy=iround_div(-sum(w[1] for w in pts),len(pts)*XY_WORLD_DIV)
        lift_uses.append((cx,cy,len(lift_configs)-1))
    if len(lift_configs)>7:
        raise SystemExit('simple Build mover nibble supports <=7 lifts')

    sin_q=[max(-256,min(256,round(math.sin(a*2*math.pi/256.0)*256))) for a in range(65)]
    # Reciprocal scale values are exact integers. Values 65..1023 fit in
    # one byte, so the Build target keeps only the close 0..64 range as words.
    recip_near16=[0]+[min(65535,(64*256+vy//2)//vy) for vy in range(1,65)]
    # Mirror wall pairs stay portal-connected for rendering, but are emitted as
    # tiny descriptors so collision/hitscan can treat the glass as solid and the
    # renderer can reflect dynamic entities into Duke's prebuilt mirror room.
    mirrors=[]
    seen_mirror_pairs=set()
    wall_owner_raw=[0]*len(walls)
    for sid,sec in enumerate(sectors):
        for wi in range(sec[0],sec[0]+sec[1]): wall_owner_raw[wi]=sid
    for wi,w in enumerate(walls):
        if w[7]!=560 or w[3]<0: continue
        pair=tuple(sorted((wi,w[3])))
        if pair in seen_mirror_pairs: continue
        seen_mirror_pairs.add(pair)
        a,b=pair; sa=wall_owner_raw[a]; sb=wall_owner_raw[b]
        def external_degree(sid,other):
            sec=sectors[sid]; n=0
            for q in range(sec[0],sec[0]+sec[1]):
                nb=walls[q][4]
                if nb>=0 and nb!=other: n+=1
            return n
        # The narrow real-side strip connects back to the live map; the dummy
        # mirror room has no other portal connectivity.
        front,mirror=(sa,sb) if external_degree(sa,sb)>=external_degree(sb,sa) else (sb,sa)
        fw=a if wall_owner_raw[a]==front else b
        ww=walls[fw]; w2=walls[ww[2]]
        x1=iround_div(ww[0],XY_WORLD_DIV); y1=iround_div(-ww[1],XY_WORLD_DIV)
        x2=iround_div(w2[0],XY_WORLD_DIV); y2=iround_div(-w2[1],XY_WORLD_DIV)
        axis=0 if y1==y2 else 1 if x1==x2 else 2
        # Bit 7 records which side of the mirror plane contains the live/front
        # sector. Runtime reflection can then reject entities from the dummy side
        # without a point-in-sector lookup. Both E1L1 mirrors are axis-aligned.
        fsec=sectors[front]; fpts=[walls[q] for q in range(fsec[0],fsec[0]+fsec[1])]
        fcx=iround_div(sum(q[0] for q in fpts),len(fpts)*XY_WORLD_DIV)
        fcy=iround_div(-sum(q[1] for q in fpts),len(fpts)*XY_WORLD_DIV)
        if (axis==0 and fcy>y1) or (axis==1 and fcx>x1): axis|=0x80
        mirrors.append((x1,y1,x2,y2,front,mirror,axis))

    # Wall-aligned Duke switches were previously discarded with the sprite
    # layer, which made several controls (including the exit nuke button) simply
    # disappear in wireframe. Keep only a tiny point descriptor and classify the
    # nuke button specially; lighting/access semantics can be added selectively.
    SWITCH_TILES={130,134,136,138,140,142,146,162,164,166,168,170,712,860,862,864,1111,1122,1142,1155,3164}
    LIGHT_SWITCH_TILES={712}
    switches=[]
    for sp in sprites:
        # Lighting-only controls have no gameplay effect in a monochrome
        # wireframe renderer, so omit them entirely rather than drawing inert
        # buttons. E1L1's tile-712 switches are all lighting controls.
        if sp[4] not in SWITCH_TILES or sp[4] in LIGHT_SWITCH_TILES or not (sp[3]&16):
            continue
        switches.append((iround_div(sp[0],XY_WORLD_DIV),
                         iround_div(-sp[1],XY_WORLD_DIV),
                         clamp8(iround_div(-sp[2],Z_COMPACT_DIV)),
                         sp[13],1 if sp[4]==142 else 0))

    # Security-camera metadata is generated now so a later/optional camera view
    # needs no map parsing or RAM-resident tables. It is deliberately tiny and
    # does not imply a second render pass. VIEWSCREEN and CAMERA1 use channel 317
    # in E1L1; the cheapest implementation can replace the player's view with one
    # static camera rather than rendering a monitor texture in-world.
    CAMERA1=621; VIEWSCREEN=502
    security_cameras=[]; viewscreens=[]
    for sp in sprites:
        if sp[4]==CAMERA1:
            security_cameras.append((iround_div(sp[0],XY_WORLD_DIV),
                                     iround_div(-sp[1],XY_WORLD_DIV),
                                     clamp8(iround_div(-sp[2],Z_COMPACT_DIV)),
                                     sp[13],(-(sp[15]//8))&255))
        elif sp[4]==VIEWSCREEN:
            viewscreens.append((iround_div(sp[0],XY_WORLD_DIV),
                                iround_div(-sp[1],XY_WORLD_DIV),
                                clamp8(iround_div(-sp[2],Z_COMPACT_DIV)),sp[13],
                                (-(sp[15]//8))&255))

    recip_near8=[min(255,(64*256+vy//2)//vy) for vy in range(65,128)]
    recip_far=[min(255,(64*256+(128+i*4+2)//2)//(128+i*4+2)) for i in range((1024-128)//4)]

    # Two bits per sector let the renderer read back-sector sky/slope state in
    # one LPM instead of loading that sector and then its first wall.
    sector_flag_values=[((1 if (sec[5]&2) else 0) | (2 if (sec[4]&1) else 0)) for sec in sectors]
    sector_flags_packed=[]
    for i in range(0,len(sector_flag_values),4):
        v=0
        for j in range(4):
            if i+j<len(sector_flag_values): v|=(sector_flag_values[i+j]&3)<<(j*2)
        sector_flags_packed.append(v)

    # One mover nibble per sector: 0=static, 1..12=vertical-door ceiling,
    # 13..14=simple elevator floor. This keeps the render/collision hot path
    # O(1) while allowing both SE11 and native lotag-20 doors in E1L1.
    if len(door_configs)>12:
        raise SystemExit('simple Build mover nibble supports <=12 door groups')
    if len(lift_configs)>2:
        raise SystemExit('simple Build mover nibble supports <=2 elevators')
    mover_roles=[0]*len(sectors)
    for sid,idx in door_index.items(): mover_roles[sid]=idx+1
    for idx,(sid,top,bottom,flags) in enumerate(lift_configs): mover_roles[sid]=13+idx
    mover_roles_packed=[]
    for i in range(0,len(mover_roles),2):
        mover_roles_packed.append((mover_roles[i]&15) | (((mover_roles[i+1] if i+1<len(mover_roles) else 0)&15)<<4))

    # Exact reciprocal helper for 16-bit ady / screen-span dx. dx is 1..127;
    # dx=1 is special-cased because 65536 does not fit in uint16_t. Using
    # floor(65536/dx) underestimates the quotient by at most one, so the AVR
    # corrects with one multiply/compare instead of calling libgcc division.
    span_recip16=[65536//d for d in range(2,128)]

    out=f'''/* AUTO-GENERATED static Build map by tools/gen_build_map.py from {args.grp.name}:{args.mapname}.
 * Slopes flattened: {slope_ceil} ceiling at pivot height, {slope_floor} floor at plane midpoint. Only simple lotag-17 floor elevators, SE11 doors, and lotag-20 doors move vertically. */
#ifndef DOOM_RUNTIME_MAP_H
#define DOOM_RUNTIME_MAP_H
#include <avr/pgmspace.h>
#include <stdint.h>
#define DOOM_COMPACT_MAP 1
#define DOOM_BUILD_MAP 1
#define BUILD_COORD_Y_FLIPPED 1
#define DOOM_NODE_DIR8 1
#define DOOM_MAP_NAME "{args.display_name}"
#define DOOM_MAP_CENTER_X {center_world_x}
#define DOOM_MAP_CENTER_Y {center_world_y}
#define DOOM_RUNTIME_PRESCALE {PRESCALE}
#define BUILD_GEOM_PRESCALE {BUILD_GEOM_PRESCALE}
#define BUILD_SECTOR_COUNT {len(sectors)}u
#define BUILD_MAX_SECTOR_WALLS {max_sector_walls}u
#define BUILD_WALL_COUNT {len(simp_walls)}u
#define BUILD_SECTOR_COUNT_OVERFLOW_COUNT {len(count_overflow)}u
#define BUILD_BBOX_SHIFT {bbox_shift}u
#define BUILD_WALL_OWNER_PAGE_COUNT {len(owner_pages)}u
#define BUILD_TERMINAL_ISLAND_COUNT {sum(terminal_island)}u
#define BUILD_COMPLEX_SECTOR_COUNT {len(complex_sectors)}u
#define BUILD_INNER_WALL_COUNT {sum(inner_wall)}u
#define BUILD_INNER_RUN_COUNT {len(inner_runs)}u
#define BUILD_RENDER_BSP_AVAILABLE 0
#define BUILD_RENDER_BSP_NODE_COUNT {len(render_bsp['nodes'])}u
#define BUILD_RENDER_BSP_LEAF_COUNT {len(render_bsp['leaves'])}u
#define BUILD_RENDER_BSP_SEGREF_COUNT {len(render_bsp['seg_refs'])}u
#define BUILD_RENDER_BSP_FRAGMENT_COUNT {len(render_bsp['fragments'])}u
#define BUILD_RENDER_BSP_RANGE_COUNT {render_bsp['range_count']}u
#define BUILD_RENDER_BSP_SECTOR_RANGE_ID_COUNT {len(render_bsp['sector_range_ids'])}u
#define BUILD_RENDER_BSP_ROOT {render_bsp['root']}u
#define BUILD_RENDER_BSP_LEAF_FLAG 0x80u
#define BUILD_WALL_SOLID_SECTOR 0x01ffu
#define BUILD_WALL_LOOP_END 0x0200u
#define BUILD_TRANSPORT_COUNT {len(transport)}u
#define BUILD_TRANSPORT_ENTRY_MASK {transport_entry_mask}u
#define BUILD_SIMPLE_DOOR_COUNT {len(door_configs)}u
#define BUILD_DOOR_USE_COUNT {len(door_uses)}u
#define BUILD_LIFT_USE_COUNT {len(lift_uses)}u
#define BUILD_MIRROR_COUNT {len(mirrors)}u
#define BUILD_SWITCH_COUNT {len(switches)}u
#define BUILD_SECURITY_CAMERA_COUNT {len(security_cameras)}u
#define BUILD_VIEWSCREEN_COUNT {len(viewscreens)}u
#define DOOM_VERTEX_COUNT BUILD_WALL_COUNT
#define DOOM_SEG_COUNT BUILD_WALL_COUNT
#define DOOM_SSECTOR_COUNT BUILD_SECTOR_COUNT
#define DOOM_NODE_COUNT 1u
#define DOOM_COLLISION_EDGE_COUNT 0u
#define DOOM_DOOR_COUNT BUILD_SIMPLE_DOOR_COUNT
#define DOOM_DOOR_STORAGE_COUNT (BUILD_SIMPLE_DOOR_COUNT ? BUILD_SIMPLE_DOOR_COUNT : 1u)
#define DOOM_DOOR_TRIGGER_COUNT 0u
#define DOOM_DOOR_USE_GROUP_COUNT 0u
#define DOOM_DOOR_WALK_GROUP_COUNT 0u
#define DOOM_DOOR_SHOOT_GROUP_COUNT 0u
#define DOOM_DOOR_STAY_MASK {((1<<len(door_configs))-1) if door_configs else 0}u
#define DOOM_LIFT_COUNT {len(lift_configs)}u
#define DOOM_LIFT_STORAGE_COUNT (DOOM_LIFT_COUNT ? DOOM_LIFT_COUNT : 1u)
#define DOOM_LIFT_TRIGGER_COUNT 0u
#define DOOM_PICKUP_COUNT 0u
#define DOOM_TELEPORT_COUNT 0u
/* Existing bot graph uses byte sector IDs; Build E1L1 keeps bots in direct-steer mode for this renderer pass. */
#define DOOM_SECTOR_COUNT 1u
#define DOOM_NAV_EDGE_COUNT 0u
#define DOOM_DM_START_COUNT {len(dm)}u
#define DOOM_BSP_ROOT (DOOM_NF_SUBSECTOR|0u)
#define DOOM_NF_SUBSECTOR 0x8000u
#define DOOM_SEG_SOLID 0x01u
#define DOOM_SEG_NOVT1 0x02u
#define DOOM_SEG_NOVT2 0x04u
#define DOOM_SEG_TWOSIDED 0x08u
#define DOOM_SEG_LIFT_ID_MASK 0x70u
#define DOOM_SEG_LIFT_BACK 0x80u
#define DOOM_EYE_HEIGHT_PS 6
#define DOOM_SPAWN_X {dm[0][0]}
#define DOOM_SPAWN_Y {dm[0][1]}
#define DOOM_SPAWN_ANGLE {dm[0][2]}u
#define DOOM_PICKUP_SSG 0u
#define DOOM_PICKUP_ROCKET_WEAPON 1u
#define DOOM_PICKUP_PLASMA_WEAPON 2u
#define DOOM_PICKUP_CHAINGUN 3u
#define DOOM_PICKUP_SHELLS 4u
#define DOOM_PICKUP_SHELL_BOX 5u
#define DOOM_PICKUP_ROCKET 6u
#define DOOM_PICKUP_ROCKET_BOX 7u
#define DOOM_PICKUP_CELL 8u
#define DOOM_PICKUP_CELL_PACK 9u
#define DOOM_PICKUP_BULLETS 10u
#define DOOM_PICKUP_BULLET_BOX 11u
#define DOOM_PICKUP_STIM 12u
#define DOOM_PICKUP_MEDI 13u
#define DOOM_PICKUP_ARMOR 14u
#define DOOM_PICKUP_MEGA_ARMOR 15u
#ifndef DOOM_DOOR_STORAGE_COUNT
#define DOOM_DOOR_STORAGE_COUNT 1u
#endif
#ifndef DOOM_LIFT_STORAGE_COUNT
#define DOOM_LIFT_STORAGE_COUNT 1u
#endif
#ifndef DOOM_PICKUP_STORAGE_COUNT
#define DOOM_PICKUP_STORAGE_COUNT 1u
#endif

typedef struct __attribute__((packed)) {{ uint8_t b0,b1,b2,b3; }} BuildWall;
typedef struct __attribute__((packed)) {{ uint8_t b0,b1,b2,b3; }} BuildSector;
typedef struct __attribute__((packed)) {{ int8_t minx,maxx,miny,maxy; }} BuildSectorBBox;
typedef struct __attribute__((packed)) {{ uint16_t first; uint8_t count; }} BuildInnerRun;
typedef struct __attribute__((packed)) {{ uint16_t splitter; int8_t splitter2_delta; uint8_t front,back; uint16_t range; }} BuildBspNode;
typedef struct __attribute__((packed)) {{ uint16_t wall; uint8_t t0,t1; }} BuildBspFragment;
typedef struct __attribute__((packed)) {{ uint16_t sector; int16_t x,y; int8_t z; uint8_t pair; }} BuildTransport;
typedef struct __attribute__((packed)) {{ int16_t x,y; uint16_t mask; }} BuildDoorUse;
typedef struct __attribute__((packed)) {{ int16_t x,y; uint8_t lift; }} BuildLiftUse;
typedef struct __attribute__((packed)) {{ int16_t x1,y1,x2,y2; uint16_t front,mirror; uint8_t axis; }} BuildMirror;
typedef struct __attribute__((packed)) {{ int16_t x,y; uint16_t sector; int8_t z; uint8_t kind; }} BuildSwitch;
typedef struct __attribute__((packed)) {{ int16_t x,y; uint16_t sector; int8_t z; uint8_t angle; }} BuildViewscreen;
typedef struct __attribute__((packed)) {{ int16_t x,y; uint16_t sector; int8_t z; uint8_t angle; }} BuildSecurityCamera;
typedef struct __attribute__((packed)) {{ uint8_t b0,b1,b2; }} DoomVertex;
typedef struct __attribute__((packed)) {{ uint8_t vb0,vb1,vb2; int8_t ff,fc,bf,bc; uint8_t flags,door_roles; }} DoomSeg;
typedef uint16_t DoomSubsector;
typedef struct __attribute__((packed)) {{ uint8_t b0,b1,b2; }} DoomCollisionEdge;
typedef struct __attribute__((packed)) {{ uint8_t sector; int8_t floor,closed,opened; }} DoomDoorConfig;
typedef struct __attribute__((packed)) {{ uint16_t v1,v2; uint8_t door; }} DoomDoorTrigger;
typedef struct __attribute__((packed)) {{ uint16_t v1,v2,mask; }} DoomDoorGroupTrigger;
typedef struct __attribute__((packed)) {{ uint16_t sector; int8_t top,bottom; uint8_t flags; }} DoomLiftConfig;
typedef struct __attribute__((packed)) {{ uint16_t v1,v2; uint8_t flags; }} DoomLiftTrigger;
typedef struct __attribute__((packed)) {{ int16_t x,y; uint16_t ss; uint8_t kind; }} DoomPickup;
typedef struct __attribute__((packed)) {{ uint16_t v1,v2; int16_t x,y; uint8_t angle,flags; }} DoomTeleportTrigger;
typedef struct __attribute__((packed)) {{ uint8_t neighbour,b0,b1,b2; }} DoomNavEdge;
typedef struct __attribute__((packed)) {{ int16_t x,y; uint8_t angle; }} DoomDeathmatchStart;
typedef struct __attribute__((packed)) {{ int16_t x,y; int8_t dx,dy; uint8_t cb0,cb1,cb2; }} DoomNode;

static const BuildWall build_walls[BUILD_WALL_COUNT] PROGMEM = {{
{chr(10).join(wall_text)}
}};
static const BuildSector build_sectors[BUILD_SECTOR_COUNT] PROGMEM = {{
{chr(10).join(sector_text)}
}};
static const uint16_t build_sector_count_overflow[{max(1,len(count_overflow))}] PROGMEM = {{
{chr(10).join(overflow_text)}
}};
static const BuildSectorBBox build_sector_bbox[BUILD_SECTOR_COUNT] PROGMEM = {{
{chr(10).join(bbox_text)}
}};
/* Fast source-wall owner hint: one starting sector for each 16-wall page. */
static const uint16_t build_wall_owner_page[BUILD_WALL_OWNER_PAGE_COUNT] PROGMEM = {{
{chr(10).join(owner_page_text)}
}};
/* Sector -> render-BSP range memberships. Packed index = first11 | count5. */
static const uint16_t build_sector_bsp_range_index[BUILD_SECTOR_COUNT] PROGMEM = {{
{chr(10).join(bsp_sector_range_index_text)}
}};
static const uint8_t build_sector_bsp_range_ids[BUILD_RENDER_BSP_SECTOR_RANGE_ID_COUNT] PROGMEM = {{
{chr(10).join(bsp_sector_range_id_text)}
}};
/* Parent node for each node/leaf range id; 0xff marks the root. */
static const uint8_t build_bsp_range_parent[BUILD_RENDER_BSP_RANGE_COUNT] PROGMEM = {{
{chr(10).join(bsp_range_parent_text)}
}};
/* Render-only BSP. Segment refs are full source-wall ids or bit15|fragment. */
static const BuildBspNode build_bsp_nodes[BUILD_RENDER_BSP_NODE_COUNT] PROGMEM = {{
{chr(10).join(bsp_node_text)}
}};
static const uint16_t build_bsp_leaves[BUILD_RENDER_BSP_LEAF_COUNT] PROGMEM = {{
{chr(10).join(bsp_leaf_text)}
}};
static const uint16_t build_bsp_segrefs[BUILD_RENDER_BSP_SEGREF_COUNT] PROGMEM = {{
{chr(10).join(bsp_ref_text)}
}};
static const BuildBspFragment build_bsp_fragments[BUILD_RENDER_BSP_FRAGMENT_COUNT ? BUILD_RENDER_BSP_FRAGMENT_COUNT : 1u] PROGMEM = {{
{chr(10).join(bsp_frag_text) if bsp_frag_text else '    {0u,0u,128u},'}
}};
/* 2 bits/sector: bit0=flattened floor was sloped, bit1=parallax sky ceiling. */
static const uint8_t build_sector_flags[(BUILD_SECTOR_COUNT+3u)/4u] PROGMEM = {{
{rows(sector_flags_packed,16,lambda v:str(v)+'u')}
}};
/* One bit/sector: terminal island whose every wall returns to one parent. */
static const uint8_t build_terminal_island[(BUILD_SECTOR_COUNT+7u)/8u] PROGMEM = {{
{rows(terminal_island_packed,16,lambda v:str(v)+'u')}
}};
/* Multi-loop sectors may be revisited through one additional portal window.
 * Low 9 bits are the sector ID; the otherwise-unused high 7 bits hold the
 * first inner-run index for that sector.  This folds the inner-run offset table
 * into data the renderer already binary-searches. */
static const uint16_t build_complex_sector_ids[BUILD_COMPLEX_SECTOR_COUNT ? BUILD_COMPLEX_SECTOR_COUNT : 1u] PROGMEM = {{
{chr(10).join(f'    {(sid | (complex_inner_offsets[i]<<9))}u,' for i,sid in enumerate(complex_sectors)) if complex_sectors else '    0u,'}
}};
/* Hole/island walls occur in only a few contiguous runs.  This compact
 * representation replaces the old one-bit-per-wall table. */
static const BuildInnerRun build_inner_runs[BUILD_INNER_RUN_COUNT ? BUILD_INNER_RUN_COUNT : 1u] PROGMEM = {{
{chr(10).join(f'    {{{first}u,{count}u}},' for first,count in inner_runs) if inner_runs else '    {0u,0u},'}
}};
/* Two 4-bit mover roles per byte: 1..12=door, 13..14=elevator. */
static const uint8_t build_sector_mover_role[(BUILD_SECTOR_COUNT+1u)/2u] PROGMEM = {{
{rows(mover_roles_packed,16,lambda v:str(v)+'u')}
}};
static const BuildTransport build_transports[BUILD_TRANSPORT_COUNT ? BUILD_TRANSPORT_COUNT : 1u] PROGMEM = {{
{chr(10).join(f'    {{{sec}u,{x},{y},{z},{pair}u}},' for x,y,z,sec,pair in transport) if transport else '    {0u,0,0,0,0u},'}
}};
static const uint16_t build_door_sector[BUILD_SIMPLE_DOOR_COUNT ? BUILD_SIMPLE_DOOR_COUNT : 1u] PROGMEM = {{
{chr(10).join(f'    {sid}u,' for sid,_,_,_ in door_configs) if door_configs else '    0u,'}
}};
static const BuildDoorUse build_door_uses[BUILD_DOOR_USE_COUNT ? BUILD_DOOR_USE_COUNT : 1u] PROGMEM = {{
{chr(10).join(f'    {{{x},{y},{mask}u}},' for x,y,mask in door_uses) if door_uses else '    {0,0,0u},'}
}};
static const BuildLiftUse build_lift_uses[BUILD_LIFT_USE_COUNT ? BUILD_LIFT_USE_COUNT : 1u] PROGMEM = {{
{chr(10).join(f'    {{{x},{y},{idx}u}},' for x,y,idx in lift_uses) if lift_uses else '    {0,0,0u},'}
}};
static const BuildMirror build_mirrors[BUILD_MIRROR_COUNT ? BUILD_MIRROR_COUNT : 1u] PROGMEM = {{
{chr(10).join(f'    {{{x1},{y1},{x2},{y2},{front}u,{mirror}u,{axis}u}},' for x1,y1,x2,y2,front,mirror,axis in mirrors) if mirrors else '    {0,0,0,0,0u,0u,0u},'}
}};
static const BuildSwitch build_switches[BUILD_SWITCH_COUNT ? BUILD_SWITCH_COUNT : 1u] PROGMEM = {{
{chr(10).join(f'    {{{x},{y},{sec}u,{z},{kind}u}},' for x,y,z,sec,kind in switches) if switches else '    {0,0,0u,0,0u},'}
}};
static const BuildViewscreen build_viewscreens[BUILD_VIEWSCREEN_COUNT ? BUILD_VIEWSCREEN_COUNT : 1u] PROGMEM = {{
{chr(10).join(f'    {{{x},{y},{sec}u,{z},{a}u}},' for x,y,z,sec,a in viewscreens) if viewscreens else '    {0,0,0u,0,0u},'}
}};
static const BuildSecurityCamera build_security_cameras[BUILD_SECURITY_CAMERA_COUNT ? BUILD_SECURITY_CAMERA_COUNT : 1u] PROGMEM = {{
{chr(10).join(f'    {{{x},{y},{sec}u,{z},{a}u}},' for x,y,z,sec,a in security_cameras) if security_cameras else '    {0,0,0u,0,0u},'}
}};
static const DoomDeathmatchStart doom_dm_starts[DOOM_DM_START_COUNT] PROGMEM = {{
{chr(10).join(f'    {{{x},{y},{a}u}},' for x,y,a in dm)}
}};
/* Dummy tables keep unchanged Doom gameplay helpers linkable; Build-specific paths do not read them. */
static const DoomNode doom_nodes[1] PROGMEM = {{{{0,0,0,0,0u,0u,0u}}}};
static const DoomCollisionEdge doom_collision_edges[1] PROGMEM = {{{{0u,0u,0u}}}};
static const DoomDoorConfig doom_doors[DOOM_DOOR_STORAGE_COUNT] PROGMEM = {{
{chr(10).join(f'    {{{sid & 255}u,{floor},{closed},{opened}}},' for sid,floor,closed,opened in door_configs) if door_configs else '    {0u,0,0,0},'}
}};
static const DoomDoorTrigger doom_door_triggers[1] PROGMEM = {{{{0u,0u,0u}}}};
static const DoomDoorGroupTrigger doom_door_use_groups[1] PROGMEM = {{{{0u,0u,0u}}}};
static const DoomDoorGroupTrigger doom_door_walk_groups[1] PROGMEM = {{{{0u,0u,0u}}}};
static const DoomDoorGroupTrigger doom_door_shoot_groups[1] PROGMEM = {{{{0u,0u,0u}}}};
static const DoomLiftConfig doom_lifts[DOOM_LIFT_STORAGE_COUNT] PROGMEM = {{
{chr(10).join(f'    {{{sid}u,{top},{bottom},{flags}u}},' for sid,top,bottom,flags in lift_configs) if lift_configs else '    {0u,0,0,0u},'}
}};
static const DoomLiftTrigger doom_lift_triggers[1] PROGMEM = {{{{0u,0u,0u}}}};
static const DoomPickup doom_pickups[1] PROGMEM = {{{{0,0,0u,0u}}}};
static const DoomTeleportTrigger doom_teleports[1] PROGMEM = {{{{0u,0u,0,0,0u,0u}}}};
static const uint16_t doom_nav_offsets[2] PROGMEM = {{0u,0u}};
static const DoomNavEdge doom_nav_edges[1] PROGMEM = {{{{0u,0u,0u,0u}}}};
static const uint8_t doom_ss_sector[1] PROGMEM = {{0u}};

static const int16_t doom_sin_q[65] PROGMEM = {{
{rows(sin_q,12)}
}};
static const uint16_t doom_recip_near16[65] PROGMEM = {{
{rows(recip_near16,12,lambda v:str(v)+'u')}
}};
static const uint8_t doom_recip_near8[63] PROGMEM = {{
{rows(recip_near8,16,lambda v:str(v)+'u')}
}};
static const uint8_t doom_recip_far[224] PROGMEM = {{
{rows(recip_far,16,lambda v:str(v)+'u')}
}};
static const uint16_t build_span_recip16[126] PROGMEM = {{
{rows(span_recip16,12,lambda v:str(v)+'u')}
}};
#endif
'''
    args.output.parent.mkdir(parents=True,exist_ok=True)
    args.output.write_text(out)
    hot_lookup_bytes=len(sector_flags_packed)+len(terminal_island_packed)+len(inner_runs)*3+len(complex_sectors)*2+len(mover_roles_packed)+len(span_recip16)*2
    static_bytes=(len(simp_walls)*4 + len(sectors)*8 + len(count_overflow)*2 +
                  len(transport)*8 + len(door_configs)*2 + len(door_uses)*6 + len(lift_configs)*5 + len(lift_uses)*5 +
                  len(door_configs)*4 + len(dm)*5 + len(mirrors)*13 + len(switches)*8 + len(viewscreens)*8 + 2*2 + 4 + hot_lookup_bytes)
    old_static_bytes=len(walls)*5+len(sectors)*11+len(dm)*5+2*2+4
    projection_bytes=65*2+63+224+65*2  # projection reciprocal tables + quarter-wave sine
    old_projection_bytes=128*2+224*2+65*2
    render_bsp_bytes=(len(render_bsp['nodes'])*7 + len(render_bsp['leaves'])*2 +
                      len(render_bsp['seg_refs'])*2 + len(render_bsp['fragments'])*4 +
                      len(owner_pages)*2 + len(render_bsp['sector_range_index'])*2 +
                      len(render_bsp['sector_range_ids']) + len(render_bsp['range_parent']))
    print(f'{args.mapname}: {len(sectors)} sectors, {len(walls)} source walls -> {len(simp_walls)} compact walls, {len(sprites)} sprites')
    print(f'compact simplification: removed {removed_zero} zero-length + {removed_collinear} collinear walls')
    print(f'flattened slopes: {slope_ceil} ceiling, {slope_floor} floor; parallax sky ceilings: {sky_ceil}')
    print(f'mirrors: {len(mirrors)} render portals; other masked walls retain blocking')
    print(f'SE 7 static transporters: {len(transport)}')
    print(f'Vertical doors: {len(swing_sectors)} SE11 leaves in {len(swing_hitags)} groups + {len(lotag20_sectors)} native lotag-20 doors = {len(door_configs)} groups')
    if removed_swing_hitags: print(f'Removed E1L1 bathroom stall swing groups: {sorted(removed_swing_hitags)}')
    print(f'Lotag-17 simple elevators: {len(lift_configs)}')
    print(f'Wall switches/buttons retained: {len(switches)} (exit buttons: {sum(1 for s in switches if s[4])})')
    print(f'Security cameras/viewscreens indexed: {len(security_cameras)}/{len(viewscreens)}')
    if low_portal_repairs:
        print(f'Low-clearance slope portals repaired: {len(low_portal_repairs)}')
    print(f'terminal island sectors (redundant render traversal): {sum(terminal_island)}')
    print(f'multi-loop sectors eligible for second portal window: {len(complex_sectors)}')
    print(f'SE 7 one-way entry mask: 0x{transport_entry_mask:x}')
    print(f'deathmatch starts: {len(dm)}')
    print(f'large-sector count overflows: {len(count_overflow)}; bbox shift: {bbox_shift}')
    print(f'packed Build geometry/start estimate: {static_bytes} bytes before shared trig tables')
    print(f'pass27 equivalent: {old_static_bytes} bytes; saved: {old_static_bytes-static_bytes} bytes')
    print(f'projection tables: {old_projection_bytes} -> {projection_bytes} bytes; saved: {old_projection_bytes-projection_bytes} bytes')
    print(f'Build hot lookup tables: {hot_lookup_bytes} bytes (sector flags + terminal islands + inner-loop order hints + mover roles + span reciprocals)')
    print(f'render-only BSP: {render_bsp["physical_count"]} unique physical edges -> {len(render_bsp["seg_refs"])} BSP refs, {len(render_bsp["nodes"])} nodes/{len(render_bsp["leaves"])} leaves, {len(render_bsp["fragments"])} fragments')
    print(f'render-only BSP + owner/PVS hints: {render_bsp_bytes} bytes')
    print(f'render BSP sector-range memberships: {len(render_bsp["sector_range_ids"])} ids across {render_bsp["range_count"]} ranges')
    print(f'combined generated data: {old_static_bytes+old_projection_bytes} -> {static_bytes+projection_bytes} bytes gameplay/projection (+{render_bsp_bytes} render BSP); saved before BSP: {(old_static_bytes+old_projection_bytes)-(static_bytes+projection_bytes)} bytes')
    print(f'wrote {args.output}')

if __name__=='__main__': main()
