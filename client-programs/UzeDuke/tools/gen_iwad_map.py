#!/usr/bin/env python3
"""Generate one compact Uzebox DoomWireframe map header from a Doom-format IWAD.

Pass 26 accepts both PC and Jaguar Doom WADs. Jaguar directory/header fields are big-endian and compressed lumps are decoded before the existing compact map packer runs.
"""
from __future__ import annotations
import argparse, math, struct
from pathlib import Path

PRESCALE = 8
ASPECT_NUM = 6
ASPECT_DEN = 5
DAMAGE_SPECIALS = {4, 5, 7, 16}
# Door action subset used by the selected classic maps.
# Manual specials target the sector immediately behind the used linedef.
MANUAL_DOOR_WAIT_SPECIALS = {1, 26, 27, 28}
MANUAL_DOOR_STAY_SPECIALS = {31, 32, 33, 34}
# Tagged specials target every sector carrying the linedef tag.
TAG_DOOR_STAY_WALK_SPECIALS = {2, 86, 109}
TAG_DOOR_WAIT_WALK_SPECIALS = {4, 90}
TAG_DOOR_STAY_USE_SPECIALS = {61, 103}
TAG_DOOR_STAY_SHOOT_SPECIALS = {46}
TAG_DOOR_WAIT_USE_SPECIALS = {63}
MANUAL_DOOR_SPECIALS = MANUAL_DOOR_WAIT_SPECIALS | MANUAL_DOOR_STAY_SPECIALS
TAG_DOOR_SPECIALS = (TAG_DOOR_STAY_WALK_SPECIALS | TAG_DOOR_WAIT_WALK_SPECIALS |
                     TAG_DOOR_STAY_USE_SPECIALS | TAG_DOOR_WAIT_USE_SPECIALS |
                     TAG_DOOR_STAY_SHOOT_SPECIALS)
DOOR_SPECIALS = MANUAL_DOOR_SPECIALS | TAG_DOOR_SPECIALS
# Pass-23 adjacent-sector fallback retained only for maps whose exact dynamic
# door set cannot fit the compact 4-bit per-side door role (currently E1M3).
LEGACY_DOOR_SPECIALS = {1, 26, 27, 28, 31, 46, 61, 63, 86, 90, 103, 109, 117, 118}

# Classic platform/lift family: lower to lowest neighboring floor, wait, return.
LIFT_WALK_SPECIALS = {10, 88, 120, 121}
LIFT_USE_SPECIALS = {21, 62, 122, 123}
# One-shot permanent floor lowers.
LOWER_STAY_WALK_SPECIALS = {36}
LOWER_STAY_USE_SPECIALS = {102}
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
PICKUP_KIND_BY_THING={
    82:PK_SSG, 2001:PK_SSG,
    2003:PK_ROCKET_WEAPON, 2004:PK_PLASMA_WEAPON, 2002:PK_CHAINGUN,
    2008:PK_SHELLS, 2049:PK_SHELL_BOX,
    2010:PK_ROCKET, 2046:PK_ROCKET_BOX,
    2047:PK_CELL, 17:PK_CELL_PACK,
    2007:PK_BULLETS, 2048:PK_BULLET_BOX,
    2011:PK_STIM, 2012:PK_MEDI,
    2018:PK_ARMOR, 2019:PK_MEGA_ARMOR,
}

SF_SOLID=1
SF_NOVT1=2
SF_NOVT2=4
SF_TWOSIDED=8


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


