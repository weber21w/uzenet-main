#!/usr/bin/env python3
"""Generate one compact Uzebox DoomWireframe map header from a Doom-format IWAD.

Accepts PC and Jaguar Doom WADs. Jaguar directory/header fields are big-endian;
compressed lumps are decoded before the compact map packer runs.
"""
from __future__ import annotations
import argparse, math, struct
from pathlib import Path

PRESCALE = 8
ASPECT_NUM = 6
ASPECT_DEN = 5
DAMAGE_SPECIALS = {4, 5, 7, 16}
# Door actions use the same supported runtime mover. Blazing variants are
# normalized to its speed while preserving USE/WALK and wait/stay behavior.
# Manual specials target the sector immediately behind the used linedef.
MANUAL_DOOR_WAIT_SPECIALS = {1, 26, 27, 28, 117}
MANUAL_DOOR_STAY_SPECIALS = {31, 32, 33, 34, 118}
# Tagged specials target every sector carrying the linedef tag.
TAG_DOOR_STAY_WALK_SPECIALS = {2, 86, 106, 109}
TAG_DOOR_WAIT_WALK_SPECIALS = {4, 90, 105, 108}
TAG_DOOR_STAY_USE_SPECIALS = {61, 103, 112, 115}
TAG_DOOR_STAY_SHOOT_SPECIALS = {46}
TAG_DOOR_WAIT_USE_SPECIALS = {63, 111, 114}
MANUAL_DOOR_SPECIALS = MANUAL_DOOR_WAIT_SPECIALS | MANUAL_DOOR_STAY_SPECIALS
TAG_DOOR_SPECIALS = (TAG_DOOR_STAY_WALK_SPECIALS | TAG_DOOR_WAIT_WALK_SPECIALS |
                     TAG_DOOR_STAY_USE_SPECIALS | TAG_DOOR_WAIT_USE_SPECIALS |
                     TAG_DOOR_STAY_SHOOT_SPECIALS)
DOOR_SPECIALS = MANUAL_DOOR_SPECIALS | TAG_DOOR_SPECIALS

# door set cannot fit the compact 4-bit per-side door role (currently E1M3).
LEGACY_DOOR_SPECIALS = {1, 26, 27, 28, 31, 46, 61, 63, 86, 90, 103, 109, 117, 118}

# Classic platform/lift family: lower to lowest neighboring floor, wait, return.
LIFT_WALK_SPECIALS = {10, 88, 120, 121}
LIFT_USE_SPECIALS = {21, 62, 122, 123}
# One-shot permanent floor lowers. Type 23 lowers to the lowest neighboring
# floor; type 102 lowers to the highest neighboring floor. Keep those target
# rules separate even though both are S1/USE actions at runtime.
LOWER_STAY_WALK_SPECIALS = {36}
LOWER_LOWEST_STAY_USE_SPECIALS = {23}
LOWER_HIGHEST_STAY_USE_SPECIALS = {102}
LOWER_STAY_USE_SPECIALS = LOWER_LOWEST_STAY_USE_SPECIALS | LOWER_HIGHEST_STAY_USE_SPECIALS
LIFT_SPECIALS = LIFT_WALK_SPECIALS | LIFT_USE_SPECIALS
MOVER_FLOOR_SPECIALS = LIFT_SPECIALS | LOWER_STAY_WALK_SPECIALS | LOWER_STAY_USE_SPECIALS
# Standard player teleports used by classic Doom-format maps. 39 is W1, 97 is WR.
TELEPORT_SPECIALS = {39, 97}

# Only the arsenal represented by the Uzebox deathmatch build is imported.
PK_SSG=0
PK_ROCKET_WEAPON=1
PK_PLASMA_WEAPON=2
PK_CHAINGUN=3
PK_SHELLS=4
PK_SHELL_BOX=5
PK_ROCKET=6
PK_ROCKET_BOX=7
PK_CELL=8
PK_CELL_PACK=9
PK_BULLETS=10
PK_BULLET_BOX=11
PK_STIM=12
PK_MEDI=13
PK_ARMOR=14
PK_MEGA_ARMOR=15
PK_SOULSPHERE=16
PK_MEGASPHERE=17
PICKUP_KIND_BY_THING={
    82:PK_SSG, 2001:PK_SSG,
    2003:PK_ROCKET_WEAPON, 2004:PK_PLASMA_WEAPON, 2002:PK_CHAINGUN,
    2008:PK_SHELLS, 2049:PK_SHELL_BOX,
    2010:PK_ROCKET, 2046:PK_ROCKET_BOX,
    2047:PK_CELL, 17:PK_CELL_PACK,
    2007:PK_BULLETS, 2048:PK_BULLET_BOX,
    2011:PK_STIM, 2012:PK_MEDI,
    2018:PK_ARMOR, 2019:PK_MEGA_ARMOR,
    2013:PK_SOULSPHERE, 83:PK_MEGASPHERE,
}

SF_SOLID=1
SF_NOVT1=2
SF_NOVT2=4
SF_TWOSIDED=8

# Render-only sky metadata. These bits never affect collision. Four fit in the
# unused high nibble of DoomSeg.flags; LOWER_SKY uses spare bit 20 of the
# compact v1/v2 word, so sky suppression adds no bytes to a seg record.
RF_FRONT_CEIL_SKY=0x01
RF_BACK_CEIL_SKY=0x02
RF_UPPER_SKY=0x04
RF_MID_SKY=0x08
RF_LOWER_SKY=0x10

def sky_name(raw: bytes) -> bool:
    name=raw.split(b'\0',1)[0].decode('ascii','ignore').upper()
    return name.startswith('SKY') or name.startswith('F_SKY')

def switch_name(raw: bytes) -> bool:
    name=raw.split(b'\0',1)[0].decode('ascii','ignore').upper()
    return name.startswith('SW1') or name.startswith('SW2')


def jaguar_lzss_decode(src: bytes) -> bytes:
    """Decode the LZSS stream used by Jaguar Doom compressed WAD lumps."""
    n=4096
    text=bytearray(n+15)
    r=n-16
    out=bytearray()
    si=0
    flags=0
    while True:
        flags >>= 1
        if (flags & 0x100)==0:
            if si>=len(src): raise SystemExit('truncated Jaguar LZSS flag byte')
            flags=src[si] | 0xff00; si+=1
        if not (flags & 1):
            if si>=len(src): raise SystemExit('truncated Jaguar LZSS literal')
            c=src[si]; si+=1
            out.append(c); text[r]=c; r=(r+1)&(n-1)
        else:
            if si+1>=len(src): raise SystemExit('truncated Jaguar LZSS match')
            i=src[si]; j=src[si+1]; si+=2
            i=(i<<4)|(j>>4)
            length=(j&0x0f)+1
            if length==1: return bytes(out)
            start=r
            for k in range(length):
                c=text[(start-i-1+k)&(n-1)]
                out.append(c); text[r]=c; r=(r+1)&(n-1)


def load_wad(path: Path):
    data=path.read_bytes()
    if len(data)<12: raise SystemExit(f'{path}: truncated WAD')
    magic=data[:4]
    if magic not in (b'IWAD',b'PWAD'):
        raise SystemExit(f'{path}: not a Doom WAD ({magic!r})')

    # PC WADs use little-endian header/directory fields. Jaguar Doom keeps the
    # map payload records little-endian but stores the WAD header/directory in
    # big-endian form and marks compressed lumps with bit 7 of the first name
    # byte. Detect the directory encoding from which interpretation is sane.
    le_num,le_ofs=struct.unpack_from('<II',data,4)
    be_num,be_ofs=struct.unpack_from('>II',data,4)
    le_ok=(le_num<100000 and 12<=le_ofs<=len(data) and le_ofs+le_num*16<=len(data))
    be_ok=(be_num<100000 and 12<=be_ofs<=len(data) and be_ofs+be_num*16<=len(data))
    if le_ok:
        numlumps,dirofs,endian,jaguar=le_num,le_ofs,'<',False
    elif be_ok:
        numlumps,dirofs,endian,jaguar=be_num,be_ofs,'>',True
    else:
        raise SystemExit(f'{path}: invalid WAD directory')

    rawdir=[]
    for i in range(numlumps):
        off=dirofs+i*16
        fpos,size=struct.unpack_from(endian+'II',data,off)
        rawname=data[off+8:off+16]
        compressed=bool(jaguar and (rawname[0]&0x80))
        if compressed: rawname=bytes([rawname[0]&0x7f])+rawname[1:]
        name=rawname.split(b'\0')[0].decode('ascii','replace')
        rawdir.append((name,fpos,size,compressed))

    # Compressed Jaguar directory sizes are uncompressed sizes. The physical
    # compressed stream ends at the next lump file position and carries its own
    # terminating LZSS marker.
    positions=sorted(set([d[1] for d in rawdir]+[dirofs]))
    nextpos={positions[i]:positions[i+1] for i in range(len(positions)-1)}
    directory=[]
    for name,fpos,size,compressed in rawdir:
        if fpos<0 or fpos>len(data): raise SystemExit(f'{path}: bad lump {name} offset')
        if compressed:
            end=nextpos.get(fpos,dirofs)
            payload=jaguar_lzss_decode(data[fpos:end])
            if len(payload)!=size:
                raise SystemExit(f'{path}:{name}: Jaguar decode produced {len(payload)} bytes, expected {size}')
        else:
            payload=data[fpos:fpos+size]
            if len(payload)!=size: raise SystemExit(f'{path}:{name}: truncated lump')
        directory.append((name,payload))
    return directory,jaguar


def find_map_lumps(directory,mapname):
    for i,(name,_) in enumerate(directory):
        if name==mapname:
            return {directory[i+j][0]:directory[i+j][1]
                    for j in range(1,min(11,len(directory)-i))}
    raise SystemExit(f'map {mapname} not found')