def main():
    ap=argparse.ArgumentParser()
    ap.add_argument('--wad',required=True,type=Path)
    ap.add_argument('--map',required=True,dest='mapname')
    ap.add_argument('--output',required=True,type=Path)
    ap.add_argument('--display-name',default=None,help='map name shown by the game; defaults to source lump name')
    args=ap.parse_args()

    directory,jaguar_wad=load_wad(args.wad)
    lumps=find_map_lumps(directory,args.mapname)
    vertexes=parse_lump(lumps,'VERTEXES','<hh')
    linedefs=parse_lump(lumps,'LINEDEFS','<HHHHHHH')
    sidedefs=parse_lump(lumps,'SIDEDEFS','<hh8s8s8sH')
    sectors=parse_lump(lumps,'SECTORS','<hh8s8sHHH')
    raw_segs=parse_lump(lumps,'SEGS','<HHhHHH')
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

    def seg_sectors(seg):
        ld=linedefs[seg[3]]; right,left=ld[5],ld[6]
        if seg[4]==0:
            front=sidedefs[right][5]
            back=sidedefs[left][5] if left!=0xffff else None
        else:
            front=sidedefs[left][5] if left!=0xffff else sidedefs[right][5]
            back=sidedefs[right][5] if left!=0xffff else None
        return front,back

    def neighbours(sec):
        out=set()
        for ld in linedefs:
            ss=[sd for sd in (ld[5],ld[6]) if sd!=0xffff]
            secs=[sidedefs[sd][5] for sd in ss]
            if sec in secs: out.update(x for x in secs if x!=sec)
        return out

    # Build the exact Doom door target set first.  The compact per-seg metadata
    # currently has four bits per door role, so maps needing >15 simultaneous
    # dynamic door sectors retain the older adjacent-sector fallback until the
    # role field is widened. MAP01/MAP07 fit the exact representation.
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

    exact_tagged_doors=(len(exact_door_secs)<=15)
    if exact_tagged_doors:
        door_secs=set(exact_door_secs)
        door_stay_secs=set(exact_door_stay_secs)
    else:
        # Legacy compact fallback used by E1M3 (20 exact dynamic door sectors).
        door_secs=set(); door_stay_secs=set()
        for ld in linedefs:
            if ld[3] in LEGACY_DOOR_SPECIALS and ld[6]!=0xffff:
                sec=sidedefs[ld[6]][5]
                door_secs.add(sec)
                if ld[3] in (MANUAL_DOOR_STAY_SPECIALS|
                             TAG_DOOR_STAY_WALK_SPECIALS|TAG_DOOR_STAY_USE_SPECIALS):
                    door_stay_secs.add(sec)

    lift_secs=set(); stay_bottom_secs=set(); lower_highest_secs=set()
    for ld in linedefs:
        spec,tag=ld[3],ld[4]
        if spec in MOVER_FLOOR_SPECIALS and tag:
            tagged={si for si,sec in enumerate(sectors) if sec[6]==tag}
            lift_secs.update(tagged)
            if spec in LOWER_STAY_WALK_SPECIALS:
                stay_bottom_secs.update(tagged)
            elif spec in LOWER_STAY_USE_SPECIALS:
                stay_bottom_secs.update(tagged)
                lower_highest_secs.update(tagged)
    door_secs=sorted(door_secs); lift_secs=sorted(lift_secs)
    if len(door_secs)>15: raise SystemExit(f'{args.mapname}: too many compact doors ({len(door_secs)})')
    if len(lift_secs)>7: raise SystemExit(f'{args.mapname}: too many lifts ({len(lift_secs)})')
    if set(door_secs)&set(lift_secs): raise SystemExit('sector cannot be door and lift in compact metadata')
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
        return fp_sectors[fi]!=fp_sectors[bi]

    out_segs=[]; ssecs=[]; merge_count=0
    for count,first in raw_ssecs:
        run=[]
        for ri in range(first,first+count):
            sg=raw_segs[ri]
            if not renderable(sg): continue
            fi,bi=seg_sectors(sg); cur=(sg[0],sg[1],fi,bi,sg[3])
            if run:
                a=run[-1]
                if a[1]==cur[0] and a[2]==cur[2] and a[3]==cur[3]:
                    av1=verts[a[0]]; av2=verts[a[1]]; bv2=verts[cur[1]]
                    if ((av2[0]-av1[0])*(bv2[1]-av1[1]) ==
                        (av2[1]-av1[1])*(bv2[0]-av1[0])):
                        run[-1]=(a[0],cur[1],a[2],a[3],a[4]); merge_count+=1; continue
            run.append(cur)
        first_out=len(out_segs); out_segs.extend(run)
        if len(run)>31: raise SystemExit('compact subsector has >31 render segs')
        ssecs.append((len(run),first_out))

    linedef_endpoints=set()
    for ld in linedefs: linedef_endpoints.update((ld[0],ld[1]))

    segs=[]; collision_by_key={}
    for v1,v2,fi,bi,ldi in out_segs:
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
        if lf is not None and lb is not None: raise SystemExit('seg borders two lift sectors; unsupported compact role')
        if lf is not None: flags|=((lf+1)&7)<<4
        elif lb is not None: flags|=0x80|(((lb+1)&7)<<4)
        fd=(door_id_by_sec.get(fi,-1)+1) if fi in door_id_by_sec else 0
        bd=(door_id_by_sec.get(bi,-1)+1) if bi in door_id_by_sec else 0
        roles=(fd&0x0f)|((bd&0x0f)<<4)
        segs.append((v1,v2,ff,fc,bf,bc,flags,roles))
        if flags&SF_SOLID:
            key=tuple(sorted((v1,v2))); door=0xff
            if flags&SF_TWOSIDED:
                if fi in door_id_by_sec: door=door_id_by_sec[fi]
                elif bi in door_id_by_sec: door=door_id_by_sec[bi]
            prev=collision_by_key.get(key)
            if prev is None or (prev==0xff and door!=0xff): collision_by_key[key]=door
    collision=[(v1,v2,d) for (v1,v2),d in sorted(collision_by_key.items())]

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

    lift_triggers=[]
    for ld in linedefs:
        if ld[3] not in MOVER_FLOOR_SPECIALS or not ld[4]: continue
        mask=0
        for sec in lift_secs:
            if sectors[sec][6]==ld[4]: mask|=1<<lift_id_by_sec[sec]
        if mask:
            flags=mask | (0x80 if ld[3] in (LIFT_USE_SPECIALS|LOWER_STAY_USE_SPECIALS) else 0)
            lift_triggers.append((ld[0],ld[1],flags))

    ssfloor=[fp_sectors[s][0] for s in ss_sector]
    ssceil=[fp_sectors[s][1] for s in ss_sector]
    # lower nibble door+1, bits 4..6 lift+1, bit7 damage.
    ssmeta=[]
    for s in ss_sector:
        d=door_id_by_sec.get(s,-1)+1 if s in door_id_by_sec else 0
        l=lift_id_by_sec.get(s,-1)+1 if s in lift_id_by_sec else 0
        h=1 if sectors[s][5] in DAMAGE_SPECIALS else 0
        ssmeta.append((d&0x0f)|((l&0x07)<<4)|(0x80 if h else 0))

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
        a=sidedefs[ld[5]][5]; b=sidedefs[ld[6]][5]
        if a==b: continue
        x1,y1=verts[ld[0]]; x2,y2=verts[ld[1]]
        mx=round_div(x1+x2,2); my=round_div(y1+y2,2)
        width2=(x2-x1)*(x2-x1)+(y2-y1)*(y2-y1)
        key=(a,b) if a<b else (b,a)
        if key not in nav_best or width2>nav_best[key][0]: nav_best[key]=(width2,mx,my)
    nav_by_sector=[[] for _ in sectors]
    for (a,b),(_,mx,my) in nav_best.items():
        nav_by_sector[a].append((b,mx,my));nav_by_sector[b].append((a,mx,my))
    nav_offsets=[0]; nav_edges=[]
    for edges in nav_by_sector:
        nav_edges.extend(sorted(edges));nav_offsets.append(len(nav_edges))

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
    if len(teleports)>8:
        raise SystemExit(f'{args.mapname}: compact teleport used-mask supports <=8 triggers')

    pickups=[]
    for x,y,ang,typ,flags in things:
        kind=PICKUP_KIND_BY_THING.get(typ)
        if kind is None: continue
        ss=find_ss(x,y)
        pickups.append((x,y,ss,kind))

    def pack_vertex(x,y):
        if not (-512<=x<=511 and -512<=y<=511): raise SystemExit(f'compact vertex out of range {(x,y)}')
        v=(x&0x3ff)|((y&0x3ff)<<10); return v&255,(v>>8)&255,(v>>16)&255
    def pack_vpair_door(v1,v2,door):
        dc=0 if door==0xff else door+1
        v=v1|(v2<<10)|(dc<<20); return v&255,(v>>8)&255,(v>>16)&255
    def pack_vpair(v1,v2):
        v=v1|(v2<<10); return v&255,(v>>8)&255,(v>>16)&255
    if len(segs)>=2048: raise SystemExit('compact seg id overflow')
    if max(len(node_rows),len(ssecs))>=512: raise SystemExit('compact BSP child id overflow')
    def child10(v): return (0x200|(v&0x1ff)) if (v&0x8000) else (v&0x1ff)
    def pack_children(c0,c1):
        v=child10(c0)|(child10(c1)<<10); return v&255,(v>>8)&255,(v>>16)&255

    import math as _math
    norm_nodes=[]; dir8=True
    for x,y,dx,dy,c0,c1 in node_rows:
        g=_math.gcd(abs(dx),abs(dy)) or 1; ndx,ndy=dx//g,dy//g
        if not (-128<=ndx<=127 and -128<=ndy<=127): dir8=False
        norm_nodes.append((x,y,ndx,ndy,c0,c1))

    sin_q=[max(-256,min(256,round(math.sin(a*2*math.pi/256.0)*256))) for a in range(65)]
    recip_near=[0]+[min(65535,(64*256+vy//2)//vy) for vy in range(1,128)]
    recip_far=[min(65535,(64*256+(128+i*4+2)//2)//(128+i*4+2)) for i in range((1024-128)//4)]

    vert_text='\n'.join('    {%du, %du, %du},'%pack_vertex(x,y) for x,y in verts)
    seg_text='\n'.join(f'    {{{a}u, {b}u, {c}u, {ff}, {fc}, {bf}, {bc}, 0x{fl:02x}u, 0x{dr:02x}u}},'
                          for v1,v2,ff,fc,bf,bc,fl,dr in segs for a,b,c in [pack_vpair(v1,v2)])
    ss_text='\n'.join(f'    {(f|(c<<11))}u,' for c,f in ssecs)
    collision_text='\n'.join('    {%du, %du, %du},'%pack_vpair_door(v1,v2,door) for v1,v2,door in collision) or '    {0u,0u,0u},'
    door_text='\n'.join(f'    {{{sec}u,{floor},{closed},{opened}}},' for sec,floor,closed,opened in doors) or '    {0u,0,0,0},'
    door_trigger_text='\n'.join(f'    {{{v1}u,{v2}u,{door}u}},' for v1,v2,door in door_triggers) or '    {0u,0u,0u},'
    door_use_group_text='\n'.join(f'    {{{v1}u,{v2}u,0x{mask:04x}u}},' for v1,v2,mask in door_use_groups) or '    {0u,0u,0u},'
    door_walk_group_text='\n'.join(f'    {{{v1}u,{v2}u,0x{mask:04x}u}},' for v1,v2,mask in door_walk_groups) or '    {0u,0u,0u},'
    door_shoot_group_text='\n'.join(f'    {{{v1}u,{v2}u,0x{mask:04x}u}},' for v1,v2,mask in door_shoot_groups) or '    {0u,0u,0u},'
    lift_text='\n'.join(f'    {{{sec}u,{top},{bottom},0x{cfg:02x}u}},' for sec,top,bottom,cfg in lifts) or '    {0u,0,0,0u},'
    lift_trigger_text='\n'.join(f'    {{{v1}u,{v2}u,0x{fl:02x}u}},' for v1,v2,fl in lift_triggers) or '    {0u,0u,0u},'
    node_text='\n'.join(f'    {{{x},{y},{dx},{dy},{a}u,{b}u,{c}u}},'
                        for x,y,dx,dy,c0,c1 in norm_nodes for a,b,c in [pack_children(c0,c1)])
    dm_text='\n'.join(f'    {{{x},{y},{a}u}},' for x,y,a in dmstarts)
    pickup_text='\n'.join(f'    {{{x},{y},{ss}u,{kind}u}},' for x,y,ss,kind in pickups) or '    {0,0,0u,0u},'
    def pack_nav_xy(x,y):
        if not (-512<=x<=511 and -512<=y<=511): raise SystemExit(f'nav portal out of compact range {(x,y)}')
        v=(x&0x3ff)|((y&0x3ff)<<10); return v&255,(v>>8)&255,(v>>16)&255
    nav_text='\n'.join(f'    {{{nb}u,{a}u,{b}u,{c}u}},' for nb,x,y in nav_edges for a,b,c in [pack_nav_xy(x,y)]) or '    {0u,0u,0u,0u},'
    nav_offset_text=rows(nav_offsets,16,lambda v:str(v)+'u')
    ss_sector_text=rows(ss_sector,20,lambda v:str(v)+'u')
    teleport_text='\n'.join(f'    {{{v1}u,{v2}u,{x},{y},{ang}u,{fl}u}},' for v1,v2,x,y,ang,fl in teleports) or '    {0u,0u,0,0,0u,0u},'

    coll_store=max(1,len(collision)); door_store=max(1,len(doors)); door_trig_store=max(1,len(door_triggers))
    door_use_group_store=max(1,len(door_use_groups)); door_walk_group_store=max(1,len(door_walk_groups)); door_shoot_group_store=max(1,len(door_shoot_groups))
    lift_store=max(1,len(lifts)); lift_trig_store=max(1,len(lift_triggers)); pickup_store=max(1,len(pickups)); tele_store=max(1,len(teleports)); nav_store=max(1,len(nav_edges))
    node_dir_decl='int8_t dx,dy;' if dir8 else 'int16_t dx,dy;'
    out=f'''/* AUTO-GENERATED compact map by tools/gen_iwad_map.py from {args.wad.name}:{args.mapname}{' [Jaguar WAD]' if jaguar_wad else ''}. */
#ifndef DOOM_RUNTIME_MAP_H
#define DOOM_RUNTIME_MAP_H
#include <avr/pgmspace.h>
#include <stdint.h>
#define DOOM_COMPACT_MAP 1
#define DOOM_MAP_SOURCE_JAGUAR {1 if jaguar_wad else 0}
#define DOOM_NODE_DIR8 {1 if dir8 else 0}
#define DOOM_MAP_NAME "{display_name}"
#define DOOM_MAP_CENTER_X {center_x}
#define DOOM_MAP_CENTER_Y {center_y}
#define DOOM_RUNTIME_PRESCALE {PRESCALE}
#define DOOM_VERTEX_COUNT {len(verts)}u
#define DOOM_SEG_COUNT {len(segs)}u
#define DOOM_SSECTOR_COUNT {len(ssecs)}u
#define DOOM_NODE_COUNT {len(node_rows)}u
#define DOOM_COLLISION_EDGE_COUNT {len(collision)}u
#define DOOM_DOOR_COUNT {len(doors)}u
#define DOOM_DOOR_TRIGGER_COUNT {len(door_triggers)}u
#define DOOM_DOOR_USE_GROUP_COUNT {len(door_use_groups)}u
#define DOOM_DOOR_WALK_GROUP_COUNT {len(door_walk_groups)}u
#define DOOM_DOOR_SHOOT_GROUP_COUNT {len(door_shoot_groups)}u
#define DOOM_DOOR_STAY_MASK 0x{sum(1<<door_id_by_sec[sec] for sec in door_stay_secs if sec in door_id_by_sec):04x}u
#define DOOM_LIFT_COUNT {len(lifts)}u
#define DOOM_LIFT_TRIGGER_COUNT {len(lift_triggers)}u
#define DOOM_PICKUP_COUNT {len(pickups)}u
#define DOOM_TELEPORT_COUNT {len(teleports)}u
#define DOOM_SECTOR_COUNT {len(sectors)}u
#define DOOM_NAV_EDGE_COUNT {len(nav_edges)}u
#define DOOM_DM_START_COUNT {len(dmstarts)}u
#define DOOM_BSP_ROOT {len(node_rows)-1}u
#define DOOM_NF_SUBSECTOR 0x8000u
#define DOOM_SEG_SOLID 0x01u
#define DOOM_SEG_NOVT1 0x02u
#define DOOM_SEG_NOVT2 0x04u
#define DOOM_SEG_TWOSIDED 0x08u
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
#ifndef DOOM_DOOR_STORAGE_COUNT
#define DOOM_DOOR_STORAGE_COUNT {door_store}u
#endif
#ifndef DOOM_LIFT_STORAGE_COUNT
#define DOOM_LIFT_STORAGE_COUNT {lift_store}u
#endif
#ifndef DOOM_PICKUP_STORAGE_COUNT
#define DOOM_PICKUP_STORAGE_COUNT {pickup_store}u
#endif

typedef struct __attribute__((packed)) {{ uint8_t b0,b1,b2; }} DoomVertex;
typedef struct __attribute__((packed)) {{ uint8_t vb0,vb1,vb2; int8_t ff,fc,bf,bc; uint8_t flags,door_roles; }} DoomSeg;
typedef uint16_t DoomSubsector;
typedef struct __attribute__((packed)) {{ uint8_t b0,b1,b2; }} DoomCollisionEdge;
typedef struct __attribute__((packed)) {{ uint8_t sector; int8_t floor,closed,opened; }} DoomDoorConfig;
typedef struct __attribute__((packed)) {{ uint16_t v1,v2; uint8_t door; }} DoomDoorTrigger;
typedef struct __attribute__((packed)) {{ uint16_t v1,v2,mask; }} DoomDoorGroupTrigger;
typedef struct __attribute__((packed)) {{ uint8_t sector; int8_t top,bottom; uint8_t flags; }} DoomLiftConfig;
typedef struct __attribute__((packed)) {{ uint16_t v1,v2; uint8_t flags; }} DoomLiftTrigger;
typedef struct __attribute__((packed)) {{ int16_t x,y; uint16_t ss; uint8_t kind; }} DoomPickup;
typedef struct __attribute__((packed)) {{ uint16_t v1,v2; int16_t x,y; uint8_t angle,flags; }} DoomTeleportTrigger;
typedef struct __attribute__((packed)) {{ uint8_t neighbour,b0,b1,b2; }} DoomNavEdge;
typedef struct __attribute__((packed)) {{ int16_t x,y; uint8_t angle; }} DoomDeathmatchStart;
typedef struct __attribute__((packed)) {{ int16_t x,y; {node_dir_decl} uint8_t cb0,cb1,cb2; }} DoomNode;
static const DoomVertex doom_vertices[DOOM_VERTEX_COUNT] PROGMEM = {{
{vert_text}
}};
static const DoomSeg doom_segs[DOOM_SEG_COUNT] PROGMEM = {{
{seg_text}
}};
static const DoomSubsector doom_ssectors[DOOM_SSECTOR_COUNT] PROGMEM = {{
{ss_text}
}};
static const int8_t doom_ss_floor[DOOM_SSECTOR_COUNT] PROGMEM = {{
{rows(ssfloor,20,lambda v:str(v))}
}};
static const int8_t doom_ss_ceil[DOOM_SSECTOR_COUNT] PROGMEM = {{
{rows(ssceil,20,lambda v:str(v))}
}};
static const uint8_t doom_ss_mover_hurt[DOOM_SSECTOR_COUNT] PROGMEM = {{
{rows(ssmeta,20,lambda v:str(v)+'u')}
}};
static const uint8_t doom_ss_sector[DOOM_SSECTOR_COUNT] PROGMEM = {{
{ss_sector_text}
}};
static const uint16_t doom_nav_offsets[DOOM_SECTOR_COUNT+1u] PROGMEM = {{
{nav_offset_text}
}};
static const DoomNavEdge doom_nav_edges[{nav_store}u] PROGMEM = {{
{nav_text}
}};
static const DoomCollisionEdge doom_collision_edges[{coll_store}u] PROGMEM = {{
{collision_text}
}};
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
static const DoomPickup doom_pickups[{pickup_store}u] PROGMEM = {{
{pickup_text}
}};
static const DoomTeleportTrigger doom_teleports[{tele_store}u] PROGMEM = {{
{teleport_text}
}};
static const DoomDeathmatchStart doom_dm_starts[DOOM_DM_START_COUNT] PROGMEM = {{
{dm_text}
}};
static const DoomNode doom_nodes[DOOM_NODE_COUNT] PROGMEM = {{
{node_text}
}};
static const int16_t doom_sin_q[65] PROGMEM = {{
{rows(sin_q,12,lambda v:str(v))}
}};
static const uint16_t doom_recip_near[128] PROGMEM = {{
{rows(recip_near,12,lambda v:str(v)+'u')}
}};
static const uint16_t doom_recip_far[224] PROGMEM = {{
{rows(recip_far,12,lambda v:str(v)+'u')}
}};
#endif
'''
    args.output.parent.mkdir(parents=True,exist_ok=True); args.output.write_text(out)
    node_bytes=len(node_rows)*(9 if dir8 else 11)
    est=(len(verts)*3+len(segs)*9+len(ssecs)*3+node_bytes+len(collision)*3+
         len(doors)*4+len(door_triggers)*5+(len(door_use_groups)+len(door_walk_groups)+len(door_shoot_groups))*6+
         len(lifts)*4+len(lift_triggers)*5+
         len(pickups)*7+len(teleports)*10+len(ss_sector)+len(nav_offsets)*2+len(nav_edges)*4+len(dmstarts)*5+130+704)
    print(f'{display_name} <- {args.mapname}: center=({center_x},{center_y}) bbox=({minx},{maxx},{miny},{maxy})')
    print(f'vertices {len(verts)} segs {len(segs)} subsectors {len(ssecs)} nodes {len(node_rows)} merges {merge_count}')
    print(f'collision {len(collision)} doors {len(doors)} door_use_groups {len(door_use_groups)} door_walk_groups {len(door_walk_groups)} door_shoot_groups {len(door_shoot_groups)} lifts {len(lifts)} teleports {len(teleports)} pickups {len(pickups)} nav_edges {len(nav_edges)} dmstarts {len(dmstarts)} node_dir8={dir8} exact_tagged_doors={exact_tagged_doors}')
    print('estimated compact map/table bytes',est)
    print('wrote',args.output)

if __name__=='__main__': main()