def parse_lump(lumps,name,fmt):
    if name not in lumps: raise SystemExit(f'map is missing {name}')
    payload=lumps[name]; sz=struct.calcsize(fmt)
    if len(payload)%sz: raise SystemExit(f'{name}: size {len(payload)} is not a multiple of {sz}')
    return [struct.unpack_from(fmt,payload,i*sz) for i in range(len(payload)//sz)]


def round_div(v,d):
    if v>=0: return (v+d//2)//d
    return -((-v+d//2)//d)


def prescale_height(h):
    return round_div(h*ASPECT_NUM,PRESCALE*ASPECT_DEN)


def rows(vals,n,fmt=str):
    if not vals: return '    0,'
    return '\n'.join('    '+', '.join(fmt(v) for v in vals[i:i+n])+','
                     for i in range(0,len(vals),n))


def e1m1_courtyard_window(a,b):
    """Jaguar MAP01's two courtyard-facing window groups, centered /8 XY.

    Remove only ML_BLOCKING; normal sill and headroom collision remains.
    Includes both faces and node-builder splits of the eastern window.
    """
    return a[0]==b[0] and a[0] in (-22,152,154) and 12<=min(a[1],b[1])<max(a[1],b[1])<=44


def main():
    ap=argparse.ArgumentParser()
    ap.add_argument('--wad',required=True,type=Path)
    ap.add_argument('--map',required=True,dest='mapname')
    ap.add_argument('--output',required=True,type=Path)
    ap.add_argument('--display-name',default=None,help='map name shown by the game; defaults to source lump name')
    ap.add_argument('--vertex-cache-size',type=int,default=0,
                    help='opt-in offline vertex renumbering for a power-of-two view cache (0 keeps source order)')
    ap.add_argument('--layout',choices=('hybrid','size'),default='hybrid',
                    help='hybrid keeps renderer/BSP/collision hot records byte-aligned; size enables maximum bit packing')
    ap.add_argument('--support-output',type=Path,default=None,
                    help='optional external support blob (REJECT + collision blockmap + bot navigation)')
    ap.add_argument('--support-uze-name',default=None,
                    help='8.3 UZE filename used by Petit FatFs to reload the appended dependency')
    args=ap.parse_args()

    directory,jaguar_wad=load_wad(args.wad)
    lumps=find_map_lumps(directory,args.mapname)
    vertexes=parse_lump(lumps,'VERTEXES','<hh')
    linedefs=parse_lump(lumps,'LINEDEFS','<HHHHHHH')
    sidedefs=parse_lump(lumps,'SIDEDEFS','<hh8s8s8sH')
    sectors=parse_lump(lumps,'SECTORS','<hh8s8sHHH')
    raw_segs=parse_lump(lumps,'SEGS','<HHhHHH')

    # MAP01's exit courtyard can be reached through its window. Allow the
    # courtyard-facing side of sector 42 to open its existing switch door too.
    if not jaguar_wad and args.mapname=='MAP01' and args.wad.name.upper()=='DOOM2.WAD':
        ld=linedefs[62]
        assert ld[3]==0 and sidedefs[ld[6]][5]==42
        linedefs[62]=(*ld[:3],31,0,*ld[5:])


    # vertices follow them, so NOVT1/NOVT2 are derivable from a simple vertex
    # index comparison and no longer need to participate in seg-state profiles.
    linedef_vertex_old=set()
    for ld in linedefs: linedef_vertex_old.update((ld[0],ld[1]))
    vertex_order=[i for i in range(len(vertexes)) if i in linedef_vertex_old] + \
                 [i for i in range(len(vertexes)) if i not in linedef_vertex_old]
    if args.vertex_cache_size:
        from vertex_cache_order import cache_order
        vertex_order=cache_order(vertex_order,len(linedef_vertex_old),raw_segs,args.vertex_cache_size)
    old_to_new=[0]*len(vertexes)
    for ni,oi in enumerate(vertex_order): old_to_new[oi]=ni
    vertexes=[vertexes[i] for i in vertex_order]
    linedefs=[(old_to_new[ld[0]],old_to_new[ld[1]],*ld[2:]) for ld in linedefs]
    raw_segs=[(old_to_new[sg[0]],old_to_new[sg[1]],*sg[2:]) for sg in raw_segs]
    line_vertex_count=len(linedef_vertex_old)
    raw_ssecs=parse_lump(lumps,'SSECTORS','<HH')
    nodes=parse_lump(lumps,'NODES','<hhhhhhhhhhhhHH')
    things=parse_lump(lumps,'THINGS','<hhHHH')
    display_name=args.display_name or args.mapname

    if display_name.upper()=='MAP07':
        sectors=[list(s) for s in sectors]
        original=[tuple(s) for s in sectors]
        def map07_neighbours(sec):
            out=set()
            for ld in linedefs:
                ss=[sd for sd in (ld[5],ld[6]) if sd!=0xffff]
                secs=[sidedefs[sd][5] for sd in ss]
                if sec in secs: out.update(x for x in secs if x!=sec)
            return out
        for si,sec in enumerate(sectors):
            nb=map07_neighbours(si)
            if not nb: continue
            if sec[6]==666: sec[0]=min(original[n][0] for n in nb)
            elif sec[6]==667: sec[0]=sec[0]+24
        sectors=[tuple(s) for s in sectors]

    minx=min(v[0] for v in vertexes); maxx=max(v[0] for v in vertexes)
    miny=min(v[1] for v in vertexes); maxy=max(v[1] for v in vertexes)
    center_x=round_div((minx+maxx)//2,PRESCALE)*PRESCALE
    center_y=round_div((miny+maxy)//2,PRESCALE)*PRESCALE
    verts=[(round_div(x-center_x,PRESCALE),round_div(y-center_y,PRESCALE)) for x,y in vertexes]
    fp_sectors=[(prescale_height(s[0]),prescale_height(s[1])) for s in sectors]
    for i,(f,c) in enumerate(fp_sectors):
        if not (-128<=f<=127 and -128<=c<=127):
            raise SystemExit(f'sector {i}: prescaled heights {f},{c} exceed int8')

    def seg_sides(seg):
        ld=linedefs[seg[3]]; right,left=ld[5],ld[6]
        if seg[4]==0:
            front_sd=right
            back_sd=left if left!=0xffff else None
        else:
            front_sd=left if left!=0xffff else right
            back_sd=right if left!=0xffff else None
        front=sidedefs[front_sd][5]
        back=sidedefs[back_sd][5] if back_sd is not None else None
        return front,back,front_sd,back_sd

    def seg_sectors(seg):
        front,back,_,_=seg_sides(seg)
        return front,back

    def seg_render_flags(seg):
        fi,bi,front_sd,_=seg_sides(seg)
        fsky=sky_name(sectors[fi][3])
        bsky=(bi is not None and sky_name(sectors[bi][3]))
        side=sidedefs[front_sd]
        flags=(RF_FRONT_CEIL_SKY if fsky else 0) | (RF_BACK_CEIL_SKY if bsky else 0)
        # Doom's sky hack suppresses an upper wall when both adjacent ceilings
        # are sky, even though the sidedef upper texture itself is not SKY1.
        if sky_name(side[2]) or (fsky and bsky): flags|=RF_UPPER_SKY
        if sky_name(side[4]): flags|=RF_MID_SKY
        if sky_name(side[3]): flags|=RF_LOWER_SKY
        return flags

    def neighbours(sec):
        out=set()
        for ld in linedefs:
            ss=[sd for sd in (ld[5],ld[6]) if sd!=0xffff]
            secs=[sidedefs[sd][5] for sd in ss]
            if sec in secs: out.update(x for x in secs if x!=sec)
        return out


    # nibble-wide representation for maps with <=15 dynamic doors, but permits
    # a wider per-map representation through 31 doors when a level needs it.
    exact_door_secs=set(); exact_door_stay_secs=set()
    for ld in linedefs:
        spec,tag=ld[3],ld[4]
        if spec in MANUAL_DOOR_SPECIALS and ld[6]!=0xffff:
            sec=sidedefs[ld[6]][5]
            exact_door_secs.add(sec)
            if spec in MANUAL_DOOR_STAY_SPECIALS: exact_door_stay_secs.add(sec)
        elif spec in TAG_DOOR_SPECIALS and tag:
            tagged={si for si,sec in enumerate(sectors) if sec[6]==tag}
            exact_door_secs.update(tagged)
            if spec in (TAG_DOOR_STAY_WALK_SPECIALS|TAG_DOOR_STAY_USE_SPECIALS|TAG_DOOR_STAY_SHOOT_SPECIALS):
                exact_door_stay_secs.update(tagged)

    # Prefer the original narrow exact representation when it fits. If it
    # does not, try the legacy adjacent/manual-door subset first (this keeps
    # E1M3 on its established 14-door compact path). Only promote to the wide
    # exact representation when the fallback itself still exceeds 15 doors,
    # as happens on Jaguar E1M5.
    if len(exact_door_secs)<=15:
        exact_tagged_doors=True
        door_secs=set(exact_door_secs)
        door_stay_secs=set(exact_door_stay_secs)
    else:
        fallback_secs=set(); fallback_stay_secs=set()
        for ld in linedefs:
            if ld[3] in LEGACY_DOOR_SPECIALS and ld[6]!=0xffff:
                sec=sidedefs[ld[6]][5]
                fallback_secs.add(sec)
                if ld[3] in (MANUAL_DOOR_STAY_SPECIALS|
                             TAG_DOOR_STAY_WALK_SPECIALS|TAG_DOOR_STAY_USE_SPECIALS):
                    fallback_stay_secs.add(sec)
        if len(fallback_secs)<=15:
            exact_tagged_doors=False
            door_secs=fallback_secs
            door_stay_secs=fallback_stay_secs
        elif len(exact_door_secs)<=31:
            exact_tagged_doors=True
            door_secs=set(exact_door_secs)
            door_stay_secs=set(exact_door_stay_secs)
        else:
            raise SystemExit(f'{args.mapname}: too many exact compact doors ({len(exact_door_secs)})')

    lift_secs=set(); stay_bottom_secs=set(); lower_highest_secs=set(); lower_lowest_secs=set()
    for ld in linedefs:
        spec,tag=ld[3],ld[4]
        if spec in MOVER_FLOOR_SPECIALS and tag:
            tagged={si for si,sec in enumerate(sectors) if sec[6]==tag}
            lift_secs.update(tagged)
            if spec in LOWER_STAY_WALK_SPECIALS:
                stay_bottom_secs.update(tagged)
            elif spec in LOWER_HIGHEST_STAY_USE_SPECIALS:
                stay_bottom_secs.update(tagged)
                lower_highest_secs.update(tagged)
            elif spec in LOWER_LOWEST_STAY_USE_SPECIALS:
                stay_bottom_secs.update(tagged)
                lower_lowest_secs.update(tagged)

    # E1M8's tag-666 barrier is normally lowered by the episode boss-death
    # special. DoomWireframe intentionally has no Baron monsters, so expose the
    # same permanent lower-to-lowest action through a virtual wall switch in
    # the original boss chamber instead of inventing a fake kill counter.
    boss_switch_linedef=None
    boss666_secs=set()
    if display_name=='E1M8':
        boss666_secs={si for si,sec in enumerate(sectors) if sec[6]==666}
        if boss666_secs:
            lift_secs.update(boss666_secs)
            stay_bottom_secs.update(boss666_secs)
            lower_lowest_secs.update(boss666_secs)
            # Small one-sided BRICK01 wall centered between the two original
            # Baron starts in Jaguar MAP08. Selecting by endpoints keeps this
            # independent of the WAD directory/lump ordering.
            boss_switch_points={((384,2856),(448,2856)),((448,2856),(384,2856))}
            for li,ld in enumerate(linedefs):
                if (vertexes[ld[0]],vertexes[ld[1]]) in boss_switch_points:
                    boss_switch_linedef=li
                    break
            if boss_switch_linedef is None:
                raise SystemExit(f'{args.mapname}: could not locate virtual boss-room switch wall')
    door_secs=sorted(door_secs); lift_secs=sorted(lift_secs)
    if len(door_secs)>31: raise SystemExit(f'{args.mapname}: too many compact doors ({len(door_secs)})')
    wide_doors=(len(door_secs)>15)
    # Native-hot catalog builds keep lift IDs in dedicated bytes/masks rather
    # than the legacy three-bit mover nibble. Keep the compact fields as a
    # compatibility shadow, but do not reject otherwise-valid maps here.
    if len(lift_secs)>31: raise SystemExit(f'{args.mapname}: too many native lifts ({len(lift_secs)})')
    door_id_by_sec={sec:i for i,sec in enumerate(door_secs)}
    lift_id_by_sec={sec:i for i,sec in enumerate(lift_secs)}
    dynamic_secs=set(door_secs)|set(lift_secs)

    doors=[]
    for sec in door_secs:
        floor_ps,closed_ps=fp_sectors[sec]; nb=neighbours(sec)
        open_world=min(sectors[n][1] for n in nb)-4 if nb else sectors[sec][1]
        open_ps=max(prescale_height(open_world),closed_ps)
        doors.append((sec,floor_ps,closed_ps,open_ps))
    lifts=[]
    for sec in lift_secs:
        top_ps=fp_sectors[sec][0]; nb=neighbours(sec)
        if sec in lower_highest_secs:
            # Vanilla type 102: S1 lower floor to highest surrounding floor.
            bottom_world=max(sectors[n][0] for n in nb) if nb else sectors[sec][0]
            cfg=0x01  # stay at bottom
        elif sec in lower_lowest_secs:
            # Vanilla type 23 and E1M8's boss-tag 666 adaptation: permanently
            # lower to the lowest surrounding floor.
            bottom_world=min(sectors[n][0] for n in nb) if nb else sectors[sec][0]
            cfg=0x01  # stay at bottom
        elif sec in stay_bottom_secs:
            # Vanilla type 36: W1 turbo lower to 8 above highest neighboring floor.
            bottom_world=(max(sectors[n][0] for n in nb)+8) if nb else sectors[sec][0]
            cfg=0x03  # stay at bottom + fast
        else:
            bottom_world=min(sectors[n][0] for n in nb) if nb else sectors[sec][0]
            cfg=0x00
        bottom_ps=min(top_ps,prescale_height(bottom_world))
        lifts.append((sec,top_ps,bottom_ps,cfg))

    # Original subsector -> sector mapping before stripping invisible segs.
    ss_sector=[]
    for count,first in raw_ssecs:
        ss_sector.append(seg_sectors(raw_segs[first])[0] if count else 0)

    def renderable(seg):
        fi,bi=seg_sectors(seg)
        if fi in dynamic_secs or (bi is not None and bi in dynamic_secs): return True
        if bi is None: return True
        # Doom linedef flag 0x0001 (ML_BLOCKING) is collision semantics even on
        # a visually open/two-sided line. Keep such segs available to the
        # collision table even when the adjoining sector geometry is identical.
        if linedefs[seg[3]][2]&0x0001: return True
        return fp_sectors[fi]!=fp_sectors[bi]

    out_segs=[]; ssecs=[]; merge_count=0
    for count,first in raw_ssecs:
        run=[]
        for ri in range(first,first+count):
            sg=raw_segs[ri]
            if not renderable(sg): continue
            fi,bi=seg_sectors(sg); cur=(sg[0],sg[1],fi,bi,sg[3],seg_render_flags(sg))
            if run:
                a=run[-1]
                if (a[1]==cur[0] and a[2]==cur[2] and a[3]==cur[3] and a[5]==cur[5] and
                    ((linedefs[a[4]][2]^linedefs[cur[4]][2])&0x0001)==0):
                    av1=verts[a[0]]; av2=verts[a[1]]; bv2=verts[cur[1]]
                    if ((av2[0]-av1[0])*(bv2[1]-av1[1]) ==
                        (av2[1]-av1[1])*(bv2[0]-av1[0])):
                        run[-1]=(a[0],cur[1],a[2],a[3],a[4],a[5]); merge_count+=1; continue
            run.append(cur)
        first_out=len(out_segs); out_segs.extend(run)
        if len(run)>31: raise SystemExit('compact subsector has >31 render segs')
        ssecs.append((len(run),first_out))

    linedef_endpoints=set()
    for ld in linedefs: linedef_endpoints.update((ld[0],ld[1]))

    segs=[]; seg_front_lifts=[]; seg_back_lifts=[]; actor_block_flags=[]; collision_by_key={}
    for v1,v2,fi,bi,ldi,render_flags in out_segs:
        ff,fc=fp_sectors[fi]; flags=0
        if bi is None:
            bf=bc=0; flags|=SF_SOLID
        else:
            bf,bc=fp_sectors[bi]; flags|=SF_TWOSIDED
            if bc<=ff or bf>=fc: flags|=SF_SOLID
        if v1 not in linedef_endpoints: flags|=SF_NOVT1
        if v2 not in linedef_endpoints: flags|=SF_NOVT2
        # Lift role uses the otherwise-free high nibble of flags: bits 4..6
        # are lift id+1, bit 7 says the lift is on the back side.
        lf=lift_id_by_sec.get(fi); lb=lift_id_by_sec.get(bi)
        # Native-hot records carry both sides explicitly. The legacy compact
        # high nibble remains only as a best-effort compatibility shadow.
        seg_front_lifts.append(0 if lf is None else lf+1)
        seg_back_lifts.append(0 if lb is None else lb+1)
        if lf is not None and lf<7: flags|=((lf+1)&7)<<4
        elif lb is not None and lb<7: flags|=0x80|(((lb+1)&7)<<4)
        fd=(door_id_by_sec.get(fi,-1)+1) if fi in door_id_by_sec else 0
        bd=(door_id_by_sec.get(bi,-1)+1) if bi in door_id_by_sec else 0
        roles=(fd|(bd<<5)) if wide_doors else ((fd&0x0f)|((bd&0x0f)<<4))
        segs.append((v1,v2,ff,fc,bf,bc,flags,roles,render_flags))
        # ML_BLOCKING on a visually open two-sided line is an ACTOR barrier, not
        # wall geometry. Preserve it separately so players/bots cannot cross it
        # while hitscan/projectiles/LOS still use the actual open aperture.
        courtyard_window=(jaguar_wad and display_name.upper()=='E1M1' and
                          e1m1_courtyard_window(verts[v1],verts[v2]))
        actor_block_flags.append(bool(linedefs[ldi][2]&0x0001) and bool(flags&SF_TWOSIDED) and not bool(flags&SF_SOLID) and not courtyard_window)
        collision_solid=bool(flags&SF_SOLID)
        if collision_solid:

            # reference to one matching render seg instead of repeating the two
            # 10-bit vertex indices in a separate table.  Five high bits retain
            # door+1, so even E1M5's wide-door map fits in one uint16_t.
            key=tuple(sorted((v1,v2))); door=0xff; seg_index=len(segs)-1
            if flags&SF_TWOSIDED:
                if fi in door_id_by_sec: door=door_id_by_sec[fi]
                elif bi in door_id_by_sec: door=door_id_by_sec[bi]
            prev=collision_by_key.get(key)
            if prev is None or (prev[0]==0xff and door!=0xff): collision_by_key[key]=(door,seg_index)
    collision=sorted(((seg_index,door) for door,seg_index in collision_by_key.values()), key=lambda row:row[0])


    # barriers. This remains flash-resident even for external-support builds
    # because movement collision needs it, while projectile/LOS traces do not.
    actor_block_count=sum(1 for v in actor_block_flags if v)
    actor_block_bits=[0]*((len(actor_block_flags)+7)//8) if actor_block_count else []
    for si,blocked in enumerate(actor_block_flags):
        if blocked: actor_block_bits[si>>3]|=1<<(si&7)
    actor_block_text=rows(actor_block_bits,20,lambda v:f'0x{v:02x}u') or '    0u,'

    # Manual doors remain direct one-door USE triggers. Tagged door actions are
    # emitted as masks so one switch/walk line can operate every sector with its tag.
    door_triggers=[]
    door_use_groups=[]
    door_walk_groups=[]
    door_shoot_groups=[]
    for ld in linedefs:
        spec,tag=ld[3],ld[4]
        if exact_tagged_doors:
            if spec in MANUAL_DOOR_SPECIALS and ld[6]!=0xffff:
                sec=sidedefs[ld[6]][5]
                if sec in door_id_by_sec:
                    door_triggers.append((ld[0],ld[1],door_id_by_sec[sec]))
            elif spec in TAG_DOOR_SPECIALS and tag:
                mask=0
                for sec in door_secs:
                    if sectors[sec][6]==tag: mask|=1<<door_id_by_sec[sec]
                if mask:
                    row=(ld[0],ld[1],mask)
                    if spec in (TAG_DOOR_STAY_USE_SPECIALS|TAG_DOOR_WAIT_USE_SPECIALS):
                        door_use_groups.append(row)
                    elif spec in TAG_DOOR_STAY_SHOOT_SPECIALS:
                        door_shoot_groups.append(row)
                    else:
                        door_walk_groups.append(row)
        elif spec in LEGACY_DOOR_SPECIALS and ld[6]!=0xffff:
            sec=sidedefs[ld[6]][5]
            if sec in door_id_by_sec:
                door_triggers.append((ld[0],ld[1],door_id_by_sec[sec]))

    lift_triggers=[]; lift_trigger_native=[]
    for ld in linedefs:
        if ld[3] not in MOVER_FLOOR_SPECIALS or not ld[4]: continue
        mask=0
        for sec in lift_secs:
            if sectors[sec][6]==ld[4]: mask|=1<<lift_id_by_sec[sec]
        if mask:
            use=1 if ld[3] in (LIFT_USE_SPECIALS|LOWER_STAY_USE_SPECIALS) else 0
            flags=(mask&0x7f) | (0x80 if use else 0)
            lift_triggers.append((ld[0],ld[1],flags))
            lift_trigger_native.append((ld[0],ld[1],mask,use))
    if boss_switch_linedef is not None:
        ld=linedefs[boss_switch_linedef]
        mask=0
        for sec in boss666_secs:
            if sec in lift_id_by_sec: mask|=1<<lift_id_by_sec[sec]
        if not mask: raise SystemExit(f'{args.mapname}: boss tag 666 did not become a lift mover')
        lift_triggers.append((ld[0],ld[1],(mask&0x7f)|0x80))
        lift_trigger_native.append((ld[0],ld[1],mask,1))

    ssfloor=[fp_sectors[s][0] for s in ss_sector]
    ssceil=[fp_sectors[s][1] for s in ss_sector]
    # Narrow maps keep door+1 in the lower nibble. Wide-door maps use a
    # separate byte per subsector so door ids above 14 remain representable.
    ssmeta=[]; ssdoor=[]
    for s in ss_sector:
        d=door_id_by_sec.get(s,-1)+1 if s in door_id_by_sec else 0
        l=lift_id_by_sec.get(s,-1)+1 if s in lift_id_by_sec else 0
        h=1 if sectors[s][5] in DAMAGE_SPECIALS else 0
        ssdoor.append(d)
        ssmeta.append(((0 if wide_doors else d)&0x0f)|((l&0x07)<<4)|(0x80 if h else 0))


    # A subsector stores its sector byte directly; sectors then share compact
    # geometry/mover profiles.  This preserves exact runtime values while
    # deduplicating sectors with identical floor/ceiling/dynamic state.
    sector_meta=[0]*len(sectors); sector_door=[0]*len(sectors)
    for i,s in enumerate(ss_sector):
        sector_meta[s]=ssmeta[i]; sector_door[s]=ssdoor[i]
    ss_profile_ids={}; ss_profiles=[]; sector_profile_index=[]
    for sec in range(len(sectors)):
        profile=(fp_sectors[sec][0],fp_sectors[sec][1],sector_meta[sec],sector_door[sec] if wide_doors else 0)
        pi=ss_profile_ids.get(profile)
        if pi is None:
            pi=len(ss_profiles)
            if pi>=256: raise SystemExit(f'{args.mapname}: too many subsector geometry profiles')
            ss_profile_ids[profile]=pi; ss_profiles.append(profile)
        sector_profile_index.append(pi)


    # damaging profiles first and keep mover/door bytes only for that prefix.
    dynamic_old=[i for i,p in enumerate(ss_profiles) if p[2] or (wide_doors and p[3])]
    static_old=[i for i,p in enumerate(ss_profiles) if not (p[2] or (wide_doors and p[3]))]
    ss_order=dynamic_old+static_old
    ss_remap={old:new for new,old in enumerate(ss_order)}
    ss_profiles=[ss_profiles[i] for i in ss_order]
    sector_profile_index=[ss_remap[i] for i in sector_profile_index]
    ss_dynamic_profile_count=len(dynamic_old)

    dmstarts=[]
    for x,y,ang,typ,flags in things:
        if typ==11:
            abyte=((int(ang)%360)*256+180)//360
            dmstarts.append((x,y,abyte&0xff))
    p1=next((t for t in things if t[3]==1),None)
    if not dmstarts:
        if p1 is None: raise SystemExit('map has neither deathmatch nor player-1 start')
        x,y,ang=p1[:3]; dmstarts=[(x,y,((int(ang)%360)*256+180)//360 & 0xff)]
    if p1 is None: p1=(dmstarts[0][0],dmstarts[0][1],(dmstarts[0][2]*360)//256,1,7)
    spawn_x,spawn_y,spawn_deg=p1[0],p1[1],p1[2]
    spawn_angle=(((int(spawn_deg)%360)*256+180)//360)&0xff

    node_rows=[(n[0],n[1],n[2],n[3],n[12],n[13]) for n in nodes]

    def point_side(px,py,n):
        x,y,dx,dy=n[0],n[1],n[2],n[3]
        return 0 if (dy*(px-x)-dx*(py-y))>0 else 1
    def find_ss(px,py):
        nid=len(nodes)-1
        while not (nid&0x8000):
            n=nodes[nid]
            nid=n[12] if point_side(px,py,n)==0 else n[13]
        return nid&0x7fff

    # Sector portal graph for bot navigation.  It is precomputed offline; runtime
    # BFS uses the draw buffer as scratch so this costs no static SRAM.
    if len(sectors)>255:
        raise SystemExit(f'{args.mapname}: bot sector graph requires <=255 sectors ({len(sectors)})')
    nav_best={}
    for ld in linedefs:
        if ld[5]==0xffff or ld[6]==0xffff: continue
        # A two-sided ML_BLOCKING line is not a traversable portal. Excluding it
        # from the offline graph prevents bots from repeatedly pathing through
        # courtyard/window blockers that the player cannot cross either.
        if ld[2]&0x0001: continue
        a=sidedefs[ld[5]][5]; b=sidedefs[ld[6]][5]
        if a==b: continue
        x1,y1=verts[ld[0]]; x2,y2=verts[ld[1]]
        mx=round_div(x1+x2,2); my=round_div(y1+y2,2)
        width2=(x2-x1)*(x2-x1)+(y2-y1)*(y2-y1)
        key=(a,b) if a<b else (b,a)
        if key not in nav_best or width2>nav_best[key][0]: nav_best[key]=(width2,mx,my,ld[0],ld[1])


    # render seg. Store that 11-bit seg reference instead of another packed X/Y.
    # The few BSP-split / half-grid cases use a shared 10+10-bit exception point.
    seg_index_by_pair={}
    for si,sg in enumerate(segs): seg_index_by_pair.setdefault(tuple(sorted((sg[0],sg[1]))),si)


    # Reference that seg in two bytes; rare BSP-split originals use a shared
    # packed 10+10-bit vertex-pair exception. Bit 12 preserves orientation.
    trigger_exception_ids={}; trigger_exceptions=[]
    def trigger_line_ref(v1,v2):
        si=seg_index_by_pair.get(tuple(sorted((v1,v2))))
        if si is not None:
            if si>=0x800: raise SystemExit(f'{args.mapname}: trigger seg reference exceeds 11 bits')
            sv1,sv2=segs[si][0],segs[si][1]
            reverse=1 if (sv1,sv2)!=(v1,v2) else 0
            if reverse and (sv2,sv1)!=(v1,v2):
                raise SystemExit(f'{args.mapname}: trigger seg endpoint mismatch')
            return si|(0x1000 if reverse else 0)
        key=(v1,v2); ei=trigger_exception_ids.get(key)
        if ei is None:
            ei=len(trigger_exceptions); trigger_exception_ids[key]=ei; trigger_exceptions.append(key)
        if ei>=0x800: raise SystemExit(f'{args.mapname}: too many trigger line exceptions')
        return 0x0800|ei

    # Render a small wireframe switch panel for supported USE-operated wall
    # switches. This is deliberately a sparse list instead of another flag on
    # every hot render-seg record. The virtual E1M8 boss switch is included even
    # though its source WAD wall has an ordinary BRICK texture.
    supported_switch_use=(TAG_DOOR_STAY_USE_SPECIALS|TAG_DOOR_WAIT_USE_SPECIALS|
                          LIFT_USE_SPECIALS|LOWER_STAY_USE_SPECIALS)
    switch_line_sides=set()
    for li,ld in enumerate(linedefs):
        if ld[3] not in supported_switch_use: continue
        for side,sdidx in enumerate((ld[5],ld[6])):
            if sdidx==0xffff: continue
            sd=sidedefs[sdidx]
            if any(switch_name(tex) for tex in sd[2:5]):
                switch_line_sides.add((li,side))
    if boss_switch_linedef is not None:
        ld=linedefs[boss_switch_linedef]
        side=0 if ld[5]!=0xffff else 1
        switch_line_sides.add((boss_switch_linedef,side))

    raw_seg_ss=[0xffff]*len(raw_segs)
    for ssid,(count,first) in enumerate(raw_ssecs):
        for ri in range(first,first+count): raw_seg_ss[ri]=ssid
    switches=[]
    for li,side in sorted(switch_line_sides):
        ld=linedefs[li]
        omx=(verts[ld[0]][0]+verts[ld[1]][0])//2
        omy=(verts[ld[0]][1]+verts[ld[1]][1])//2
        best=None
        for ri,sg in enumerate(raw_segs):
            if sg[3]!=li or sg[4]!=side: continue
            mx=(verts[sg[0]][0]+verts[sg[1]][0])//2
            my=(verts[sg[0]][1]+verts[sg[1]][1])//2
            d2=(mx-omx)*(mx-omx)+(my-omy)*(my-omy)
            if best is None or d2<best[0]: best=(d2,raw_seg_ss[ri])
        if best is None or best[1]==0xffff:
            raise SystemExit(f'{args.mapname}: switch linedef {li} has no front-side BSP seg')
        switches.append((trigger_line_ref(ld[0],ld[1]),best[1]))

    nav_exception_ids={}; nav_exceptions=[]
    nav_by_sector=[[] for _ in sectors]
    nav_native_by_sector=[[] for _ in sectors]
    for (a,b),(_,mx,my,v1,v2) in nav_best.items():
        # Hybrid/native-hot catalog support stores the portal midpoint directly
        # as neighbour + full-world int16 X/Y. This removes the old 11-bit seg
        # reference and point20 exception limits from bot navigation.
        if args.layout=='hybrid':
            fx=center_x+mx*PRESCALE; fy=center_y+my*PRESCALE
            nav_native_by_sector[a].append((b,fx,fy));nav_native_by_sector[b].append((a,fx,fy))
            ref=0
        else:
            pair=tuple(sorted((v1,v2))); si=seg_index_by_pair.get(pair)
            if si is not None:
                sx1,sy1=verts[v1]; sx2,sy2=verts[v2]
                if (sx1+sx2)&1 or (sy1+sy2)&1 or (sx1+sx2)//2!=mx or (sy1+sy2)//2!=my:
                    si=None
            if si is not None:
                if si>=0x800: raise SystemExit(f'{args.mapname}: nav seg reference exceeds 11 bits')
                ref=si
            else:
                key=(mx,my); ei=nav_exception_ids.get(key)
                if ei is None:
                    ei=len(nav_exceptions); nav_exception_ids[key]=ei; nav_exceptions.append(key)
                if ei>=0x800: raise SystemExit(f'{args.mapname}: too many nav midpoint exceptions')
                ref=0x800|ei
        nav_by_sector[a].append((b,ref));nav_by_sector[b].append((a,ref))
    nav_offsets=[0]; nav_edges=[]; nav_native_edges=[]
    for sec,edges in enumerate(nav_by_sector):
        # Keep deterministic neighbour order in both representations.
        order=sorted(range(len(edges)),key=lambda i:edges[i])
        nav_edges.extend(edges[i] for i in order)
        if args.layout=='hybrid':
            native=nav_native_by_sector[sec]
            nav_native_edges.extend(native[i] for i in sorted(range(len(native)),key=lambda i:native[i]))
        nav_offsets.append(len(nav_edges))

    # Standard teleport destinations are THING type 14. Match a teleport line's
    # tag to the sector containing the destination, just like vanilla Doom.
    teleport_dests=[]
    for x,y,ang,typ,flags in things:
        if typ==14:
            ss=find_ss(x,y); teleport_dests.append((ss_sector[ss],x,y,(((int(ang)%360)*256+180)//360)&255))
    teleports=[]
    for ld in linedefs:
        if ld[3] not in TELEPORT_SPECIALS or not ld[4]: continue
        tagged={si for si,sec in enumerate(sectors) if sec[6]==ld[4]}
        dst=next((d for d in teleport_dests if d[0] in tagged),None)
        if dst is None: continue
        _,x,y,ang=dst
        teleports.append((ld[0],ld[1],x,y,ang,1 if ld[3]==97 else 0))
    if len(teleports)>255:
        raise SystemExit(f'{args.mapname}: too many teleport triggers ({len(teleports)})')

    pickups=[]
    for x,y,ang,typ,flags in things:
        kind=PICKUP_KIND_BY_THING.get(typ)
        if kind is None: continue
        ss=find_ss(x,y)
        pickups.append((x,y,ss,kind))

    # Jaguar E1M1's high secret tunnel (sector 22) is reached by the remote
    # linedef-triggered lift (tag 2). DoomWireframe's deathmatch arsenal benefits
    # from making that risky detour worthwhile, so add a plasma rifle and two
    # cell pickups while retaining the original shell box already in the tunnel.
    if jaguar_wad and args.mapname=='MAP01':
        for x,y,kind in ((3648,-3584,PK_PLASMA_WEAPON),
                         (3584,-3648,PK_CELL),
                         (3712,-3648,PK_CELL)):
            ss=find_ss(x,y)
            if ss_sector[ss]!=22:
                raise SystemExit(f'{args.mapname}: secret-tunnel pickup left sector 22 at {(x,y)}')
            pickups.append((x,y,ss,kind))


    # ammo but no chaingun, turn one bullet pickup (a box first, else a clip)
    # into a chaingun at the same spot, so it keeps a reachable location.
    if not any(k==PK_CHAINGUN for _,_,_,k in pickups):
        for want in (PK_BULLET_BOX,PK_BULLETS):
            idx=next((i for i,(_,_,_,k) in enumerate(pickups) if k==want),None)
            if idx is not None:
                x,y,ss,_=pickups[idx]
                pickups[idx]=(x,y,ss,PK_CHAINGUN)
                print(f'{args.mapname}: no chaingun; converted bullet pickup at {(x,y)} into a chaingun')
                break

    def pack_point20(x,y):
        if args.layout=='size' and not (-512<=x<=511 and -512<=y<=511):
            raise SystemExit(f'compact vertex out of range {(x,y)}')
        # Hybrid/native-hot output carries exact int16 prescaled coordinates in
        # sidecars. The legacy point20 shadow may wrap and is never consumed by
        # the final catalog image.
        v=(x&0x3ff)|((y&0x3ff)<<10); return v&255,(v>>8)&255,(v>>16)&255
    def pack_vpair_door(v1,v2,door):
        dc=0 if door==0xff else door+1
        v=v1|(v2<<10)|(dc<<20)
        if wide_doors: return v&255,(v>>8)&255,(v>>16)&255,(v>>24)&255
        return v&255,(v>>8)&255,(v>>16)&255
    def pack_vpair(v1,v2):
        v=v1|(v2<<10); return v&255,(v>>8)&255,(v>>16)&255
    if len(segs)>=2048: raise SystemExit('compact seg id overflow')
    # Native-hot catalog output carries exact 16-bit BSP children in a sidecar
    # consumed by gen_episode_bundle.py. The 9-bit child cap is therefore only
    # a real restriction for the standalone size layout.
    if args.layout=='size' and max(len(node_rows),len(ssecs))>=512:
        raise SystemExit('compact BSP child id overflow')
    def child10(v): return (0x200|(v&0x1ff)) if (v&0x8000) else (v&0x1ff)
    def pack_children(c0,c1):
        v=child10(c0)|(child10(c1)<<10); return v&255,(v>>8)&255,(v>>16)&255

    import math as _math
    norm_nodes=[]; dir8=True
    for x,y,dx,dy,c0,c1 in node_rows:
        g=_math.gcd(abs(dx),abs(dy)) or 1; ndx,ndy=dx//g,dy//g
        if not (-128<=ndx<=127 and -128<=ndy<=127): dir8=False
        norm_nodes.append((x,y,ndx,ndy,c0,c1))


    # map vertex. Store a 10-bit vertex reference instead of repeating x/y as
    # two int16s. Rare origins that do not exactly match a reconstructed packed
    # vertex are appended after the vertex id range and kept in a tiny exception
    # table, preserving exact BSP split coordinates.
    vertex_full=[(center_x+x*PRESCALE,center_y+y*PRESCALE) for x,y in verts]
    vertex_id={xy:i for i,xy in enumerate(vertex_full)}
    node_origin_exceptions=[]; node_origin_exception_id={}
    packed_nodes=[]
    for x,y,dx,dy,c0,c1 in norm_nodes:
        xy=(x,y)
        oi=vertex_id.get(xy)
        if oi is None:
            ei=node_origin_exception_id.get(xy)
            if ei is None:
                ei=len(node_origin_exceptions)
                node_origin_exception_id[xy]=ei
                node_origin_exceptions.append(xy)
            oi=len(verts)+ei
        if oi>=1024:
            if args.layout=='size':
                raise SystemExit(f'{args.mapname}: packed node origin id overflow ({oi})')
            # Hybrid/native-hot bundle uses doom_nodes_native below; keep only a
            # harmless placeholder origin for the legacy compact shadow arrays.
            oi=0
        packed_nodes.append((oi,dx,dy,c0,c1))


    # node selecting a shared exact direction pair instead of repeating dx/dy.
    node_dir_ids={}; node_dirs=[]; packed_nodes_profiled=[]
    for oi,dx,dy,c0,c1 in packed_nodes:
        key=(dx,dy); di=node_dir_ids.get(key)
        if di is None:
            di=len(node_dirs)
            if di>=256: raise SystemExit(f'{args.mapname}: too many BSP direction profiles')
            node_dir_ids[key]=di; node_dirs.append(key)
        packed_nodes_profiled.append((oi,di,c0,c1))
    node_dir_nibble_packed=(args.layout=='size' and len(node_dirs)<=64)

    sin_q=[max(-256,min(256,round(math.sin(a*2*math.pi/256.0)*256))) for a in range(65)]
    recip_near=[0]+[min(65535,(64*256+vy//2)//vy) for vy in range(1,128)]
    recip_far=[min(65535,(64*256+(128+i*4+2)//2)//(128+i*4+2)) for i in range((1024-128)//4)]


    # by its subsector.  Share the back floor/ceiling + mover role through a
    # compact profile table instead of repeating four heights + roles per seg.
    profile_ids={}
    seg_profiles=[]
    packed_segs=[]
    for v1,v2,ff,fc,bf,bc,fl,dr,rf in segs:
        back_door=((dr>>5)&0x1f) if wide_doors else ((dr>>4)&0x0f)
        back_lift=((fl>>4)&0x07) if (fl&0x80) else 0
        back_mover=((0 if wide_doors else back_door)&0x0f) | (back_lift<<4)
        # Include the wide door role in the profile key even though it is stored
        # in a parallel byte table. Otherwise profiles with identical heights
        # but different door sectors could alias.
        profile=(bf,bc,back_mover,back_door if wide_doors else 0)
        pi=profile_ids.get(profile)
        if pi is None:
            pi=len(seg_profiles)
            if pi>=256: raise SystemExit(f'{args.mapname}: too many compact seg back profiles')
            profile_ids[profile]=pi; seg_profiles.append(profile)
        packed_segs.append((v1,v2,pi,fl&0x0f,rf))


    # profiles already used by subsectors, except for the synthetic (0,0)
    # void profile on one-sided walls. Reuse the sector profile index directly
    # instead of keeping a second 3/4-byte profile table. Damage bit 7 is a
    # front-sector property and is ignored for seg back-side mover roles.
    shared_profile_by_render={(f,c,m&0x7f,door if wide_doors else 0):i
                              for i,(f,c,m,door) in enumerate(ss_profiles)}
    seg_profile_remap=[]
    for bf,bc,m,door in seg_profiles:
        key=(bf,bc,m&0x7f,door if wide_doors else 0)
        pi=shared_profile_by_render.get(key)
        if pi is None:
            # Native-hot catalog builds can encounter a back-side floor profile
            # whose legacy compact mover shadow differs from its sector profile
            # (notably sectors that are both doors and lifts). Preserve the
            # geometry as an extra shared profile; the native bundle uses the
            # dedicated door/lift arrays for dynamic state.
            pi=len(ss_profiles)
            if pi>=256: raise SystemExit(f'{args.mapname}: too many shared geometry profiles')
            ss_profiles.append((key[0],key[1],key[2],key[3]))
            shared_profile_by_render[key]=pi
        seg_profile_remap.append(pi)
    packed_segs=[(v1,v2,seg_profile_remap[pi],fl,rf) for v1,v2,pi,fl,rf in packed_segs]


    # maps. Move LOWER_SKY into the high bit of the state profile byte, freeing
    # all four high bits of the 20-bit endpoint record for the low state nibble.
    # The high state nibble is shared by pairs of segs (3.5 bytes/seg total).
    seg_state_nibble_packed=(args.layout=='size' and len(ss_profiles)<=128)
    seg_state_ids={}; seg_states=[]; packed_seg_states=[]
    for v1,v2,pi,fl,rf in packed_segs:
        sf=(fl&~(SF_NOVT1|SF_NOVT2))|((rf&0x0f)<<4)
        spi=(pi|(0x80 if (rf&RF_LOWER_SKY) else 0)) if seg_state_nibble_packed else pi
        key=(spi,sf); si=seg_state_ids.get(key)
        if si is None:
            si=len(seg_states)
            if si>=256: raise SystemExit(f'{args.mapname}: too many compact seg states')
            seg_state_ids[key]=si; seg_states.append(key)
        packed_seg_states.append((v1,v2,si,rf))


    # The hybrid layout uses a direct 3-byte point20
    # record, avoiding the extra high-nibble flash read and branch per access.

    vertex_nibble_packed=(args.layout=='size')
    vertex_native_text='\n'.join(f'    {{{x},{y}}},' for x,y in verts) or '    {0,0},'
    if vertex_nibble_packed:
        vert_text='\n'.join(f'    {{{x&255}u,{y&255}u}},' for x,y in verts)
        vertex_hi=[]
        for base in range(0,len(verts),2):
            b=0
            for slot,(x,y) in enumerate(verts[base:base+2]):
                nib=((x&0x300)>>8)|((y&0x300)>>6)
                b|=nib<<(slot*4)
            vertex_hi.append(b)
        vertex_hi_text=rows(vertex_hi,20,lambda v:f'0x{v:02x}u')
    else:
        vert_text='\n'.join(f'    {{{a}u,{b}u,{c}u}},' for x,y in verts for a,b,c in [pack_point20(x,y)])
        vertex_hi=[]; vertex_hi_text=''
    def pack_seg_vpair(v1,v2,si,rf):
        if seg_state_nibble_packed:
            v=v1|(v2<<10)|((si&0x0f)<<20)
        else:
            v=v1|(v2<<10)|((1 if (rf&RF_LOWER_SKY) else 0)<<20)
        return v&255,(v>>8)&255,(v>>16)&255
    seg_state_hi3_packed=seg_state_nibble_packed and len(seg_states)<=128
    if seg_state_nibble_packed:
        seg_text='\n'.join(f'    {{{a}u, {b}u, {c}u}},'
                              for v1,v2,si,rf in packed_seg_states for a,b,c in [pack_seg_vpair(v1,v2,si,rf)])
        if seg_state_hi3_packed:

            # E1M2 fit seven state bits. Pack the upper three as a bitstream.
            seg_state_hi=[0]*((len(packed_seg_states)*3+7)//8)
            for i,(_,_,si,_) in enumerate(packed_seg_states):
                v=(si>>4)&7; bit=i*3; bi=bit>>3; sh=bit&7
                seg_state_hi[bi]|=(v<<sh)&0xff
                if sh>5: seg_state_hi[bi+1]|=v>>(8-sh)
        else:
            seg_state_hi=[]
            for base in range(0,len(packed_seg_states),2):
                b=0
                for slot,(_,_,si,_) in enumerate(packed_seg_states[base:base+2]): b|=((si>>4)&0x0f)<<(slot*4)
                seg_state_hi.append(b)
        seg_state_hi_text=rows(seg_state_hi,20,lambda v:f'0x{v:02x}u')
    else:
        seg_text='\n'.join(f'    {{{a}u, {b}u, {c}u, {si}u}},'
                              for v1,v2,si,rf in packed_seg_states for a,b,c in [pack_seg_vpair(v1,v2,si,rf)])
        seg_state_hi=[]; seg_state_hi_text=''
    seg_state_text='\n'.join(f'    {{{pi}u,0x{sf:02x}u}},' for pi,sf in seg_states) or '    {0u,0u},'

    # Counts fit four bits on all compact maps; store two per byte and keep one
    # exact 16-bit prefix checkpoint for each group of four subsectors. Random
    # lookup needs at most three count additions while halving this table.
    if args.layout=='size' and any(c>15 for c,f in ssecs):
        raise SystemExit(f'{args.mapname}: compact subsector count exceeds 4 bits')
    ss_count_bytes=[]
    for base in range(0,len(ssecs),2):
        b=ssecs[base][0]&0x0f
        if base+1<len(ssecs): b|=(ssecs[base+1][0]&0x0f)<<4
        ss_count_bytes.append(b)
    ss_count_text=rows(ss_count_bytes,20,lambda v:f'0x{v:02x}u')
    ss_checkpoint_shift=3
    ss_checkpoint_stride=1<<ss_checkpoint_shift
    ss_first=[]
    for base in range(0,len(ssecs),ss_checkpoint_stride): ss_first.append(ssecs[base][1])
    ss_first_text=rows(ss_first,12,lambda v:str(v)+'u')

    # This is consumed while traversing/rendering BSP leaves; avoiding a prefix
    # reconstruction loop is worth the modest flash cost.
    ssector_count_packed=(args.layout=='size')
    ssector_words=[]
    if not ssector_count_packed:
        for count,first in ssecs:
            if first>=2048 or count>=32:
                raise SystemExit(f'{args.mapname}: direct compact subsector word overflow')
            ssector_words.append(first|(count<<11))
    ssector_text=rows(ssector_words,12,lambda v:str(v)+'u')
    def pack_collision_ref(seg_index,door):
        if seg_index>=2048: raise SystemExit(f'{args.mapname}: collision seg reference exceeds 11 bits')
        dc=0 if door==0xff else door+1
        if dc>=32: raise SystemExit(f'{args.mapname}: collision door reference exceeds 5 bits')
        return seg_index | (dc<<11)

    # by one to three render segs. Store four 2-bit delta codes per byte; code
    # 3 consumes one exact delta byte. Dynamic collision edges are sparse, so
    # their edge positions are themselves byte-delta-coded instead of spending
    # one door-presence bit on every collision edge.
    collision_codes=[]; collision_delta_exceptions=[]; collision_doors=[]; collision_prev=0; collision_max_delta=0
    collision_door_positions=[]
    for ci,(si,door) in enumerate(collision):
        delta=si-collision_prev
        if not (0<=delta<256):
            if args.layout=='size': raise SystemExit(f'{args.mapname}: collision seg delta {delta} exceeds 8 bits')
            delta=255
        collision_max_delta=max(collision_max_delta,delta)
        if delta in (1,2,3):
            collision_codes.append(delta-1)
        else:
            collision_codes.append(3); collision_delta_exceptions.append(delta)
        if door!=0xff:
            collision_door_positions.append(ci); collision_doors.append(door)
        collision_prev=si
    collision_bytes_rows=[]
    for base in range(0,len(collision_codes),4):
        b=0
        for slot,code in enumerate(collision_codes[base:base+4]): b|=(code&3)<<(slot*2)
        collision_bytes_rows.append(b)
    collision_door_pos_deltas=[]
    prev=0
    for pos in collision_door_positions:
        d=pos-prev
        if not (0<=d<256):
            if args.layout=='size': raise SystemExit(f'{args.mapname}: collision door edge delta {d} exceeds 8 bits')
            d=255
        collision_door_pos_deltas.append(d); prev=pos

    # 11-bit render-seg reference + 5-bit (door+1). Collision tracing can scan
    # hundreds of edges, so this removes delta/nibble stream bookkeeping from

    collision_quad_packed=(args.layout=='size')
    if collision_quad_packed:
        collision_text=rows(collision_bytes_rows,20,lambda v:f'0x{v:02x}u') or '    0u,'
    else:
        collision_text=rows([pack_collision_ref(si,door) for si,door in collision],12,lambda v:f'0x{v:04x}u') or '    0u,'
    collision_delta_exception_text=rows(collision_delta_exceptions,20,lambda v:str(v)+'u')
    collision_door_pos_delta_text=rows(collision_door_pos_deltas,20,lambda v:str(v)+'u')
    collision_door_text=rows(collision_doors,20,lambda v:str(v)+'u')
    # Sector identity is already represented by doom_sector_profile_id plus the
    # mover nibble/door side table, so mover configs no longer repeat sector ids.
    door_text='\n'.join(f'    {{{floor},{closed},{opened}}},' for sec,floor,closed,opened in doors) or '    {0,0,0},'
    door_trigger_text='\n'.join(f'    {{0x{trigger_line_ref(v1,v2):04x}u,{door}u}},' for v1,v2,door in door_triggers) or '    {0u,0u},'
    mask_hex=8 if wide_doors else 4
    mask_suffix='UL' if wide_doors else 'u'
    door_use_group_text='\n'.join(f'    {{0x{trigger_line_ref(v1,v2):04x}u,0x{mask:0{mask_hex}x}{mask_suffix}}},' for v1,v2,mask in door_use_groups) or '    {0u,0u},'
    door_walk_group_text='\n'.join(f'    {{0x{trigger_line_ref(v1,v2):04x}u,0x{mask:0{mask_hex}x}{mask_suffix}}},' for v1,v2,mask in door_walk_groups) or '    {0u,0u},'
    door_shoot_group_text='\n'.join(f'    {{0x{trigger_line_ref(v1,v2):04x}u,0x{mask:0{mask_hex}x}{mask_suffix}}},' for v1,v2,mask in door_shoot_groups) or '    {0u,0u},'
    lift_text='\n'.join(f'    {{{top},{bottom},0x{cfg:02x}u}},' for sec,top,bottom,cfg in lifts) or '    {0,0,0u},'
    lift_trigger_text='\n'.join(f'    {{0x{trigger_line_ref(v1,v2):04x}u,0x{fl:02x}u}},' for v1,v2,fl in lift_triggers) or '    {0u,0u},'
    lift_trigger_native_text='\n'.join(f'    {{0x{trigger_line_ref(v1,v2):04x}u,0x{mask:08x}UL,{use}u}},' for v1,v2,mask,use in lift_trigger_native) or '    {0u,0u,0u},'
    def pack_node_refs(origin,c0,c1,di):
        v=origin|(child10(c0)<<10)|(child10(c1)<<20)
        if node_dir_nibble_packed: v|=(di&0x03)<<30
        return v&255,(v>>8)&255,(v>>16)&255,(v>>24)&255
    if node_dir_nibble_packed:
        node_text='\n'.join(f'    {{{a}u,{b}u,{c}u,{d}u}},'
                            for oi,di,c0,c1 in packed_nodes_profiled for a,b,c,d in [pack_node_refs(oi,c0,c1,di)])
        node_dir_hi=[]
        for base in range(0,len(packed_nodes_profiled),2):
            b=0
            for slot,(_,di,_,_) in enumerate(packed_nodes_profiled[base:base+2]): b|=((di>>2)&0x0f)<<(slot*4)
            node_dir_hi.append(b)
        node_dir_hi_text=rows(node_dir_hi,20,lambda v:f'0x{v:02x}u')
    else:
        node_text='\n'.join(f'    {{{a}u,{b}u,{c}u,{d}u,{di}u}},'
                            for oi,di,c0,c1 in packed_nodes_profiled for a,b,c,d in [pack_node_refs(oi,c0,c1,di)])
        node_dir_hi=[]; node_dir_hi_text=''

    # generated header behind DOOM_FAST_HOTPATH.  Only one table survives the
    # preprocessor, so the default compact build pays no ROM cost.  The fast
    # table stores exact x/y, normalized dx/dy and the same packed 10-bit child
    # pair, eliminating vertex-origin and direction-profile indirections from
    # every BSP node visit.
    node_fast_text='\n'.join(
        f'    {{{x},{y},{dx},{dy},{a}u,{b}u,{c}u}},'
        for x,y,dx,dy,c0,c1 in norm_nodes
        for a,b,c in [pack_children(c0,c1)]
    )
    node_native_text='\n'.join(f'    {{{x},{y},{dx},{dy},0x{c0 & 0xffff:04x}u,0x{c1 & 0xffff:04x}u}},' for x,y,dx,dy,c0,c1 in norm_nodes) or '    {0,0,0,0,0u,0u},'
    node_fast_dir_decl='int8_t dx,dy;' if dir8 else 'int16_t dx,dy;'
    node_dir_sparse_wide=not dir8
    node_dir_wide=[]
    if node_dir_sparse_wide:
        used_dx={dx for dx,dy in node_dirs if -128<=dx<=127 and -128<=dy<=127}
        node_dir_wide_sentinel=next(v for v in range(-128,128) if v not in used_dx)
        node_dirs_store=[]
        for dx,dy in node_dirs:
            if -128<=dx<=127 and -128<=dy<=127:
                node_dirs_store.append((dx,dy))
            else:
                wi=len(node_dir_wide)
                if wi>=128: raise SystemExit(f'{args.mapname}: too many sparse wide BSP directions')
                node_dir_wide.append((dx,dy)); node_dirs_store.append((node_dir_wide_sentinel,wi))
    else:
        node_dir_wide_sentinel=0; node_dirs_store=node_dirs
    node_dir_text='\n'.join(f'    {{{dx},{dy}}},' for dx,dy in node_dirs_store) or '    {0,0},'
    node_dir_wide_text='\n'.join(f'    {{{dx},{dy}}},' for dx,dy in node_dir_wide) or '    {0,0},'
    node_origin_exception_text='\n'.join(f'    {{{x},{y}}},' for x,y in node_origin_exceptions) or '    {0,0},'
    dm_text='\n'.join(f'    {{{x},{y},{a}u}},' for x,y,a in dmstarts)

    # keep the subsector low byte inline and share its ninth bit across 8 rows.
    def pack_pickup(x,y,ss,kind):
        if (x-center_x)%PRESCALE or (y-center_y)%PRESCALE:
            if args.layout=='size':
                raise SystemExit(f'{args.mapname}: pickup is not on compact {PRESCALE}-unit grid {(x,y)}')
        # Hybrid's exact native sidecar below is authoritative. Rounded compact
        # coordinates are only a legacy intermediate consumed by no runtime.
        px=round((x-center_x)/PRESCALE); py=round((y-center_y)/PRESCALE)
        a,b,c=pack_point20(px,py)
        if ss>=512 and args.layout=='size': raise SystemExit(f'{args.mapname}: pickup subsector exceeds 9 bits')
        if kind>=64: raise SystemExit(f'{args.mapname}: pickup kind exceeds 6 bits')
        return a,b,c|((kind&15)<<4),ss&255
    pickup_rows=[pack_pickup(x,y,ss,kind) for x,y,ss,kind in pickups]
    pickup_native_text='\n'.join(f'    {{{x},{y},{ss}u,{kind}u}},' for x,y,ss,kind in pickups) or '    {0,0,0u,0u},'
    pickup_text='\n'.join(f'    {{{a}u,{b}u,{c}u,{sslo}u}},' for a,b,c,sslo in pickup_rows) or '    {0u,0u,0u,0u},'
    pickup_ss_hi=[]
    for base in range(0,len(pickups),8):
        b=0
        for bit,(_,_,ss,_) in enumerate(pickups[base:base+8]): b|=((ss>>8)&1)<<bit
        pickup_ss_hi.append(b)
    pickup_ss_hi_text=rows(pickup_ss_hi,20,lambda v:f'0x{v:02x}u')

    # format can represent Soulsphere/health bonus/Megasphere without growing
    # every pickup record. Four pickup high-parts share one byte.
    pickup_kind_hi=[]
    for base in range(0,len(pickups),4):
        b=0
        for slot,(_,_,_,kind) in enumerate(pickups[base:base+4]): b|=((kind>>4)&3)<<(slot*2)
        pickup_kind_hi.append(b)
    pickup_kind_hi_text=rows(pickup_kind_hi,20,lambda v:f'0x{v:02x}u')

    # the neighbour and share two 4-bit high parts per byte. BFS reads only the
    # neighbour, so its hot traversal path is unchanged.
    nav_text='\n'.join(f'    {{{nb}u,{ref&255}u}},' for nb,ref in nav_edges) or '    {0u,0u},'
    nav_ref_hi=[]
    for base in range(0,len(nav_edges),2):
        b=0
        for slot,(_,ref) in enumerate(nav_edges[base:base+2]): b|=((ref>>8)&0x0f)<<(slot*4)
        nav_ref_hi.append(b)
    nav_ref_hi_text=rows(nav_ref_hi,20,lambda v:f'0x{v:02x}u')
    nav_exception_text='\n'.join('    {%du, %du, %du},'%pack_point20(x,y) for x,y in nav_exceptions) or '    {0u,0u,0u},'
    if args.layout=='size' and nav_offsets[-1] >= 512:
        raise SystemExit(f'{args.mapname}: compact nav offsets exceed 9 bits')
    nav_degrees=[b-a for a,b in zip(nav_offsets,nav_offsets[1:])]

    # MAP08/E1M8) have a sector with more than 15 navigation portals; retain
    # the existing exact 9-bit direct-offset representation in that case.
    nav_degree_packed=(len(sectors)>=100 and not any(d>15 for d in nav_degrees))
    nav_degree_bytes=[]
    for base in range(0,len(nav_degrees),2):
        b=nav_degrees[base]&0x0f
        if base+1<len(nav_degrees): b|=(nav_degrees[base+1]&0x0f)<<4
        nav_degree_bytes.append(b)
    nav_degree_text=rows(nav_degree_bytes,20,lambda v:f'0x{v:02x}u')
    nav_checkpoint_shift=3; nav_checkpoint_stride=1<<nav_checkpoint_shift
    nav_checkpoints=[nav_offsets[i] for i in range(0,len(nav_offsets),nav_checkpoint_stride)]
    nav_checkpoint_text=rows(nav_checkpoints,12,lambda v:str(v)+'u')
    nav_offset_lo=[v&255 for v in nav_offsets]
    nav_offset_lo_text=rows(nav_offset_lo,20,lambda v:str(v)+'u')
    nav_offset_hi=[]
    if 256<=nav_offsets[-1]<512:
        for base in range(0,len(nav_offsets),8):
            b=0
            for bit,v in enumerate(nav_offsets[base:base+8]): b|=((v>>8)&1)<<bit
            nav_offset_hi.append(b)
    nav_offset_hi_text=rows(nav_offset_hi,20,lambda v:f'0x{v:02x}u')
    ss_sector_text=rows(ss_sector,20,lambda v:str(v)+'u')
    ss_lift_text=rows([(lift_id_by_sec.get(sec,-1)+1) if sec in lift_id_by_sec else 0 for sec in ss_sector],20,lambda v:str(v)+'u')
    sector_lift_direct_text=rows([(lift_id_by_sec.get(sec,0xff)) if sec in lift_id_by_sec else 0xff for sec in range(len(sectors))],20,lambda v:str(v)+'u')
    seg_front_lift_text=rows(seg_front_lifts,20,lambda v:str(v)+'u')
    seg_back_lift_text=rows(seg_back_lifts,20,lambda v:str(v)+'u')
    lift_sector_text=rows([sec for sec,top,bottom,cfg in lifts],20,lambda v:str(v)+'u')
    sector_profile_index_text=rows(sector_profile_index,20,lambda v:str(v)+'u')
    ss_profile_text='\n'.join(f'    {{{f},{c}}},' for f,c,m,door in ss_profiles)
    ss_profile_meta_text=rows([m for f,c,m,door in ss_profiles[:ss_dynamic_profile_count]],20,lambda v:f'0x{v:02x}u')
    ss_profile_door_text=rows([door for f,c,m,door in ss_profiles[:ss_dynamic_profile_count]],20,lambda v:str(v)+'u')
    def pack_teleport(v1,v2,x,y,ang,fl):
        if (x-center_x)%PRESCALE or (y-center_y)%PRESCALE:
            if args.layout=='size':
                raise SystemExit(f'{args.mapname}: teleport destination is not on compact {PRESCALE}-unit grid {(x,y)}')
        a,b,c=pack_point20(round((x-center_x)/PRESCALE),round((y-center_y)/PRESCALE))
        return trigger_line_ref(v1,v2),a,b,c,ang,fl
    teleport_text='\n'.join(f'    {{0x{ref:04x}u,{a}u,{b}u,{c}u,{ang}u,{fl}u}},'
                              for row in teleports for ref,a,b,c,ang,fl in [pack_teleport(*row)]) or '    {0u,0u,0u,0u,0u,0u},'
    teleport_native_text='\n'.join(f'    {{{v1}u,{v2}u,{x},{y},{ang}u,{fl}u}},' for v1,v2,x,y,ang,fl in teleports) or '    {0u,0u,0,0,0u,0u},'
    trigger_exception_text='\n'.join(f'    {{{a}u,{b}u,{c}u}},' for v1,v2 in trigger_exceptions for a,b,c in [pack_vpair(v1,v2)]) or '    {0u,0u,0u},'
    switch_text='\n'.join(f'    {{0x{ref:04x}u,{ss}u}},' for ref,ss in switches) or '    {0u,0u},'


    # vertices/segs/BSP in AVR flash, but collision acceleration and bot navigation
    # can live after the padded 60K ROM and be copied once into SPI RAM at boot.
    # The collision blockmap stores the same exact packed segref+door word used by
    # the hybrid flash representation.  A conservative edge AABB is inserted into
    # every touched 512-WAD block, so candidate filtering can never omit a real hit.
    support_blob=b''
    support_reject_ofs=support_reject_bytes=0
    support_block_index_ofs=support_block_data_ofs=0
    support_nav_offset_ofs=support_nav_edge_ofs=support_nav_exception_ofs=0
    support_block_origin_x=support_block_origin_y=0
    support_block_width=support_block_height=0
    support_block_shift=9
    support_uze_name=(args.support_uze_name or ('DW'+(args.display_name or args.mapname).replace('E','E').replace('MAP','M')+'.UZE')).upper()
    if '.' not in support_uze_name:
        raise SystemExit(f'--support-uze-name must be an 8.3 filename, got {support_uze_name!r}')
    support_base,support_ext=support_uze_name.split('.',1)
    if not (1 <= len(support_base) <= 8 and 1 <= len(support_ext) <= 3):
        raise SystemExit(f'--support-uze-name must be an 8.3 filename, got {support_uze_name!r}')
    support_dos_name=support_base.ljust(8)+support_ext.ljust(3)
    if args.support_output is not None:
        reject=lumps.get('REJECT',b'')
        expected_reject=(len(sectors)*len(sectors)+7)//8
        if len(reject)<expected_reject:
            reject=reject+b'\0'*(expected_reject-len(reject))
        else:
            reject=reject[:expected_reject]

        block_size=1<<support_block_shift
        coll_full=[]
        for segref,door in collision:
            v1,v2=segs[segref][0],segs[segref][1]
            x1,y1=vertex_full[v1]; x2,y2=vertex_full[v2]
            coll_full.append((segref,door,x1,y1,x2,y2))
        if coll_full:
            cminx=min(min(r[2],r[4]) for r in coll_full); cmaxx=max(max(r[2],r[4]) for r in coll_full)
            cminy=min(min(r[3],r[5]) for r in coll_full); cmaxy=max(max(r[3],r[5]) for r in coll_full)
        else:
            cminx=cmaxx=center_x; cminy=cmaxy=center_y
        support_block_origin_x=(cminx//block_size)*block_size
        support_block_origin_y=(cminy//block_size)*block_size
        support_block_width=((cmaxx-support_block_origin_x)//block_size)+1
        support_block_height=((cmaxy-support_block_origin_y)//block_size)+1
        if support_block_width>255 or support_block_height>255:
            raise SystemExit(f'{args.mapname}: external blockmap exceeds 255x255 cells')
        cells=[[] for _ in range(support_block_width*support_block_height)]
        for segref,door,x1,y1,x2,y2 in coll_full:
            dc=0 if door==0xff else door+1
            word=(segref&0x07ff)|((dc&0x1f)<<11)
            bx0=(min(x1,x2)-support_block_origin_x)//block_size
            bx1=(max(x1,x2)-support_block_origin_x)//block_size
            by0=(min(y1,y2)-support_block_origin_y)//block_size
            by1=(max(y1,y2)-support_block_origin_y)//block_size
            for by in range(by0,by1+1):
                for bx in range(bx0,bx1+1):
                    cells[by*support_block_width+bx].append(word)
        block_data=bytearray(); block_index=[]
        for items in cells:
            # Duplicates inside one cell are unnecessary, but preserve seg order.
            items=list(dict.fromkeys(items))
            if len(items)>255:
                raise SystemExit(f'{args.mapname}: external block cell has {len(items)} collision refs')
            if len(block_data)>0xffff:
                raise SystemExit(f'{args.mapname}: external block data exceeds 64K offset')
            block_index.append(len(block_data)); block_data.append(len(items))
            for word in items: block_data+=struct.pack('<H',word)

        # External nav favors direct sequential records. Hybrid/native-hot maps use
        # one uint16 offset per sector boundary and five bytes per edge
        # (neighbour + exact int16 portal midpoint x/y); legacy size layout keeps
        # the older three-byte neighbour + packed-reference form.
        nav_offset_blob=b''.join(struct.pack('<H',v) for v in nav_offsets)
        if args.layout=='hybrid':
            nav_edge_blob=b''.join(struct.pack('<Bhh',nb,x,y) for nb,x,y in nav_native_edges)
            nav_exception_blob=b''
        else:
            nav_edge_blob=b''.join(struct.pack('<BH',nb,ref) for nb,ref in nav_edges)
            nav_exception_blob=b''.join(bytes(pack_point20(x,y)) for x,y in nav_exceptions)

        header_size=32
        support_reject_ofs=header_size
        support_reject_bytes=len(reject)
        support_block_index_ofs=support_reject_ofs+support_reject_bytes
        block_index_blob=b''.join(struct.pack('<H',v) for v in block_index)
        support_block_data_ofs=support_block_index_ofs+len(block_index_blob)
        support_nav_offset_ofs=support_block_data_ofs+len(block_data)
        support_nav_edge_ofs=support_nav_offset_ofs+len(nav_offset_blob)
        support_nav_exception_ofs=support_nav_edge_ofs+len(nav_edge_blob)
        total_size=support_nav_exception_ofs+len(nav_exception_blob)
        if total_size>0xffff:
            raise SystemExit(f'{args.mapname}: external support blob exceeds one 64K SPI bank ({total_size})')
        flags=(1 if reject else 0)|2|4|(8 if args.layout=='hybrid' else 0)
        hdr=struct.pack('<4sBBBBhhBBHHHHHHHH',b'DWS1',1,flags,len(sectors),support_block_shift,
                        support_block_origin_x,support_block_origin_y,support_block_width,support_block_height,
                        support_reject_ofs,support_reject_bytes,support_block_index_ofs,support_block_data_ofs,
                        support_nav_offset_ofs,support_nav_edge_ofs,support_nav_exception_ofs,len(nav_edges))
        if len(hdr)>header_size: raise SystemExit('internal support header overflow')
        hdr+=b'\0'*(header_size-len(hdr))
        support_blob=hdr+reject+block_index_blob+bytes(block_data)+nav_offset_blob+nav_edge_blob+nav_exception_blob
        args.support_output.parent.mkdir(parents=True,exist_ok=True)
        args.support_output.write_bytes(support_blob)

    sky_seg_counts={
        'front_ceil':sum(1 for *_,rf in segs if rf&RF_FRONT_CEIL_SKY),
        'back_ceil':sum(1 for *_,rf in segs if rf&RF_BACK_CEIL_SKY),
        'upper':sum(1 for *_,rf in segs if rf&RF_UPPER_SKY),
        'mid':sum(1 for *_,rf in segs if rf&RF_MID_SKY),
        'lower':sum(1 for *_,rf in segs if rf&RF_LOWER_SKY),
    }

    coll_store=max(1,len(collision_bytes_rows)); door_store=max(1,len(doors)); door_trig_store=max(1,len(door_triggers))
    door_use_group_store=max(1,len(door_use_groups)); door_walk_group_store=max(1,len(door_walk_groups)); door_shoot_group_store=max(1,len(door_shoot_groups))
    lift_store=max(1,len(lifts)); lift_trig_store=max(1,len(lift_triggers)); pickup_store=max(1,len(pickups)); tele_store=max(1,len(teleports)); nav_store=max(1,len(nav_edges)); switch_store=max(1,len(switches))
    node_dir_decl='int8_t dx,dy;' if (dir8 or node_dir_sparse_wide) else 'int16_t dx,dy;'
    node_dir_bytes=len(node_dirs)*2+len(node_dir_wide)*4 if node_dir_sparse_wide else len(node_dirs)*(2 if dir8 else 4)
    node_bytes=(len(node_rows)*(4 if node_dir_nibble_packed else 5)+len(node_dir_hi)+
                node_dir_bytes+len(node_origin_exceptions)*4)
    seg_bytes=len(segs)*(3 if seg_state_nibble_packed else 4)+len(seg_state_hi)
    collision_bytes=(len(collision_bytes_rows)+len(collision_delta_exceptions)+len(collision_door_pos_deltas)+len(collision_doors)) if collision_quad_packed else len(collision)*2
    ssector_bytes=(len(ss_count_bytes)+len(ss_first)*2) if ssector_count_packed else len(ssecs)*2
    pickup_bytes=len(pickups)*4+len(pickup_ss_hi)
    nav_offset_bytes=(len(nav_degree_bytes)+len(nav_checkpoints)*2) if nav_degree_packed else (len(nav_offset_lo)+len(nav_offset_hi))
    # Precompute optional C declaration fragments outside the large f-string.
    # Python <=3.11 rejects backslashes inside f-string expression fields.
    vertex_hi_decl = (
        'static const uint8_t doom_vertex_hi[' + str(len(vertex_hi)) +
        'u] PROGMEM = {\n' + vertex_hi_text + '\n};'
    ) if vertex_nibble_packed else ''
    seg_state_hi_decl = (
        'static const uint8_t doom_seg_state_hi[' + str(len(seg_state_hi)) +
        'u] PROGMEM = {\n' + seg_state_hi_text + '\n};'
    ) if seg_state_nibble_packed else ''
    if ssector_count_packed:
        ssector_decl = (
            'static const uint8_t doom_ssector_counts[' + str(max(1,len(ss_count_bytes))) +
            'u] PROGMEM = {\n' + (ss_count_text or '    0u,') + '\n};\n' +
            'static const uint16_t doom_ssector_first[' + str(max(1,len(ss_first))) +
            'u] PROGMEM = {\n' + (ss_first_text or '    0u,') + '\n};'
        )
    else:
        ssector_decl = (
            'static const DoomSubsector doom_ssectors[DOOM_SSECTOR_COUNT] PROGMEM = {\n' +
            ssector_text + '\n};'
        )
    ss_profile_door_decl = (
        'static const uint8_t doom_ss_profile_door[' + str(max(1,ss_dynamic_profile_count)) +
        'u] PROGMEM = {\n' + (ss_profile_door_text or '    0u,') + '\n};'
    ) if wide_doors else ''
    if nav_degree_packed:
        nav_index_decl = (
            'static const uint8_t doom_nav_degree[' + str(max(1,len(nav_degree_bytes))) +
            'u] PROGMEM = {\n' + (nav_degree_text or '    0u,') + '\n};\n' +
            'static const uint16_t doom_nav_checkpoint[' + str(max(1,len(nav_checkpoints))) +
            'u] PROGMEM = {\n' + (nav_checkpoint_text or '    0u,') + '\n};'
        )
    else:
        nav_index_decl = (
            'static const uint8_t doom_nav_offset_lo[DOOM_SECTOR_COUNT+1u] PROGMEM = {\n' +
            nav_offset_lo_text + '\n};'
        )
        if nav_offset_hi:
            nav_index_decl += (
                '\nstatic const uint8_t doom_nav_offset_hi[' + str(len(nav_offset_hi)) +
                'u] PROGMEM = {\n' + nav_offset_hi_text + '\n};'
            )
    collision_door_decl = ''
    if collision_quad_packed:
        collision_door_decl = (
            'static const uint8_t doom_collision_door_pos_deltas[' +
            str(max(1,len(collision_door_pos_deltas))) + 'u] PROGMEM = {\n' +
            (collision_door_pos_delta_text or '    0u,') + '\n};\n' +
            'static const uint8_t doom_collision_delta_exceptions[' +
            str(max(1,len(collision_delta_exceptions))) + 'u] PROGMEM = {\n' +
            (collision_delta_exception_text or '    0u,') + '\n};\n' +
            'static const uint8_t doom_collision_doors[' +
            str(max(1,len(collision_doors))) + 'u] PROGMEM = {\n' +
            (collision_door_text or '    0u,') + '\n};'
        )
    node_dir_hi_decl = (
        'static const uint8_t doom_node_dir_hi[' + str(len(node_dir_hi)) +
        'u] PROGMEM = {\n' + node_dir_hi_text + '\n};'
    ) if node_dir_nibble_packed else ''
    node_dir_wide_decl = (
        'static const DoomNodeDirWide doom_node_dir_wide[' + str(max(1,len(node_dir_wide))) +
        'u] PROGMEM = {\n' + node_dir_wide_text + '\n};'
    ) if node_dir_sparse_wide else ''

    cache_note=f' [vertex cache {args.vertex_cache_size}]' if args.vertex_cache_size else ''
    out=f'''/* AUTO-GENERATED compact map by tools/gen_iwad_map.py from {args.wad.name}:{args.mapname}{' [Jaguar WAD]' if jaguar_wad else ''}{cache_note}. */
#ifndef DOOM_RUNTIME_MAP_H
#define DOOM_RUNTIME_MAP_H
#include <avr/pgmspace.h>
#include <stdint.h>
#define DOOM_COMPACT_MAP 1
#ifndef DOOM_EXTERNAL_SUPPORT
#define DOOM_EXTERNAL_SUPPORT 0
#endif
#define DOOM_SUPPORT_AVAILABLE {1 if args.support_output is not None else 0}
#define DOOM_SUPPORT_SIZE {len(support_blob)}u
#define DOOM_SUPPORT_UZE_FILENAME "{support_uze_name}"
#define DOOM_SUPPORT_DOS_NAME "{support_dos_name}"
#define DOOM_SUPPORT_REJECT_OFS {support_reject_ofs}u
#define DOOM_SUPPORT_REJECT_BYTES {support_reject_bytes}u
#define DOOM_SUPPORT_BLOCK_SHIFT {support_block_shift}u
#define DOOM_SUPPORT_BLOCK_ORIGIN_X {support_block_origin_x}
#define DOOM_SUPPORT_BLOCK_ORIGIN_Y {support_block_origin_y}
#define DOOM_SUPPORT_BLOCK_WIDTH {support_block_width}u
#define DOOM_SUPPORT_BLOCK_HEIGHT {support_block_height}u
#define DOOM_SUPPORT_BLOCK_INDEX_OFS {support_block_index_ofs}u
#define DOOM_SUPPORT_BLOCK_DATA_OFS {support_block_data_ofs}u
#define DOOM_SUPPORT_NAV_OFFSET_OFS {support_nav_offset_ofs}u
#define DOOM_SUPPORT_NAV_EDGE_OFS {support_nav_edge_ofs}u
#define DOOM_SUPPORT_NAV_EXCEPTION_OFS {support_nav_exception_ofs}u
#define DOOM_VERTEX_NIBBLE_PACKED {1 if vertex_nibble_packed else 0}
#define DOOM_HOT_LAYOUT_FAST {1 if args.layout=='hybrid' else 0}
#define DOOM_DERIVE_NOVT 1
#define DOOM_LINE_VERTEX_COUNT {line_vertex_count}u
#define DOOM_MAP_SOURCE_JAGUAR {1 if jaguar_wad else 0}
#ifndef DOOM_FAST_HOTPATH
#define DOOM_FAST_HOTPATH 0
#endif
#if (DOOM_FAST_HOTPATH + 0) == 0
#define DOOM_NODE_DIR8 {1 if dir8 else 0}
#define DOOM_NODE_DIR_SPARSE_WIDE {1 if node_dir_sparse_wide else 0}
#define DOOM_NODE_DIR_WIDE_SENTINEL {node_dir_wide_sentinel}
#define DOOM_NODE_DIR_WIDE_COUNT {len(node_dir_wide)}u
#define DOOM_NODE_VREF_PACKED 1
#define DOOM_NODE_DIR_PROFILED 1
#define DOOM_NODE_DIR_NIBBLE_PACKED {1 if node_dir_nibble_packed else 0}
#define DOOM_NODE_DIR_PROFILE_COUNT {len(node_dirs)}u
#define DOOM_NODE_ORIGIN_EXCEPTION_COUNT {len(node_origin_exceptions)}u
#else
#define DOOM_NODE_DIR8 {1 if dir8 else 0}
#define DOOM_NODE_DIR_SPARSE_WIDE 0
#define DOOM_NODE_DIR_WIDE_SENTINEL 0
#define DOOM_NODE_DIR_WIDE_COUNT 0u
#define DOOM_NODE_VREF_PACKED 0
#define DOOM_NODE_DIR_PROFILED 0
#define DOOM_NODE_DIR_NIBBLE_PACKED 0
#define DOOM_NODE_DIR_PROFILE_COUNT 0u
#define DOOM_NODE_ORIGIN_EXCEPTION_COUNT 0u
#endif
#define DOOM_SS_PROFILED 1
#define DOOM_SS_SECTOR_PROFILED 1
#define DOOM_MOVER_SECTOR_DERIVED 1
#define DOOM_COLLISION_SEGREF_PACKED 1
#define DOOM_COLLISION_NIBBLE_PACKED 0
#define DOOM_COLLISION_DELTA_PACKED 0
#define DOOM_COLLISION_PAIR_PACKED 0
#define DOOM_COLLISION_QUAD_PACKED {1 if collision_quad_packed else 0}
#define DOOM_COLLISION_DELTA_EXCEPTION_COUNT {len(collision_delta_exceptions)}u
#define DOOM_COLLISION_DOOR_EDGE_COUNT {len(collision_doors)}u
#define DOOM_SSECTOR_COUNT_PACKED {1 if ssector_count_packed else 0}
#define DOOM_SSECTOR_CHECKPOINT_SHIFT {ss_checkpoint_shift}
#define DOOM_NAV_SEGREF_PACKED 1
#define DOOM_NAV_REF_NIBBLE_PACKED 1
#define DOOM_NAV_OFFSET_PACKED 1
#define DOOM_NAV_DEGREE_PACKED {1 if nav_degree_packed else 0}
#define DOOM_NAV_CHECKPOINT_SHIFT {nav_checkpoint_shift}
#define DOOM_NAV_OFFSET_HI {0 if nav_degree_packed else (1 if nav_offset_hi else 0)}
#define DOOM_TRIGGER_SEGREF_PACKED 1
#define DOOM_TRIGGER_EXCEPTION_COUNT {len(trigger_exceptions)}u
#define DOOM_TELEPORT_POINT_PACKED 1
#define DOOM_NAV_EXCEPTION_COUNT {len(nav_exceptions)}u
#define DOOM_PICKUP_PACKED 1
#define DOOM_PICKUP_NIBBLE_PACKED 1
#define DOOM_COMPACT_SIN_Q 1
#define DOOM_SPLIT_RECIP_NEAR 1
#define DOOM_SS_PROFILE_COUNT {len(ss_profiles)}u
#define DOOM_SS_META_SPARSE 1
#define DOOM_SS_DYNAMIC_PROFILE_COUNT {ss_dynamic_profile_count}u
#define DOOM_WIDE_DOORS {1 if wide_doors else 0}
#define DOOM_MAP_NAME "{display_name}"
#define DOOM_MAP_CENTER_X {center_x}
#define DOOM_MAP_CENTER_Y {center_y}
#define DOOM_RUNTIME_PRESCALE {PRESCALE}
#define DOOM_VERTEX_COUNT {len(verts)}u
#define DOOM_SEG_COUNT {len(segs)}u
#define DOOM_SEG_PROFILE_COUNT {len(ss_profiles)}u
#define DOOM_SEG_PROFILE_SHARED 1
#define DOOM_SEG_STATE_PROFILED 1
#define DOOM_SEG_STATE_NIBBLE_PACKED {1 if seg_state_nibble_packed else 0}
#define DOOM_SEG_STATE_HI3_PACKED {1 if seg_state_hi3_packed else 0}
#define DOOM_SEG_STATE_COUNT {len(seg_states)}u
#define DOOM_SSECTOR_COUNT {len(ssecs)}u
#define DOOM_NODE_COUNT {len(node_rows)}u
#define DOOM_COLLISION_EDGE_COUNT {len(collision)}u
#define DOOM_ACTOR_BLOCK_COUNT {actor_block_count}u
#define DOOM_ACTOR_BLOCK_BYTES {len(actor_block_bits)}u
#define DOOM_DOOR_COUNT {len(doors)}u
#define DOOM_DOOR_TRIGGER_COUNT {len(door_triggers)}u
#define DOOM_DOOR_USE_GROUP_COUNT {len(door_use_groups)}u
#define DOOM_DOOR_WALK_GROUP_COUNT {len(door_walk_groups)}u
#define DOOM_DOOR_SHOOT_GROUP_COUNT {len(door_shoot_groups)}u
#define DOOM_DOOR_STAY_MASK 0x{sum(1<<door_id_by_sec[sec] for sec in door_stay_secs if sec in door_id_by_sec):0{8 if wide_doors else 4}x}{'UL' if wide_doors else 'u'}
#define DOOM_LIFT_COUNT {len(lifts)}u
#define DOOM_NATIVE_LIFT_META 1
#define DOOM_LIFT_TRIGGER_COUNT {len(lift_triggers)}u
#define DOOM_PICKUP_COUNT {len(pickups)}u
#define DOOM_TELEPORT_COUNT {len(teleports)}u
#define DOOM_SWITCH_COUNT {len(switches)}u
#define DOOM_SECTOR_COUNT {len(sectors)}u
#define DOOM_NAV_EDGE_COUNT {len(nav_edges)}u
#define DOOM_DM_START_COUNT {len(dmstarts)}u
#define DOOM_BSP_ROOT {len(node_rows)-1}u
#define DOOM_NF_SUBSECTOR 0x8000u
#define DOOM_SEG_SOLID 0x01u
#define DOOM_SEG_NOVT1 0x02u
#define DOOM_SEG_NOVT2 0x04u
#define DOOM_SEG_TWOSIDED 0x08u
#define DOOM_RF_FRONT_CEIL_SKY 0x01u
#define DOOM_RF_BACK_CEIL_SKY 0x02u
#define DOOM_RF_UPPER_SKY 0x04u
#define DOOM_RF_MID_SKY 0x08u
#define DOOM_RF_LOWER_SKY 0x10u
#define DOOM_SEG_LIFT_ID_MASK 0x70u
#define DOOM_SEG_LIFT_BACK 0x80u
#define DOOM_EYE_HEIGHT_PS 6
#define DOOM_SPAWN_X {spawn_x}
#define DOOM_SPAWN_Y {spawn_y}
#define DOOM_SPAWN_ANGLE {spawn_angle}u
#define DOOM_PICKUP_SSG {PK_SSG}u
#define DOOM_PICKUP_ROCKET_WEAPON {PK_ROCKET_WEAPON}u
#define DOOM_PICKUP_PLASMA_WEAPON {PK_PLASMA_WEAPON}u
#define DOOM_PICKUP_CHAINGUN {PK_CHAINGUN}u
#define DOOM_PICKUP_SHELLS {PK_SHELLS}u
#define DOOM_PICKUP_SHELL_BOX {PK_SHELL_BOX}u
#define DOOM_PICKUP_ROCKET {PK_ROCKET}u
#define DOOM_PICKUP_ROCKET_BOX {PK_ROCKET_BOX}u
#define DOOM_PICKUP_CELL {PK_CELL}u
#define DOOM_PICKUP_CELL_PACK {PK_CELL_PACK}u
#define DOOM_PICKUP_BULLETS {PK_BULLETS}u
#define DOOM_PICKUP_BULLET_BOX {PK_BULLET_BOX}u
#define DOOM_PICKUP_STIM {PK_STIM}u
#define DOOM_PICKUP_MEDI {PK_MEDI}u
#define DOOM_PICKUP_ARMOR {PK_ARMOR}u
#define DOOM_PICKUP_MEGA_ARMOR {PK_MEGA_ARMOR}u
#define DOOM_PICKUP_SOULSPHERE {PK_SOULSPHERE}u
#define DOOM_PICKUP_MEGASPHERE {PK_MEGASPHERE}u
#define DOOM_PICKUP_KIND_EXTENDED 1
#ifndef DOOM_DOOR_STORAGE_COUNT
#define DOOM_DOOR_STORAGE_COUNT {door_store}u
#endif
#ifndef DOOM_LIFT_STORAGE_COUNT
#define DOOM_LIFT_STORAGE_COUNT {lift_store}u
#endif
#ifndef DOOM_PICKUP_STORAGE_COUNT
#define DOOM_PICKUP_STORAGE_COUNT {pickup_store}u
#endif

typedef struct __attribute__((packed)) {{ uint8_t {('xlo,ylo' if vertex_nibble_packed else 'b0,b1,b2')}; }} DoomVertex;
typedef struct __attribute__((packed)) {{ int16_t x,y; }} DoomNativeVertex;
typedef struct __attribute__((packed)) {{ uint8_t b0,b1,b2; }} DoomPoint20;
typedef struct __attribute__((packed)) {{ uint8_t vb0,vb1,vb2{',state' if not seg_state_nibble_packed else ''}; }} DoomSeg;
typedef struct __attribute__((packed)) {{ uint8_t profile,flags; }} DoomSegState;
typedef uint16_t DoomSubsector;
typedef struct __attribute__((packed)) {{ int8_t floor,ceil; }} DoomSubsectorProfile;
typedef {'uint8_t' if collision_quad_packed else 'uint16_t'} DoomCollisionEdge;
typedef struct __attribute__((packed)) {{ int8_t floor,closed,opened; }} DoomDoorConfig;
typedef struct __attribute__((packed)) {{ uint16_t ref; uint8_t door; }} DoomDoorTrigger;
typedef struct __attribute__((packed)) {{ uint16_t ref; {'uint32_t' if wide_doors else 'uint16_t'} mask; }} DoomDoorGroupTrigger;
typedef struct __attribute__((packed)) {{ int8_t top,bottom; uint8_t flags; }} DoomLiftConfig;
typedef struct __attribute__((packed)) {{ uint16_t ref; uint8_t flags; }} DoomLiftTrigger;
typedef struct __attribute__((packed)) {{ uint16_t ref; uint32_t mask; uint8_t use; }} DoomNativeLiftTrigger;
typedef struct __attribute__((packed)) {{ uint8_t b0,b1,b2,sslo; }} DoomPickup;
typedef struct __attribute__((packed)) {{ int16_t x,y; uint16_t ss; uint8_t kind; }} DoomNativePickup;
typedef struct __attribute__((packed)) {{ uint16_t ref; uint8_t b0,b1,b2,angle,flags; }} DoomTeleportTrigger;
typedef struct __attribute__((packed)) {{ uint16_t v1,v2; int16_t x,y; uint8_t angle,flags; }} DoomNativeTeleportTrigger;
typedef struct __attribute__((packed)) {{ int16_t x,y,dx,dy; uint16_t child0,child1; }} DoomNativeNode;
typedef struct __attribute__((packed)) {{ uint16_t ref,ss; }} DoomSwitchMarker;
typedef struct __attribute__((packed)) {{ uint8_t b0,b1,b2; }} DoomTriggerLineException;
typedef struct __attribute__((packed)) {{ uint8_t neighbour,reflo; }} DoomNavEdge;
typedef struct __attribute__((packed)) {{ int16_t x,y; uint8_t angle; }} DoomDeathmatchStart;
#if (DOOM_FAST_HOTPATH + 0) == 0
typedef struct __attribute__((packed)) {{ uint8_t rb0,rb1,rb2,rb3{',dir' if not node_dir_nibble_packed else ''}; }} DoomNode;
typedef struct __attribute__((packed)) {{ {node_dir_decl} }} DoomNodeDir;
typedef struct __attribute__((packed)) {{ int16_t dx,dy; }} DoomNodeDirWide;
typedef struct __attribute__((packed)) {{ int16_t x,y; }} DoomNodeOriginException;
#else
typedef struct __attribute__((packed)) {{ int16_t x,y; {node_fast_dir_decl} uint8_t cb0,cb1,cb2; }} DoomNode;
#endif
static const DoomVertex doom_vertices[DOOM_VERTEX_COUNT] PROGMEM = {{
{vert_text}
}};
static const DoomNativeVertex doom_vertices_native[DOOM_VERTEX_COUNT] PROGMEM = {{
{vertex_native_text}
}};
{vertex_hi_decl}
static const DoomSeg doom_segs[DOOM_SEG_COUNT] PROGMEM = {{
{seg_text}
}};
{seg_state_hi_decl}
static const DoomSegState doom_seg_states[DOOM_SEG_STATE_COUNT] PROGMEM = {{
{seg_state_text}
}};
#if DOOM_ACTOR_BLOCK_BYTES > 0
static const uint8_t doom_actor_block_bits[DOOM_ACTOR_BLOCK_BYTES] PROGMEM = {{
{actor_block_text}
}};
#endif
{ssector_decl}
static const uint8_t doom_ss_sector[DOOM_SSECTOR_COUNT] PROGMEM = {{
{ss_sector_text}
}};
static const uint8_t doom_ss_lift[DOOM_SSECTOR_COUNT] PROGMEM = {{
{ss_lift_text}
}};
static const uint8_t doom_sector_lift_direct[DOOM_SECTOR_COUNT] PROGMEM = {{
{sector_lift_direct_text}
}};
static const uint8_t doom_seg_front_lift[DOOM_SEG_COUNT] PROGMEM = {{
{seg_front_lift_text}
}};
static const uint8_t doom_seg_back_lift[DOOM_SEG_COUNT] PROGMEM = {{
{seg_back_lift_text}
}};
static const uint8_t doom_lift_sector_direct[{max(1,len(lifts))}u] PROGMEM = {{
{lift_sector_text or '    0u,'}
}};
static const uint8_t doom_sector_profile_id[DOOM_SECTOR_COUNT] PROGMEM = {{
{sector_profile_index_text}
}};
static const DoomSubsectorProfile doom_ss_profiles[DOOM_SS_PROFILE_COUNT] PROGMEM = {{
{ss_profile_text}
}};
static const uint8_t doom_ss_profile_mover[{max(1,ss_dynamic_profile_count)}u] PROGMEM = {{
{ss_profile_meta_text or '    0u,'}
}};
{ss_profile_door_decl}
#if !DOOM_EXTERNAL_SUPPORT
{nav_index_decl}
static const DoomNavEdge doom_nav_edges[{nav_store}u] PROGMEM = {{
{nav_text}
}};
static const uint8_t doom_nav_ref_hi[{max(1,len(nav_ref_hi))}u] PROGMEM = {{
{nav_ref_hi_text or '    0u,'}
}};
static const DoomPoint20 doom_nav_exceptions[{max(1,len(nav_exceptions))}u] PROGMEM = {{
{nav_exception_text}
}};
#endif
static const DoomTriggerLineException doom_trigger_line_exceptions[{max(1,len(trigger_exceptions))}u] PROGMEM = {{
{trigger_exception_text}
}};
#if !DOOM_EXTERNAL_SUPPORT
static const DoomCollisionEdge doom_collision_edges[{(max(1,len(collision_bytes_rows)) if collision_quad_packed else max(1,len(collision)))}u] PROGMEM = {{
{collision_text}
}};
{collision_door_decl}
#endif
static const DoomDoorConfig doom_doors[{door_store}u] PROGMEM = {{
{door_text}
}};
static const DoomDoorTrigger doom_door_triggers[{door_trig_store}u] PROGMEM = {{
{door_trigger_text}
}};
static const DoomDoorGroupTrigger doom_door_use_groups[{door_use_group_store}u] PROGMEM = {{
{door_use_group_text}
}};
static const DoomDoorGroupTrigger doom_door_walk_groups[{door_walk_group_store}u] PROGMEM = {{
{door_walk_group_text}
}};
static const DoomDoorGroupTrigger doom_door_shoot_groups[{door_shoot_group_store}u] PROGMEM = {{
{door_shoot_group_text}
}};
static const DoomLiftConfig doom_lifts[{lift_store}u] PROGMEM = {{
{lift_text}
}};
static const DoomLiftTrigger doom_lift_triggers[{lift_trig_store}u] PROGMEM = {{
{lift_trigger_text}
}};
static const DoomNativeLiftTrigger doom_native_lift_triggers[{lift_trig_store}u] PROGMEM = {{
{lift_trigger_native_text}
}};
static const DoomPickup doom_pickups[{pickup_store}u] PROGMEM = {{
{pickup_text}
}};
static const DoomNativePickup doom_pickups_native[{pickup_store}u] PROGMEM = {{
{pickup_native_text}
}};
static const uint8_t doom_pickup_ss_hi[{max(1,len(pickup_ss_hi))}u] PROGMEM = {{
{pickup_ss_hi_text or '    0u,'}
}};
static const uint8_t doom_pickup_kind_hi[{max(1,len(pickup_kind_hi))}u] PROGMEM = {{
{pickup_kind_hi_text or '    0u,'}
}};
static const DoomTeleportTrigger doom_teleports[{tele_store}u] PROGMEM = {{
{teleport_text}
}};
static const DoomNativeTeleportTrigger doom_teleports_native[{tele_store}u] PROGMEM = {{
{teleport_native_text}
}};
static const DoomSwitchMarker doom_switches[{switch_store}u] PROGMEM = {{
{switch_text}
}};
static const DoomDeathmatchStart doom_dm_starts[DOOM_DM_START_COUNT] PROGMEM = {{
{dm_text}
}};
static const DoomNativeNode doom_nodes_native[DOOM_NODE_COUNT] PROGMEM = {{
{node_native_text}
}};
#if (DOOM_FAST_HOTPATH + 0) == 0
static const DoomNode doom_nodes[DOOM_NODE_COUNT] PROGMEM = {{
{node_text}
}};
{node_dir_hi_decl}
static const DoomNodeDir doom_node_dirs[DOOM_NODE_DIR_PROFILE_COUNT] PROGMEM = {{
{node_dir_text}
}};
{node_dir_wide_decl}
static const DoomNodeOriginException doom_node_origin_exceptions[{max(1,len(node_origin_exceptions))}u] PROGMEM = {{
{node_origin_exception_text}
}};
#else
static const DoomNode doom_nodes[DOOM_NODE_COUNT] PROGMEM = {{
{node_fast_text}
}};
#endif
static const uint8_t doom_sin_q[62] PROGMEM = {{
{rows(sin_q[:62],16,lambda v:str(v)+'u')}
}};
static const uint16_t doom_recip_near16[64] PROGMEM = {{
{rows(recip_near[1:65],12,lambda v:str(v)+'u')}
}};
static const uint8_t doom_recip_mid8[63] PROGMEM = {{
{rows(recip_near[65:128],16,lambda v:str(v)+'u')}
}};
static const uint8_t doom_recip_far[224] PROGMEM = {{
{rows(recip_far,12,lambda v:str(v)+'u')}
}};
#endif
'''
    args.output.parent.mkdir(parents=True,exist_ok=True); args.output.write_text(out)
    if wide_doors:
        est=(len(verts)*(2 if vertex_nibble_packed else 3)+len(vertex_hi)+seg_bytes+len(seg_states)*2+len(actor_block_bits)+ssector_bytes+len(ssecs)+len(sectors)+len(ss_profiles)*2+ss_dynamic_profile_count*2+node_bytes+collision_bytes+
             len(doors)*3+len(door_triggers)*3+(len(door_use_groups)+len(door_walk_groups)+len(door_shoot_groups))*6+
             len(lifts)*3+len(lift_triggers)*3+
             pickup_bytes+len(teleports)*7+len(switches)*4+len(trigger_exceptions)*3+nav_offset_bytes+len(nav_edges)*2+len(nav_ref_hi)+len(nav_exceptions)*3+len(dmstarts)*5+477)
    else:
        est=(len(verts)*(2 if vertex_nibble_packed else 3)+len(vertex_hi)+seg_bytes+len(seg_states)*2+len(actor_block_bits)+ssector_bytes+len(ssecs)+len(sectors)+len(ss_profiles)*2+ss_dynamic_profile_count+node_bytes+collision_bytes+
             len(doors)*3+len(door_triggers)*3+(len(door_use_groups)+len(door_walk_groups)+len(door_shoot_groups))*4+
             len(lifts)*3+len(lift_triggers)*3+
             pickup_bytes+len(teleports)*7+len(switches)*4+len(trigger_exceptions)*3+nav_offset_bytes+len(nav_edges)*2+len(nav_ref_hi)+len(nav_exceptions)*3+len(dmstarts)*5+477)
    print(f'{display_name} <- {args.mapname} layout={args.layout}: center=({center_x},{center_y}) bbox=({minx},{maxx},{miny},{maxy})')
    print(f'vertices {len(verts)} line_vertices={line_vertex_count} segs {len(segs)} seg_states {len(seg_states)} source_seg_profiles {len(seg_profiles)} shared_profiles {len(ss_profiles)} subsectors {len(ssecs)} nodes {len(node_rows)} merges {merge_count}')
    fast_node_bytes=len(node_rows)*(9 if dir8 else 11)
    print(f'bsp node storage compact={node_bytes} fast_hotpath={fast_node_bytes} delta={fast_node_bytes-node_bytes:+d}')
    print(f'sky segs front_ceil={sky_seg_counts["front_ceil"]} back_ceil={sky_seg_counts["back_ceil"]} upper={sky_seg_counts["upper"]} mid={sky_seg_counts["mid"]} lower={sky_seg_counts["lower"]}')
    print(f'collision {len(collision)} doors {len(doors)} door_use_groups {len(door_use_groups)} door_walk_groups {len(door_walk_groups)} door_shoot_groups {len(door_shoot_groups)} lifts {len(lifts)} teleports {len(teleports)} switches {len(switches)} pickups {len(pickups)} nav_edges {len(nav_edges)} nav_exceptions={len(nav_exceptions)} trigger_exceptions={len(trigger_exceptions)} dmstarts {len(dmstarts)} node_dir8={dir8} node_dir_profiles={len(node_dirs)} node_dir_nibble={node_dir_nibble_packed} node_dir_wide={len(node_dir_wide)} node_origin_exceptions={len(node_origin_exceptions)} ss_profiles={len(ss_profiles)} ss_dynamic_profiles={ss_dynamic_profile_count} seg_state_nibble={seg_state_nibble_packed} collision_door_edges={len(collision_doors)} collision_delta_exceptions={len(collision_delta_exceptions)} collision_max_delta={collision_max_delta} exact_tagged_doors={exact_tagged_doors} wide_doors={wide_doors}')
    print('estimated compact map/table bytes',est)
    if args.support_output is not None:
        print(f'external support bytes {len(support_blob)} blockmap={support_block_width}x{support_block_height} reject={support_reject_bytes} nav={len(nav_edges)} edges')
        print('wrote',args.support_output)
    print('wrote',args.output)

if __name__=='__main__': main()
