#!/usr/bin/env python3
from __future__ import annotations
import argparse,math,re,struct
from pathlib import Path

NUM_RE=re.compile(r"-?(?:0x[0-9A-Fa-f]+|\d+)(?:[uUlL]+)?")

def nums(s):
    out=[]
    for tok in NUM_RE.findall(s):
        tok=re.sub(r'[uUlL]+$','',tok);out.append(int(tok,0))
    return out

def emit_vals(vals,n=16,fmt=lambda v:str(v)):
    return '\n'.join('    '+', '.join(fmt(v) for v in vals[i:i+n])+',' for i in range(0,len(vals),n)) or '    0,'

def macro(text,name,default=None):
    m=re.search(r'^#define\s+'+re.escape(name)+r'\s+(.+?)\s*$',text,re.M)
    if not m:
        if default is not None:return default
        raise SystemExit(f'missing macro {name}')
    v=re.sub(r'([0-9A-Fa-fx]+)[uUlL]+$',r'\1',m.group(1).strip())
    return int(v,0)

def find_arrays(text,name):
    pat=re.compile(r'static\s+const\s+([^;=]+?)\s+'+re.escape(name)+r'\s*\[([^\]]*)\]\s*PROGMEM\s*=\s*\{',re.S)
    found=[]
    for m in pat.finditer(text):
        brace=m.end()-1;depth=0;i=brace
        while i<len(text):
            if text[i]=='{':depth+=1
            elif text[i]=='}':
                depth-=1
                if depth==0:found.append((m.group(1).strip(),text[brace+1:i]));break
            i+=1
    return found

def rows(text,name,n,which=0):
    a=find_arrays(text,name)
    if not a:raise SystemExit(f'missing array {name}')
    v=nums(a[which][1])
    if len(v)%n:raise SystemExit(f'{name}: malformed ({len(v)} values)')
    return [v[i:i+n] for i in range(0,len(v),n)]

def sign10(v):
    v&=0x3ff
    return v-0x400 if v&0x200 else v

def s8(v):
    v&=255
    return v-256 if v&128 else v

def u16(v):return v&0xffff

def decode_packed_vertex(r):
    p=(r[0]&255)|((r[1]&255)<<8)|((r[2]&255)<<16)
    return sign10(p),sign10(p>>10)

def decode_seg_pair(r):
    p=(r[0]&255)|((r[1]&255)<<8)|((r[2]&255)<<16)
    return p&0x3ff,(p>>10)&0x3ff

def decode_child10(v):
    v&=0x3ff
    return (0x8000|(v&0x1ff)) if (v&0x200) else (v&0x1ff)

def align(v,a):return (v+a-1)&~(a-1)

PREVIEW_W=48
PREVIEW_H=32
PREVIEW_FRAMES=16
PREVIEW_FRAME_BYTES=PREVIEW_W*(PREVIEW_H//8)
PREVIEW_BYTES=PREVIEW_FRAMES*PREVIEW_FRAME_BYTES


def make_level_preview(level, frames=PREVIEW_FRAMES):
    """Pre-bake a tiny tilted top-down rotating wireframe.

    The output uses the same vertical-byte layout as the Mode-23 Arduboy
    framebuffer: x + (y>>3)*width, bit (y&7).  Only geometry that can actually
    produce a visible wall/height transition is retained; invisible two-sided
    trigger lines are discarded before rasterization.  This keeps dense PWADs
    readable at 48x32 rather than turning the thumbnail into a solid blob.
    """
    vr=level['data']['vertices']
    sr=level['data']['segs']
    verts=[struct.unpack_from('<hh',vr,o) for o in range(0,len(vr),4)]
    edges=set()
    # Native-hot DoomSeg is 14 bytes: v1,v2, front/back floor/ceil, flags,
    # front/back door, front/back lift, pad.
    for o in range(0,len(sr),14):
        if o+14>len(sr):break
        v1,v2,ff,fc,bf,bc,flags,_fd,_bd,_fl,_bl,_pad=struct.unpack_from('<HHbbbbBBBBBB',sr,o)
        if v1>=len(verts) or v2>=len(verts) or v1==v2:continue
        # 0x08 = two-sided. If both sides have identical vertical extents the
        # line is not visible geometry in the wireframe renderer.
        if (flags&0x08) and ff==bf and fc==bc:continue
        a,b=(v1,v2) if v1<v2 else (v2,v1)
        edges.add((a,b))
    if not edges:
        return bytes(frames*PREVIEW_FRAME_BYTES)

    used={i for e in edges for i in e}
    xs=[verts[i][0] for i in used];ys=[verts[i][1] for i in used]
    cx=(min(xs)+max(xs))*0.5;cy=(min(ys)+max(ys))*0.5
    radius=max(math.hypot(verts[i][0]-cx,verts[i][1]-cy) for i in used)
    if radius<1.0:radius=1.0
    # Foreshortening makes the map read like a tilted wireframe object and
    # lets the 48x32 thumbnail use nearly its full width at every angle.
    squash=0.58
    scale=min((PREVIEW_W-3)/(2.0*radius),(PREVIEW_H-3)/(2.0*radius*squash))

    def put(buf,x,y):
        if 0<=x<PREVIEW_W and 0<=y<PREVIEW_H:
            buf[x+(y>>3)*PREVIEW_W]|=1<<(y&7)

    def line(buf,x0,y0,x1,y1):
        dx=abs(x1-x0);sx=1 if x0<x1 else -1
        dy=-abs(y1-y0);sy=1 if y0<y1 else -1
        err=dx+dy
        while True:
            put(buf,x0,y0)
            if x0==x1 and y0==y1:break
            e2=err*2
            if e2>=dy:err+=dy;x0+=sx
            if e2<=dx:err+=dx;y0+=sy

    out=bytearray()
    ox=(PREVIEW_W-1)*0.5;oy=(PREVIEW_H-1)*0.5
    focus_x=sorted(xs)[len(xs)//2];focus_y=sorted(ys)[len(ys)//2]
    for fi in range(frames):
        a=2.0*math.pi*fi/frames;c=math.cos(a);sn=math.sin(a)
        detail=math.sin(math.pi*fi/frames)**2
        zoom=1.0+1.25*detail
        pan_x=cx+(focus_x-cx)*detail;pan_y=cy+(focus_y-cy)*detail
        xy=[]
        for x,y in verts:
            dx=x-pan_x;dy=y-pan_y
            rx=(dx*c-dy*sn)*scale*zoom
            ry=(dx*sn+dy*c)*scale*squash*zoom
            xy.append((int(round(ox+rx)),int(round(oy+ry))))
        frame=bytearray(PREVIEW_FRAME_BYTES)
        for v1,v2 in edges:
            x0,y0=xy[v1];x1,y1=xy[v2];line(frame,x0,y0,x1,y1)
        out+=frame
    assert len(out)==frames*PREVIEW_FRAME_BYTES
    return bytes(out)


# and random indirections from the AVR hot path.
SECTIONS=[
 ('vertices',4),('segs',12),('actor_block_bits',1),('ssectors',2),
 ('ss_sector',1),('ss_floor',1),('ss_ceil',1),('ss_mover_hurt',1),('ss_door',1),
 ('doors',3),('door_triggers',5),('door_use_groups',8),('door_walk_groups',8),
 ('door_shoot_groups',8),('lifts',3),('lift_triggers',9),('pickups',7),
 ('teleports',10),('switches',6),('dm_starts',5),('nodes',12),
 ('sector_door',1),('sector_lift',1),
]

def parse_support(sup:bytes):
    if sup[:4]!=b'DWS1':raise SystemExit('support is not DWS1')
    u16at=lambda o:struct.unpack_from('<H',sup,o)[0]
    s16at=lambda o:struct.unpack_from('<h',sup,o)[0]
    return dict(
        block_shift=sup[7],block_origin_x=s16at(8),block_origin_y=s16at(10),
        block_width=sup[12],block_height=sup[13],reject_ofs=u16at(14),reject_bytes=u16at(16),
        block_index_ofs=u16at(18),block_data_ofs=u16at(20),nav_offset_ofs=u16at(22),
        nav_edge_ofs=u16at(24),nav_exception_ofs=u16at(26))

def wad_map_spheres(wad:Path, map_name:str):
    """Return Doom sphere things (2013 Soulsphere, 83 Megasphere) for one map.

    The Jaguar Episode-1 source headers in this project predate sphere support,
    so their generated pickup arrays cannot retain those things.  The original
    Doom maps keep the same coordinate system; an optional reference WAD lets
    the episode pack recover only those omitted powerups without replacing the
    Jaguar geometry or any other things.
    """
    raw=wad.read_bytes()
    if len(raw)<12 or raw[:4] not in (b'IWAD',b'PWAD'):
        raise SystemExit(f'{wad}: not a WAD')
    count,dirof=struct.unpack_from('<II',raw,4)
    directory=[]
    for i in range(count):
        o=dirof+i*16
        if o+16>len(raw):raise SystemExit(f'{wad}: truncated directory')
        pos,size,name=struct.unpack_from('<II8s',raw,o)
        directory.append((name.rstrip(b'\0').decode('ascii','ignore'),pos,size))
    mi=next((i for i,e in enumerate(directory) if e[0].upper()==map_name.upper()),None)
    if mi is None:return []
    ti=next((i for i in range(mi+1,min(mi+12,len(directory))) if directory[i][0]=='THINGS'),None)
    if ti is None:return []
    _name,pos,size=directory[ti]
    if pos+size>len(raw) or size%10:raise SystemExit(f'{wad}:{map_name}: malformed THINGS')
    out=[]
    for o in range(pos,pos+size,10):
        x,y,angle,typ,flags=struct.unpack_from('<hhhhh',raw,o)
        if typ==2013:out.append((x,y,16))
        elif typ==83:out.append((x,y,17))
    return out

def native_find_subsector(nodes:bytes, root:int, x:int, y:int):
    nid=root
    guard=0
    while (nid&0x8000)==0:
        if guard>1024:raise SystemExit('BSP cycle while recovering spheres')
        guard+=1
        off=nid*12
        if off+12>len(nodes):raise SystemExit('bad BSP node while recovering spheres')
        nx,ny,dx,dy,c0,c1=struct.unpack_from('<hhhhHH',nodes,off)
        px=x-nx;py=y-ny
        side=0 if (dy*px-dx*py)>0 else 1
        nid=c1 if side else c0
    return nid&0x7fff

def recover_spheres(level, wad:Path, map_name:str):
    """Append only missing sphere pickups to a parsed native-hot level."""
    wanted=wad_map_spheres(wad,map_name)
    if not wanted:return 0
    raw=bytearray(level['data']['pickups'])
    existing=set()
    for o in range(0,len(raw),7):
        x,y,ss,kind=struct.unpack_from('<hhHB',raw,o)
        existing.add((x,y,kind))
    added=0
    for x,y,kind in wanted:
        if (x,y,kind) in existing:continue
        ss=native_find_subsector(level['data']['nodes'],level['meta']['bsp_root'],x,y)
        if ss>=level['meta']['ssector_count']:
            raise SystemExit(f'{map_name}: recovered sphere resolves to bad subsector {ss}')
        raw+=struct.pack('<hhHB',x,y,ss,kind)
        existing.add((x,y,kind));added+=1
    if added:
        level['data']['pickups']=bytes(raw)
        level['meta']['pickup_count']+=added
    return added

def parse_level(header:Path,support:Path,index:int):
    text=header.read_text();sup=support.read_bytes();sh=parse_support(sup)
    center_x=macro(text,'DOOM_MAP_CENTER_X');center_y=macro(text,'DOOM_MAP_CENTER_Y')
    prescale=macro(text,'DOOM_RUNTIME_PRESCALE')
    line_vertex_count=macro(text,'DOOM_LINE_VERTEX_COUNT')
    # Source compact geometry.
    src_vertices=rows(text,'doom_vertices',3)
    src_segs=rows(text,'doom_segs',4)
    src_ssectors=rows(text,'doom_ssectors',1)
    src_seg_states=rows(text,'doom_seg_states',2)
    ss_sector=[r[0]&255 for r in rows(text,'doom_ss_sector',1)]
    sector_profile=[r[0]&255 for r in rows(text,'doom_sector_profile_id',1)]
    ss_profiles=[(s8(r[0]),s8(r[1])) for r in rows(text,'doom_ss_profiles',2)]
    mover=[r[0]&255 for r in rows(text,'doom_ss_profile_mover',1)]
    dyn=macro(text,'DOOM_SS_DYNAMIC_PROFILE_COUNT')
    if macro(text,'DOOM_WIDE_DOORS'):
        door=[r[0]&255 for r in rows(text,'doom_ss_profile_door',1)]
    else:
        door=[v&0x0f for v in mover];mover=[v&0xf0 for v in mover]
    def mov(pi):return mover[pi] if pi<dyn else 0
    def dor(pi):return door[pi] if pi<dyn else 0
    direct_ss_lift = [r[0]&255 for r in rows(text,'doom_ss_lift',1)] if find_arrays(text,'doom_ss_lift') else None
    direct_seg_front_lift = [r[0]&255 for r in rows(text,'doom_seg_front_lift',1)] if find_arrays(text,'doom_seg_front_lift') else None
    direct_seg_back_lift = [r[0]&255 for r in rows(text,'doom_seg_back_lift',1)] if find_arrays(text,'doom_seg_back_lift') else None
    direct_sector_lift = [r[0]&255 for r in rows(text,'doom_sector_lift_direct',1)] if find_arrays(text,'doom_sector_lift_direct') else None

    d={}
    # Native relative vertices: one 4-byte burst, no sign10 unpack in renderer.

    # the legacy point20 +/-512 coordinate-span restriction.
    vb=bytearray();decoded_vertices=[]
    nva=find_arrays(text,'doom_vertices_native')
    if nva:
        vv=nums(nva[0][1])
        if len(vv)%2:raise SystemExit(f'{header}: native vertices malformed')
        for j in range(0,len(vv),2):
            x,y=int(vv[j]),int(vv[j+1]);decoded_vertices.append((x,y));vb+=struct.pack('<hh',x,y)
    else:
        for r in src_vertices:
            x,y=decode_packed_vertex(r);decoded_vertices.append((x,y));vb+=struct.pack('<hh',x,y)
    d['vertices']=bytes(vb)

    # Build seg->subsector ownership and keep compact 16-bit subsector range word.
    ssector_words=[r[0]&0xffff for r in src_ssectors]
    seg_ss=[None]*len(src_segs)
    for ss,p in enumerate(ssector_words):
        first=p&0x07ff;count=p>>11
        for si in range(first,first+count):
            if si>=len(seg_ss):raise SystemExit(f'{header}: subsector seg overflow')
            seg_ss[si]=ss
    if any(v is None for v in seg_ss):raise SystemExit(f'{header}: orphan seg')
    d['ssectors']=b''.join(struct.pack('<H',p) for p in ssector_words)

    # Direct per-subsector state removes sector->profile->state SPI chains.
    ss_floor=[];ss_ceil=[];ss_mov=[];ss_door=[]
    for ssi,sec in enumerate(ss_sector):
        pi=sector_profile[sec];ff,fc=ss_profiles[pi];legacy=mov(pi)
        ss_floor.append(ff);ss_ceil.append(fc);ss_door.append(dor(pi))
        # Native-hot repurposes the low seven bits as lift-id+1 while bit 7
        # remains the damaging-sector flag. This supports up to 127 lifts.
        lid=(direct_ss_lift[ssi] if direct_ss_lift is not None else ((legacy>>4)&7))
        ss_mov.append((legacy&0x80)|(lid&0x7f))
    d['ss_sector']=bytes(ss_sector)
    d['ss_floor']=bytes(v&255 for v in ss_floor)
    d['ss_ceil']=bytes(v&255 for v in ss_ceil)
    d['ss_mover_hurt']=bytes(ss_mov)
    d['ss_door']=bytes(ss_door)

    # Direct sector -> mover maps are primarily for bot planning. The compact
    # source omitted the sector ID from door/lift configs because it could be
    # recovered through profile tables; native-hot deliberately stores the
    # answer once so gameplay never has to reconstruct that chain. Values are
    # zero-based IDs, 0xff for no door/lift.
    sector_count=macro(text,'DOOM_SECTOR_COUNT')
    sector_door=[0xff]*sector_count
    sector_lift=(list(direct_sector_lift) if direct_sector_lift is not None else [0xff]*sector_count)
    for ss,sec in enumerate(ss_sector):
        did=ss_door[ss]
        if did:sector_door[sec]=(did-1)&255
        if direct_sector_lift is None:
            lid=ss_mov[ss]&0x7f
            if lid:sector_lift[sec]=(lid-1)&255
    d['sector_door']=bytes(sector_door)
    d['sector_lift']=bytes(sector_lift)

    # Native renderer segs carry both lift sides explicitly. 14 bytes is still
    # a single sequential SPI burst and removes the old 3-bit lift limit.
    sb=bytearray();seg_pairs=[]
    for si,r in enumerate(src_segs):
        v1,v2=decode_seg_pair(r);seg_pairs.append((v1,v2))
        sti=r[3]&255
        pi=src_seg_states[sti][0]&255;sf=src_seg_states[sti][1]&255
        ss=seg_ss[si];frontpi=sector_profile[ss_sector[ss]]
        ff,fc=ss_profiles[frontpi];bf,bc=ss_profiles[pi]
        fm=mov(frontpi);bm=mov(pi)
        fl=(direct_seg_front_lift[si] if direct_seg_front_lift is not None else ((fm>>4)&7))
        bl=(direct_seg_back_lift[si] if direct_seg_back_lift is not None else ((bm>>4)&7))
        flags=sf&0x0f
        if v1>=line_vertex_count:flags|=0x02
        if v2>=line_vertex_count:flags|=0x04
        sb+=struct.pack('<HHbbbbBBBBBB',v1,v2,ff,fc,bf,bc,flags,dor(frontpi),dor(pi),fl&255,bl&255,0)
    d['segs']=bytes(sb)

    d['actor_block_bits']=bytes((r[0]&255) for r in rows(text,'doom_actor_block_bits',1))

    # Trigger packed refs become explicit endpoints. This is cold data but it
    # removes the exception/seg-ref decoder and random seg endpoint reads.
    exc=[]
    for r in rows(text,'doom_trigger_line_exceptions',3):exc.append(decode_seg_pair(r))
    def resolve_ref(ref):
        ref&=0xffff
        if ref&0x0800:
            v1,v2=exc[ref&0x07ff]
        else:
            v1,v2=seg_pairs[ref&0x07ff]
            if ref&0x1000:v1,v2=v2,v1
        return v1,v2

    d['doors']=b''.join(struct.pack('<bbb',s8(a),s8(b),s8(c)) for a,b,c in rows(text,'doom_doors',3))
    b=bytearray()
    for ref,doorid in rows(text,'doom_door_triggers',2):
        v1,v2=resolve_ref(ref);b+=struct.pack('<HHB',v1,v2,doorid&255)
    d['door_triggers']=bytes(b)
    for src,dst in [('doom_door_use_groups','door_use_groups'),('doom_door_walk_groups','door_walk_groups'),('doom_door_shoot_groups','door_shoot_groups')]:
        b=bytearray()
        for ref,mask in rows(text,src,2):
            v1,v2=resolve_ref(ref);b+=struct.pack('<HHI',v1,v2,mask&0xffffffff)
        d[dst]=bytes(b)
    d['lifts']=b''.join(struct.pack('<bbB',s8(a),s8(b),c&255) for a,b,c in rows(text,'doom_lifts',3))
    b=bytearray()
    if find_arrays(text,'doom_native_lift_triggers'):
        for ref,mask,use in rows(text,'doom_native_lift_triggers',3):
            v1,v2=resolve_ref(ref);b+=struct.pack('<HHIB',v1,v2,mask&0xffffffff,use&1)
    else:
        for ref,fl in rows(text,'doom_lift_triggers',2):
            v1,v2=resolve_ref(ref);b+=struct.pack('<HHIB',v1,v2,fl&0x7f,1 if (fl&0x80) else 0)
    d['lift_triggers']=bytes(b)

    # Native pickups/teleports remove point20 unpacking from the gameplay path.

    # destinations are preserved rather than rejected by the legacy compact
    # 8-unit representation used only by standalone size builds.
    if find_arrays(text,'doom_pickups_native'):
        b=bytearray()
        for x,y,ss,kind in rows(text,'doom_pickups_native',4):
            b+=struct.pack('<hhHB',int(x),int(y),ss&0xffff,kind&255)
        d['pickups']=bytes(b)
    else:
        pickup_rows=rows(text,'doom_pickups',4);pickup_hi=[r[0]&255 for r in rows(text,'doom_pickup_ss_hi',1)]
        kind_hi_arr=find_arrays(text,'doom_pickup_kind_hi')
        pickup_kind_hi=(nums(kind_hi_arr[0][1]) if kind_hi_arr else [])
        b=bytearray()
        for i,r in enumerate(pickup_rows):
            xrel,yrel=decode_packed_vertex(r[:3]);x=center_x+xrel*prescale;y=center_y+yrel*prescale
            ss=(r[3]&255)|(((pickup_hi[i>>3]>>(i&7))&1)<<8);kind=(r[2]>>4)&15
            if pickup_kind_hi: kind|=((pickup_kind_hi[i>>2]>>((i&3)*2))&3)<<4
            b+=struct.pack('<hhHB',x,y,ss,kind)
        d['pickups']=bytes(b)
    b=bytearray()
    if find_arrays(text,'doom_teleports_native'):
        for v1,v2,x,y,ang,fl in rows(text,'doom_teleports_native',6):
            b+=struct.pack('<HHhhBB',v1&0xffff,v2&0xffff,int(x),int(y),ang&255,fl&255)
    else:
        for ref,b0,b1,b2,ang,fl in rows(text,'doom_teleports',6):
            v1,v2=resolve_ref(ref);xr,yr=decode_packed_vertex([b0,b1,b2]);x=center_x+xr*prescale;y=center_y+yr*prescale
            b+=struct.pack('<HHhhBB',v1,v2,x,y,ang&255,fl&255)
    d['teleports']=bytes(b)
    b=bytearray()
    for ref,ss in rows(text,'doom_switches',2):
        v1,v2=resolve_ref(ref);b+=struct.pack('<HHH',v1,v2,ss&0xffff)
    d['switches']=bytes(b)
    d['dm_starts']=b''.join(struct.pack('<hhB',s8(0)+int(x),s8(0)+int(y),a&255) for x,y,a in rows(text,'doom_dm_starts',3))

    # Native 12-byte nodes: direct children, no compact 9-bit leaf/node cap.

    # headers use the direct-fast packed child representation.
    nna=find_arrays(text,'doom_nodes_native')
    nb=bytearray()
    if nna:
        nv=nums(nna[0][1])
        if len(nv)%6:raise SystemExit(f'{header}: native nodes malformed')
        for j in range(0,len(nv),6):
            x,y,dx,dy,c0,c1=nv[j:j+6]
            nb+=struct.pack('<hhhhHH',int(x),int(y),int(dx),int(dy),c0&0xffff,c1&0xffff)
    else:
        na=find_arrays(text,'doom_nodes')
        if len(na)<2:raise SystemExit(f'{header}: expected direct doom_nodes array')
        nv=nums(na[1][1])
        if len(nv)%7:raise SystemExit(f'{header}: direct nodes malformed')
        dir8=macro(text,'DOOM_NODE_DIR8')
        for j in range(0,len(nv),7):
            x,y,dx,dy,c0,c1,c2=nv[j:j+7]
            if dir8:dx=s8(dx);dy=s8(dy)
            cp=(c0&255)|((c1&255)<<8)|((c2&255)<<16)
            nb+=struct.pack('<hhhhHH',x,y,dx,dy,decode_child10(cp&0x3ff),decode_child10((cp>>10)&0x3ff))
    d['nodes']=bytes(nb)

    meta=dict(index=index,center_x=center_x,center_y=center_y,spawn_x=macro(text,'DOOM_SPAWN_X'),spawn_y=macro(text,'DOOM_SPAWN_Y'),
      spawn_angle=macro(text,'DOOM_SPAWN_ANGLE'),line_vertex_count=line_vertex_count,vertex_count=macro(text,'DOOM_VERTEX_COUNT'),
      seg_count=macro(text,'DOOM_SEG_COUNT'),ssector_count=macro(text,'DOOM_SSECTOR_COUNT'),node_count=macro(text,'DOOM_NODE_COUNT'),bsp_root=macro(text,'DOOM_BSP_ROOT'),
      sector_count=macro(text,'DOOM_SECTOR_COUNT'),door_count=macro(text,'DOOM_DOOR_COUNT'),door_trigger_count=macro(text,'DOOM_DOOR_TRIGGER_COUNT'),
      door_use_group_count=macro(text,'DOOM_DOOR_USE_GROUP_COUNT'),door_walk_group_count=macro(text,'DOOM_DOOR_WALK_GROUP_COUNT'),door_shoot_group_count=macro(text,'DOOM_DOOR_SHOOT_GROUP_COUNT'),
      lift_count=macro(text,'DOOM_LIFT_COUNT'),lift_trigger_count=macro(text,'DOOM_LIFT_TRIGGER_COUNT'),pickup_count=macro(text,'DOOM_PICKUP_COUNT'),
      teleport_count=macro(text,'DOOM_TELEPORT_COUNT'),switch_count=macro(text,'DOOM_SWITCH_COUNT'),dm_start_count=macro(text,'DOOM_DM_START_COUNT'),
      actor_block_bytes=macro(text,'DOOM_ACTOR_BLOCK_BYTES'),door_stay_mask=macro(text,'DOOM_DOOR_STAY_MASK'),support_size=len(sup),**sh)
    return dict(header=header,support=sup,data=d,meta=meta)

def wad_lump(wad:Path, name:str):
    raw=wad.read_bytes()
    if len(raw)<12 or raw[:4] not in (b'IWAD',b'PWAD'):
        raise SystemExit(f'{wad}: not a WAD')
    count,dirof=struct.unpack_from('<II',raw,4)
    target=name.upper()
    for i in range(count):
        o=dirof+i*16
        if o+16>len(raw):raise SystemExit(f'{wad}: truncated directory')
        pos,size,nm=struct.unpack_from('<II8s',raw,o)
        nm=nm.rstrip(b'\0').decode('ascii','ignore').upper()
        if nm==target:
            if pos+size>len(raw):raise SystemExit(f'{wad}: truncated lump {name}')
            return raw[pos:pos+size]
    raise SystemExit(f'{wad}: missing lump {name}')

def wad_lump_optional(wad:Path|None,name:str):
    if wad is None:return None
    raw=wad.read_bytes()
    if len(raw)<12 or raw[:4] not in (b'IWAD',b'PWAD'):return None
    count,dirof=struct.unpack_from('<II',raw,4);target=name.upper()
    if dirof+count*16>len(raw):return None
    for i in range(count):
        o=dirof+i*16;pos,size,nm=struct.unpack_from('<II8s',raw,o)
        nm=nm.rstrip(b'\0').decode('ascii','ignore').upper()
        if nm==target and pos+size<=len(raw):return raw[pos:pos+size]
    return None

def mus_varlen(data:bytes,pos:int):
    value=0
    while True:
        if pos>=len(data):raise SystemExit('truncated MUS time value')
        b=data[pos];pos+=1;value=(value<<7)|(b&0x7f)
        if not (b&0x80):return value,pos

def music_patch_for_program(program:int):
    # Three cheap generic melodic timbres.  IDs follow the 13 gameplay SFX
    # patches in DoomSounds.c. Percussion uses patch/note 16 on noise channel.
    if program<32:return 13       # bass / low instruments
    if program<80:return 14       # general melodic / lead
    return 15                     # pad / bright family

def stream_tick(out:bytearray,delay:int):
    while delay>255:
        out+=bytes((0xdf,255));delay-=255
    if delay<=0:return
    if delay<=7:out.append(0xc3|((delay-1)<<2))
    else:out+=bytes((0xdf,delay))

def mus_to_stream(mus:bytes):
    """Convert Doom MUS directly to the stock Uzebox STREAM event format.

    The target has three melodic wave channels plus the noise channel. MUS
    melodic channels are dynamically assigned to 0..2 as notes become active;
    channel 15 percussion is mapped to noise patch 16. This deliberately omits
    pitch wheel/pan for the first low-overhead implementation. The stream loops.
    """
    if len(mus)<16 or mus[:4]!=b'MUS\x1a':raise SystemExit('bad Doom MUS lump')
    score_len,score_start=struct.unpack_from('<HH',mus,4)
    if score_start+score_len>len(mus):raise SystemExit('truncated Doom MUS score')
    data=mus[score_start:score_start+score_len]
    pos=0;out=bytearray((0xc1,)) # loop start
    volume=[100]*16;program=[0]*16
    chan_to_track={};track_to_chan=[None,None,None];track_age=[0,0,0];serial=0
    active_patch=[None,None,None]
    time_acc=0

    def allocate(ch):
        nonlocal serial
        if ch in chan_to_track:return chan_to_track[ch]
        try:t=track_to_chan.index(None)
        except ValueError:t=min(range(3),key=lambda q:track_age[q])
        old=track_to_chan[t]
        if old is not None:chan_to_track.pop(old,None)
        track_to_chan[t]=ch;chan_to_track[ch]=t;serial+=1;track_age[t]=serial
        patch=music_patch_for_program(program[ch])
        if active_patch[t]!=patch:out.extend((0xa0|t,patch));active_patch[t]=patch
        return t

    while pos<len(data):
        ev=data[pos];pos+=1;etype=(ev>>4)&7;ch=ev&15;last=ev&0x80
        if etype==0: # release note: zero-volume retrigger silences the voice
            if pos>=len(data):raise SystemExit('truncated MUS release')
            rel_note=data[pos]&0x7f;pos+=1
            if ch!=15 and ch in chan_to_track:
                t=chan_to_track.pop(ch)
                out.extend(((t<<5),rel_note))
                track_to_chan[t]=None
        elif etype==1: # play note
            if pos>=len(data):raise SystemExit('truncated MUS note')
            note=data[pos];pos+=1
            if note&0x80:
                note&=0x7f
                if pos>=len(data):raise SystemExit('truncated MUS note volume')
                volume[ch]=data[pos]&0x7f;pos+=1
            if ch==15:
                t=3;note=16 # dedicated compact noise/drum PatchStruct index
            else:
                t=allocate(ch);serial+=1;track_age[t]=serial
                patch=music_patch_for_program(program[ch])
                if active_patch[t]!=patch:out.extend((0xa0|t,patch));active_patch[t]=patch
            vol6=min(63,(volume[ch]*2)>>2)
            out.extend(((t<<5)|(vol6&31),(note&0x7f)|((vol6&32)<<2)))
        elif etype==2: # pitch wheel -- omitted in first low-cost player
            if pos>=len(data):raise SystemExit('truncated MUS pitch')
            pos+=1
        elif etype==3: # system event
            if pos>=len(data):raise SystemExit('truncated MUS system event')
            pos+=1
        elif etype==4: # controller / program
            if pos+2>len(data):raise SystemExit('truncated MUS controller')
            ctl,val=data[pos],data[pos+1];pos+=2
            if ctl==0:
                program[ch]=val&0x7f
                if ch in chan_to_track:
                    t=chan_to_track[ch];patch=music_patch_for_program(program[ch])
                    if active_patch[t]!=patch:out.extend((0xa0|t,patch));active_patch[t]=patch
            elif ctl==3: # MUS main volume controller; baked into following Note-On volume
                volume[ch]=val&0x7f
        elif etype==6: # score end
            out.append(0xc0) # loop end
            break
        else:
            raise SystemExit(f'unsupported MUS event type {etype}')

        if last:
            dt,pos=mus_varlen(data,pos)
            # Doom MUS ticks are 140 Hz. Preserve fractional conversion error
            # while scheduling the Uzebox 60 Hz STREAM tick markers.
            time_acc+=dt*60
            frames=time_acc//140;time_acc%=140
            stream_tick(out,frames)
    if not out or out[-1]!=0xc0:out.append(0xc0)
    return bytes(out)


def midi_varlen(data:bytes,pos:int):
    value=0
    while True:
        if pos>=len(data): raise SystemExit('truncated MIDI varlen')
        b=data[pos];pos+=1;value=(value<<7)|(b&0x7f)
        if not (b&0x80): return value,pos

def midi_track_events(track:bytes,track_no:int):
    pos=0;tick=0;running=None;order=0;out=[]
    while pos<len(track):
        dt,pos=midi_varlen(track,pos);tick+=dt
        if pos>=len(track):break
        status=track[pos]
        if status<0x80:
            if running is None: raise SystemExit('MIDI running status without status')
            status=running
        else:
            pos+=1
            if status<0xf0: running=status
        if status==0xff:
            running=None
            if pos>=len(track):raise SystemExit('truncated MIDI meta')
            typ=track[pos];pos+=1;ln,pos=midi_varlen(track,pos)
            if pos+ln>len(track):raise SystemExit('truncated MIDI meta payload')
            payload=track[pos:pos+ln];pos+=ln
            if typ==0x51 and ln==3:
                tempo=(payload[0]<<16)|(payload[1]<<8)|payload[2]
                out.append((tick,track_no,order,'tempo',tempo,0,0));order+=1
            if typ==0x2f:break
            continue
        if status in (0xf0,0xf7):
            running=None;ln,pos=midi_varlen(track,pos);pos+=ln
            if pos>len(track):raise SystemExit('truncated MIDI sysex')
            continue
        hi=status&0xf0;ch=status&15
        need=1 if hi in (0xc0,0xd0) else 2
        vals=[]
        for _ in range(need):
            if pos>=len(track):raise SystemExit('truncated MIDI channel event')
            vals.append(track[pos]);pos+=1
        if hi==0x90:
            kind='on' if vals[1] else 'off';out.append((tick,track_no,order,kind,ch,vals[0]&127,vals[1]&127));order+=1
        elif hi==0x80:
            out.append((tick,track_no,order,'off',ch,vals[0]&127,vals[1]&127));order+=1
        elif hi==0xc0:
            out.append((tick,track_no,order,'program',ch,vals[0]&127,0));order+=1
        elif hi==0xb0:
            out.append((tick,track_no,order,'cc',ch,vals[0]&127,vals[1]&127));order+=1
        # pitch bend, pressure etc. are intentionally ignored.
    return out

def midi_to_stream(mid:bytes):
    """Convert a Standard MIDI file to the same compact 4-channel STREAM used
    for Doom MUS. Type 0 and Type 1 are accepted; Type-1 tracks are merged by
    absolute tick. Tempo changes are honored. This is intentionally a low-cost
    Uzebox reduction: three melodic voices plus noise percussion, no pitch bend.
    """
    if len(mid)<14 or mid[:4]!=b'MThd':raise SystemExit('bad MIDI lump')
    hlen=struct.unpack_from('>I',mid,4)[0]
    if hlen<6 or 8+hlen>len(mid):raise SystemExit('bad MIDI header')
    fmt,ntrks,division=struct.unpack_from('>HHH',mid,8)
    if fmt not in (0,1) or not ntrks:raise SystemExit(f'unsupported MIDI format {fmt}')
    if division&0x8000:raise SystemExit('SMPTE MIDI timing is unsupported')
    pos=8+hlen;events=[]
    for ti in range(ntrks):
        if pos+8>len(mid) or mid[pos:pos+4]!=b'MTrk':raise SystemExit('missing MIDI track')
        ln=struct.unpack_from('>I',mid,pos+4)[0];pos+=8
        if pos+ln>len(mid):raise SystemExit('truncated MIDI track')
        events.extend(midi_track_events(mid[pos:pos+ln],ti));pos+=ln
    events.sort(key=lambda e:(e[0],e[1],e[2]))
    out=bytearray((0xc1,));volume=[100]*16;program=[0]*16
    chan_to_track={};track_to_chan=[None,None,None];track_age=[0,0,0];serial=0;active_note=[None]*16
    active_patch=[None,None,None]
    def allocate(ch):
        nonlocal serial
        if ch in chan_to_track:return chan_to_track[ch]
        try:t=track_to_chan.index(None)
        except ValueError:t=min(range(3),key=lambda q:track_age[q])
        old=track_to_chan[t]
        if old is not None:chan_to_track.pop(old,None);active_note[old]=None
        track_to_chan[t]=ch;chan_to_track[ch]=t;serial+=1;track_age[t]=serial
        patch=music_patch_for_program(program[ch])
        if active_patch[t]!=patch:out.extend((0xa0|t,patch));active_patch[t]=patch
        return t
    # Group events by absolute tick so timing markers follow all simultaneous events.
    groups=[];i=0
    while i<len(events):
        tick=events[i][0];j=i+1
        while j<len(events) and events[j][0]==tick:j+=1
        groups.append((tick,events[i:j]));i=j
    tempo=500000;time_num=0;den=division*1000000
    for gi,(tick,group) in enumerate(groups):
        for _tick,_tr,_ord,kind,a,b,c in group:
            if kind=='tempo': tempo=a;continue
            ch=a
            if kind=='program':
                program[ch]=b
                if ch in chan_to_track:
                    t=chan_to_track[ch];patch=music_patch_for_program(program[ch])
                    if active_patch[t]!=patch:out.extend((0xa0|t,patch));active_patch[t]=patch
            elif kind=='cc':
                ctl,val=b,c
                if ctl==7: # baked into following Note-On velocity
                    volume[ch]=val
            elif kind=='on':
                note,vel=b,c
                if ch==9:
                    t=3;note=16
                else:
                    t=allocate(ch);serial+=1;track_age[t]=serial;active_note[ch]=note
                    patch=music_patch_for_program(program[ch])
                    if active_patch[t]!=patch:out.extend((0xa0|t,patch));active_patch[t]=patch
                vol=(vel*volume[ch]+63)//127;vol6=min(63,(vol*2)>>2)
                out.extend(((t<<5)|(vol6&31),(note&0x7f)|((vol6&32)<<2)))
            elif kind=='off':
                note=b
                if ch!=9 and ch in chan_to_track and (active_note[ch] is None or active_note[ch]==note):
                    t=chan_to_track.pop(ch);out.extend(((t<<5),note&0x7f));track_to_chan[t]=None;active_note[ch]=None
        if gi+1<len(groups):
            ntick=groups[gi+1][0];dt=ntick-tick
            time_num+=dt*tempo*60
            frames=time_num//den;time_num%=den
            stream_tick(out,frames)
    out.append(0xc0)
    return bytes(out)

def score_to_stream(raw:bytes):
    if raw.startswith(b'MUS\x1a'):return mus_to_stream(raw)
    if raw.startswith(b'MThd'):return midi_to_stream(raw)
    raise SystemExit('unsupported music lump format')

def extract_math(header_text):
    out=[]
    for nm in ('doom_sin_q','doom_recip_near16','doom_recip_mid8','doom_recip_far'):
        m=re.search(r'static\s+const\s+[^;=]+?\s+'+nm+r'\s*\[[^\]]*\]\s*PROGMEM\s*=\s*\{',header_text,re.S)
        if not m:raise SystemExit(f'missing math {nm}')
        brace=m.end()-1;depth=0;i=brace
        while i<len(header_text):
            if header_text[i]=='{':depth+=1
            elif header_text[i]=='}':
                depth-=1
                if depth==0:
                    semi=header_text.find(';',i);out.append(header_text[m.start():semi+1]);break
            i+=1
    return '\n'.join(out)

DOOM2_MUSIC = [
 'D_RUNNIN','D_STALKS','D_COUNTD','D_BETWEE','D_DOOM','D_THE_DA','D_SHAWN','D_DDTBLU',
 'D_IN_CIT','D_DEAD','D_STLKS2','D_THEDA2','D_DOOM2','D_DDTBL2','D_RUNNI2','D_DEAD2',
 'D_STLKS3','D_ROMERO','D_SHAWN2','D_MESSAG','D_COUNT2','D_DDTBL3','D_AMPIE','D_THEDA3',
 'D_ADRIAN','D_MESSG2','D_ROMER2','D_TENSE','D_SHAWN3','D_OPENIN','D_EVIL','D_ULTIMA']

# Ultimate Doom Episode 4 reuses music lumps from Episodes 1-3. This is the
# vanilla S_Start() mapping (there are no D_E4M1..D_E4M9 lumps in the IWAD).
DOOM_E4_MUSIC = ['E3M4','E3M2','E3M3','E1M5','E2M7','E2M4','E2M6','E2M5','E1M9']

def music_for_code(code:str, family:str, doom1:Path|None, doom2:Path|None, freedm:Path|None, pwads:dict[str,Path|None]):
    u=code.upper(); family=family.lower()
    if family=='doom1':
        if doom1 is None:return bytes((0xc1,0xc0))
        e=int(u[1]); m=int(u[3]);lump_code=DOOM_E4_MUSIC[m-1] if e==4 else u
        return score_to_stream(wad_lump(doom1,'D_'+lump_code))
    n=int(u[3:])
    if family=='doom2':
        if doom2 is None:return bytes((0xc1,0xc0))
        return score_to_stream(wad_lump(doom2,DOOM2_MUSIC[n-1]))
    if family=='freedm':
        if freedm is None:return bytes((0xc1,0xc0))
        raw=wad_lump_optional(freedm,DOOM2_MUSIC[n-1])
        return score_to_stream(raw) if raw is not None else bytes((0xc1,0xc0))
    # Doom-II-format PWADs normally replace the standard D_* music lump for
    # their map. Prefer that custom score when present; otherwise use the
    # commercial Doom-II track so every imported arena still has music.
    wad=pwads.get(family);lump=DOOM2_MUSIC[n-1]
    raw=wad_lump_optional(wad,lump)
    if raw is not None and not (raw.startswith(b'MUS\x1a') or raw.startswith(b'MThd')):raw=None
    if raw is None:raw=wad_lump_optional(doom2,lump)
    return score_to_stream(raw) if raw is not None else bytes((0xc1,0xc0))

FAMILY_IDS={
    'doom1':0,'doom2':1,'freedm':2,'gothicdm':3,'dwango5':4,'dwango6':5,
    'pgraw':6,'tntblood':7,'requiem':8,
}

def level_code_byte(code:str,family:str):
    u=code.upper();family=family.lower()
    if family=='doom1':
        e,m=u[1:].split('M',1);return ((int(e)&7)<<4)|(int(m)&15)
    return int(u[3:])&0xff

def family_starts(families:list[str]):
    if not families:return [0]
    starts=[0];last=families[0]
    for i,f in enumerate(families[1:],1):
        if f!=last:starts.append(i);last=f
    starts.append(len(families));return starts

def family_order(families:list[str]):
    out=[]
    for f in families:
        if not out or out[-1]!=f:out.append(f)
    return out

def family_id(families:list[str],name:str):
    order=family_order(families)
    return order.index(name) if name in order else 255

def main():
    ap=argparse.ArgumentParser()
    ap.add_argument('--headers',nargs='+',required=True,type=Path)
    ap.add_argument('--supports',nargs='+',required=True,type=Path)
    ap.add_argument('--map-codes',nargs='+',required=True)
    ap.add_argument('--doom1-wad',type=Path,default=None)
    ap.add_argument('--doom2-wad',type=Path,default=None)
    ap.add_argument('--freedm-wad',type=Path,default=None)
    ap.add_argument('--gothicdm-wad',type=Path,default=None)
    ap.add_argument('--dwango5-wad',type=Path,default=None)
    ap.add_argument('--dwango6-wad',type=Path,default=None)
    ap.add_argument('--pgraw-wad',type=Path,default=None)
    ap.add_argument('--requiem-wad',type=Path,default=None)
    ap.add_argument('--tntblood-wad',type=Path,default=None)
    ap.add_argument('--families',nargs='+',required=True)
    ap.add_argument('--recover-spheres-wad',type=Path,default=None)
    ap.add_argument('--output-bin',required=True,type=Path)
    ap.add_argument('--output-header',required=True,type=Path)
    a=ap.parse_args()
    if not (len(a.headers)==len(a.supports)==len(a.map_codes)==len(a.families)):
        raise SystemExit('headers/supports/map-codes/families counts differ')
    if not a.headers:raise SystemExit('empty map catalog')
    levels=[parse_level(h,s,i) for i,(h,s) in enumerate(zip(a.headers,a.supports))]
    sphere_wad=a.recover_spheres_wad or a.doom1_wad
    if sphere_wad:
        for code,family,l in zip(a.map_codes,a.families,levels):
            if family=='doom1' and code.upper().startswith('E'):
                n=recover_spheres(l,sphere_wad,code)
                if n:print(f' recovered {code}: {n} sphere pickup(s)')
    pwads={'gothicdm':a.gothicdm_wad,'dwango5':a.dwango5_wad,'dwango6':a.dwango6_wad,
           'pgraw':a.pgraw_wad,'requiem':a.requiem_wad,'tntblood':a.tntblood_wad}
    music=[]
    for code,family in zip(a.map_codes,a.families):
        st=music_for_code(code,family,a.doom1_wad,a.doom2_wad,a.freedm_wad,pwads)
        music.append(st);print(f' music {family}:{code}: {len(st)} STREAM bytes')
    previews=[make_level_preview(l) for l in levels]
    support_slot=align(max(len(l['support']) for l in levels),16);meta_ofs=support_slot;meta_size=80;cur=align(meta_ofs+meta_size,16);layout={}
    for name,_ in SECTIONS:
        mx=max(len(l['data'][name]) for l in levels);layout[name]=(cur,mx);cur=align(cur+mx,2)
    image_size=align(cur,512)
    # The selected native image is followed by the runtime puff/projectile arena in
    # the same 64K SPI bank.  The AVR source has an exact compile-time end-of-bank
    # assertion; keep a conservative 1K generator guard without throwing away

    if image_size+1024>65536:raise SystemExit(f'not enough SPI scratch after {image_size}')
    music_header=0
    music_slot=align(max(len(x) for x in music),512)
    if music_slot>65536:raise SystemExit(f'music slot exceeds SPI bank: {music_slot}')
    preview_slot=align(PREVIEW_BYTES,512)
    if music_slot+preview_slot>65536:raise SystemExit(f'music + preview cache exceed SPI bank: {music_slot+preview_slot}')
    slot_size=image_size+music_slot
    preview_table_ofs=slot_size*len(levels)

    def meta_blob(m,music_length):
        b=bytearray(meta_size);struct.pack_into('<4sBB',b,0,b'DML2',2,m['index'])
        struct.pack_into('<hhhhB',b,6,m['center_x'],m['center_y'],m['spawn_x'],m['spawn_y'],m['spawn_angle']&255)
        struct.pack_into('<HHHHHH',b,15,m['line_vertex_count'],m['vertex_count'],m['seg_count'],m['ssector_count'],m['node_count'],m['bsp_root'])
        vals=['sector_count','door_count','door_trigger_count','door_use_group_count','door_walk_group_count','door_shoot_group_count','lift_count','lift_trigger_count','pickup_count','teleport_count','switch_count','dm_start_count']
        for j,k in enumerate(vals):b[27+j]=m[k]&255
        struct.pack_into('<H',b,39,m['actor_block_bytes']);struct.pack_into('<I',b,41,m['door_stay_mask']&0xffffffff);struct.pack_into('<H',b,45,m['support_size'])
        struct.pack_into('<HHHHHHH',b,47,m['reject_ofs'],m['reject_bytes'],m['block_index_ofs'],m['block_data_ofs'],m['nav_offset_ofs'],m['nav_edge_ofs'],m['nav_exception_ofs'])
        struct.pack_into('<hhBBB',b,61,m['block_origin_x'],m['block_origin_y'],m['block_shift'],m['block_width'],m['block_height'])
        struct.pack_into('<H',b,68,music_length)
        return bytes(b)

    # Fixed map+music slots precede the separate preview-animation table.
    # Title browsing uses preview offsets independently of gameplay load offsets.
    bundle=bytearray()
    for li,l in enumerate(levels):
        img=bytearray(image_size);img[:len(l['support'])]=l['support'];img[meta_ofs:meta_ofs+meta_size]=meta_blob(l['meta'],len(music[li]))
        for name,_ in SECTIONS:
            ofs,_mx=layout[name];raw=l['data'][name];img[ofs:ofs+len(raw)]=raw
        m=bytearray(music_slot);m[:len(music[li])]=music[li]
        bundle+=img+m
    assert len(bundle)==preview_table_ofs
    for pvraw in previews:
        pv=bytearray(preview_slot);pv[:len(pvraw)]=pvraw;bundle+=pv
    a.output_bin.parent.mkdir(parents=True,exist_ok=True);a.output_bin.write_bytes(bundle)

    maxmeta={k:max(l['meta'][k] for l in levels) for k in levels[0]['meta'] if isinstance(levels[0]['meta'][k],int)};math=extract_math(a.headers[0].read_text())
    ofs=lambda n:layout[n][0]
    h=f'''/* AUTO-GENERATED native-hot Doom/PWAD map catalog + music + rotating preview SPI layout. */
#ifndef DOOM_EPISODE_MAP_H
#define DOOM_EPISODE_MAP_H
#include <avr/pgmspace.h>
#include <stdint.h>
#define DOOM_MULTI_LEVEL 1
#define DOOM_EPISODE_NATIVE_HOT 1
#define DOOM_COMPACT_MAP 1
#define DOOM_EXTERNAL_MAP_AVAILABLE 1
#define DOOM_SUPPORT_AVAILABLE 1
#define DOOM_RUNTIME_PRESCALE 8
#define DOOM_LEVEL_COUNT {len(levels)}u
#define DOOM_LEVEL_FAMILY_COUNT {len(family_order(a.families))}u
#define DOOM_LEVEL_FAMILY_DOOM1 {family_id(a.families,'doom1')}u
#define DOOM_LEVEL_FAMILY_DOOM2 {family_id(a.families,'doom2')}u
#define DOOM_LEVEL_FAMILY_FREEDM {family_id(a.families,'freedm')}u
#define DOOM_LEVEL_FAMILY_GOTHICDM {family_id(a.families,'gothicdm')}u
#define DOOM_LEVEL_FAMILY_DWANGO5 {family_id(a.families,'dwango5')}u
#define DOOM_LEVEL_FAMILY_DWANGO6 {family_id(a.families,'dwango6')}u
#define DOOM_LEVEL_FAMILY_PGRAW {family_id(a.families,'pgraw')}u
#define DOOM_LEVEL_FAMILY_TNTBLOOD {family_id(a.families,'tntblood')}u
#define DOOM_LEVEL_FAMILY_REQUIEM {family_id(a.families,'requiem')}u
#define DOOM_LEVEL_IMAGE_BYTES {image_size}u
#define DOOM_LEVEL_IMAGE_SECTORS {image_size//512}u
#define DOOM_MUSIC_SPI_BANK 1u
#define DOOM_MUSIC_STREAM_OFS {music_header}u
#define DOOM_MUSIC_SLOT_BYTES {music_slot}u
#define DOOM_MUSIC_SLOT_SECTORS {music_slot//512}u
#define DOOM_PREVIEW_SPI_BANK 1u
#define DOOM_PREVIEW_SPI_OFS {music_slot}u
#define DOOM_PREVIEW_W {PREVIEW_W}u
#define DOOM_PREVIEW_H {PREVIEW_H}u
#define DOOM_PREVIEW_FRAMES {PREVIEW_FRAMES}u
#define DOOM_PREVIEW_FRAME_BYTES {PREVIEW_FRAME_BYTES}u
#define DOOM_PREVIEW_BYTES {PREVIEW_BYTES}u
#define DOOM_PREVIEW_SLOT_BYTES {preview_slot}u
#define DOOM_PREVIEW_SLOT_SECTORS {preview_slot//512}u
#define DOOM_PREVIEW_TABLE_OFS {preview_table_ofs}UL
#define DOOM_LEVEL_SLOT_BYTES {slot_size}u
#define DOOM_LEVEL_SLOT_SECTORS {slot_size//512}u
#define DOOM_LEVEL_META_OFS {meta_ofs}u
#define DOOM_SUPPORT_UZE_FILENAME "DOOM.UZE"
#define DOOM_EXT_VBASE 0x2000u
#define DOOM_EXTERNAL_MAP_OFS 0u
#define DOOM_EXTERNAL_MAP_BYTES {image_size}u
#define DOOM_EXTERNAL_MAP_SUPPORT_SIZE {image_size}u
#define DOOM_VERTEX_NIBBLE_PACKED 0
#define DOOM_DERIVE_NOVT 0
#define DOOM_SS_PROFILED 0
#define DOOM_SS_SECTOR_PROFILED 0
#define DOOM_MOVER_SECTOR_DERIVED 0
#define DOOM_COLLISION_SEGREF_PACKED 1
#define DOOM_COLLISION_NIBBLE_PACKED 0
#define DOOM_COLLISION_DELTA_PACKED 0
#define DOOM_COLLISION_PAIR_PACKED 0
#define DOOM_COLLISION_QUAD_PACKED 0
#define DOOM_SSECTOR_COUNT_PACKED 0
#define DOOM_SSECTOR_CHECKPOINT_SHIFT 4
#define DOOM_NAV_SEGREF_PACKED 1
#define DOOM_NAV_REF_NIBBLE_PACKED 1
#define DOOM_NAV_OFFSET_PACKED 1
#define DOOM_NAV_DEGREE_PACKED 0
#define DOOM_NAV_CHECKPOINT_SHIFT 3
#define DOOM_NAV_OFFSET_HI 0
#define DOOM_TRIGGER_SEGREF_PACKED 0
#define DOOM_TELEPORT_POINT_PACKED 0
#define DOOM_PICKUP_PACKED 0
#define DOOM_PICKUP_NIBBLE_PACKED 0
#define DOOM_COMPACT_SIN_Q 1
#define DOOM_SPLIT_RECIP_NEAR 1
#define DOOM_SS_META_SPARSE 0
#define DOOM_WIDE_DOORS 1
#define DOOM_SEG_PROFILE_SHARED 0
#define DOOM_SEG_STATE_PROFILED 0
#define DOOM_SEG_STATE_NIBBLE_PACKED 0
#define DOOM_SEG_STATE_HI3_PACKED 0
#define DOOM_NODE_DIR8 0
#define DOOM_NODE_DIR_PROFILED 0
#define DOOM_NODE_VREF_PACKED 0
#define DOOM_NODE_DIR_NIBBLE_PACKED 0
#define DOOM_NODE_DIR_SPARSE_WIDE 0
#define DOOM_NODE_DIR_WIDE_SENTINEL 0
#define DOOM_SEG_STATE_COUNT 0u
#define DOOM_SS_PROFILE_COUNT 0u
#define DOOM_SS_DYNAMIC_PROFILE_COUNT 0u
#define DOOM_SKY_SPECIAL_DEFAULT 0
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
#define DOOM_PICKUP_SOULSPHERE 16u
#define DOOM_PICKUP_MEGASPHERE 17u
#define DOOM_PICKUP_KIND_EXTENDED 1
#define DOOM_VERTEX_COUNT_MAX {maxmeta['vertex_count']}u
#define DOOM_SEG_COUNT_MAX {maxmeta['seg_count']}u
#define DOOM_SSECTOR_COUNT_MAX {maxmeta['ssector_count']}u
#define DOOM_NODE_COUNT_MAX {maxmeta['node_count']}u
#define DOOM_SECTOR_COUNT_MAX {maxmeta['sector_count']}u
#define DOOM_DOOR_STORAGE_COUNT {maxmeta['door_count']}u
#define DOOM_LIFT_STORAGE_COUNT {maxmeta['lift_count']}u
#define DOOM_PICKUP_STORAGE_COUNT {maxmeta['pickup_count']}u
#define DOOM_TELEPORT_COUNT_MAX {maxmeta['teleport_count']}u
#define DOOM_ACTOR_BLOCK_BYTES_MAX {maxmeta['actor_block_bytes']}u

typedef struct __attribute__((packed)) {{ int16_t x,y; }} DoomVertex;
typedef struct __attribute__((packed)) {{ uint16_t v1,v2; int8_t ff,fc,bf,bc; uint8_t flags,front_door,back_door,front_lift,back_lift,pad; }} DoomSeg;
typedef uint16_t DoomSubsector;
typedef uint16_t DoomCollisionEdge;
typedef struct __attribute__((packed)) {{ int8_t floor,closed,opened; }} DoomDoorConfig;
typedef struct __attribute__((packed)) {{ uint16_t v1,v2; uint8_t door; }} DoomDoorTrigger;
typedef struct __attribute__((packed)) {{ uint16_t v1,v2; uint32_t mask; }} DoomDoorGroupTrigger;
typedef struct __attribute__((packed)) {{ int8_t top,bottom; uint8_t flags; }} DoomLiftConfig;
typedef struct __attribute__((packed)) {{ uint16_t v1,v2; uint32_t mask; uint8_t use; }} DoomLiftTrigger;
typedef struct __attribute__((packed)) {{ int16_t x,y; uint16_t ss; uint8_t kind; }} DoomPickup;
typedef struct __attribute__((packed)) {{ uint16_t v1,v2; int16_t x,y; uint8_t angle,flags; }} DoomTeleportTrigger;
typedef struct __attribute__((packed)) {{ uint16_t v1,v2,ss; }} DoomSwitchMarker;
typedef struct __attribute__((packed)) {{ uint8_t neighbour,reflo; }} DoomNavEdge;
typedef struct __attribute__((packed)) {{ int16_t x,y; uint8_t angle; }} DoomDeathmatchStart;
typedef struct __attribute__((packed)) {{ int16_t x,y,dx,dy; uint16_t child0,child1; }} DoomNode;
typedef struct __attribute__((packed)) {{
 uint8_t magic[4],version,index; int16_t center_x,center_y,spawn_x,spawn_y; uint8_t spawn_angle;
 uint16_t line_vertex_count,vertex_count,seg_count,ssector_count,node_count,bsp_root;
 uint8_t sector_count,door_count,door_trigger_count,door_use_group_count,door_walk_group_count,door_shoot_group_count;
 uint8_t lift_count,lift_trigger_count,pickup_count,teleport_count,switch_count,dm_start_count;
 uint16_t actor_block_bytes; uint32_t door_stay_mask; uint16_t support_size;
 uint16_t reject_ofs,reject_bytes,block_index_ofs,block_data_ofs,nav_offset_ofs,nav_edge_ofs,nav_exception_ofs;
 int16_t block_origin_x,block_origin_y; uint8_t block_shift,block_width,block_height; uint16_t music_length;
}} DoomLevelMeta;
extern DoomLevelMeta doom_meta;
/* A few counts also occur inside legacy #if expressions. A struct-member
 * expression is not legal there, so expose only those counts through tiny
 * scalar mirrors. In normal C they still contain the selected level's value. */
extern uint16_t doom_level_ssector_count,doom_level_node_count,doom_level_actor_block_bytes;
extern uint8_t doom_level_door_count,doom_level_door_trigger_count,doom_level_door_use_group_count;
extern uint8_t doom_level_door_walk_group_count,doom_level_door_shoot_group_count;
extern uint8_t doom_level_lift_count,doom_level_lift_trigger_count,doom_level_pickup_count;
extern uint8_t doom_level_teleport_count,doom_level_switch_count;
#define DOOM_MAP_CENTER_X doom_meta.center_x
#define DOOM_MAP_CENTER_Y doom_meta.center_y
#define DOOM_SPAWN_X doom_meta.spawn_x
#define DOOM_SPAWN_Y doom_meta.spawn_y
#define DOOM_SPAWN_ANGLE doom_meta.spawn_angle
#define DOOM_LINE_VERTEX_COUNT doom_meta.line_vertex_count
#define DOOM_VERTEX_COUNT doom_meta.vertex_count
#define DOOM_SEG_COUNT doom_meta.seg_count
#define DOOM_SSECTOR_COUNT doom_level_ssector_count
#define DOOM_NODE_COUNT doom_level_node_count
#define DOOM_BSP_ROOT doom_meta.bsp_root
#define DOOM_SECTOR_COUNT doom_meta.sector_count
#define DOOM_DOOR_COUNT doom_level_door_count
#define DOOM_DOOR_TRIGGER_COUNT doom_level_door_trigger_count
#define DOOM_DOOR_USE_GROUP_COUNT doom_level_door_use_group_count
#define DOOM_DOOR_WALK_GROUP_COUNT doom_level_door_walk_group_count
#define DOOM_DOOR_SHOOT_GROUP_COUNT doom_level_door_shoot_group_count
#define DOOM_DOOR_STAY_MASK doom_meta.door_stay_mask
#define DOOM_LIFT_COUNT doom_level_lift_count
#define DOOM_LIFT_TRIGGER_COUNT doom_level_lift_trigger_count
#define DOOM_PICKUP_COUNT doom_level_pickup_count
#define DOOM_TELEPORT_COUNT doom_level_teleport_count
#define DOOM_SWITCH_COUNT doom_level_switch_count
#define DOOM_DM_START_COUNT doom_meta.dm_start_count
#define DOOM_ACTOR_BLOCK_BYTES doom_level_actor_block_bytes
#define DOOM_SUPPORT_REJECT_OFS doom_meta.reject_ofs
#define DOOM_SUPPORT_REJECT_BYTES doom_meta.reject_bytes
#define DOOM_SUPPORT_BLOCK_SHIFT doom_meta.block_shift
#define DOOM_SUPPORT_BLOCK_ORIGIN_X doom_meta.block_origin_x
#define DOOM_SUPPORT_BLOCK_ORIGIN_Y doom_meta.block_origin_y
#define DOOM_SUPPORT_BLOCK_WIDTH doom_meta.block_width
#define DOOM_SUPPORT_BLOCK_HEIGHT doom_meta.block_height
#define DOOM_SUPPORT_BLOCK_INDEX_OFS doom_meta.block_index_ofs
#define DOOM_SUPPORT_BLOCK_DATA_OFS doom_meta.block_data_ofs
#define DOOM_SUPPORT_NAV_OFFSET_OFS doom_meta.nav_offset_ofs
#define DOOM_SUPPORT_NAV_EDGE_OFS doom_meta.nav_edge_ofs
#define DOOM_SUPPORT_NAV_EXCEPTION_OFS doom_meta.nav_exception_ofs

#define DOOM_EXT_VERTICES_OFS {ofs('vertices')}u
#define DOOM_EXT_SEGS_OFS {ofs('segs')}u
#define DOOM_EXT_ACTOR_BLOCK_BITS_OFS {ofs('actor_block_bits')}u
#define DOOM_EXT_SSECTORS_OFS {ofs('ssectors')}u
#define DOOM_EXT_SS_SECTOR_OFS {ofs('ss_sector')}u
#define DOOM_EXT_SS_FLOOR_OFS {ofs('ss_floor')}u
#define DOOM_EXT_SS_CEIL_OFS {ofs('ss_ceil')}u
#define DOOM_EXT_SS_MOVER_HURT_OFS {ofs('ss_mover_hurt')}u
#define DOOM_EXT_SS_DOOR_OFS {ofs('ss_door')}u
#define DOOM_EXT_DOORS_OFS {ofs('doors')}u
#define DOOM_EXT_DOOR_TRIGGERS_OFS {ofs('door_triggers')}u
#define DOOM_EXT_DOOR_USE_GROUPS_OFS {ofs('door_use_groups')}u
#define DOOM_EXT_DOOR_WALK_GROUPS_OFS {ofs('door_walk_groups')}u
#define DOOM_EXT_DOOR_SHOOT_GROUPS_OFS {ofs('door_shoot_groups')}u
#define DOOM_EXT_LIFTS_OFS {ofs('lifts')}u
#define DOOM_EXT_LIFT_TRIGGERS_OFS {ofs('lift_triggers')}u
#define DOOM_EXT_PICKUPS_OFS {ofs('pickups')}u
#define DOOM_EXT_TELEPORTS_OFS {ofs('teleports')}u
#define DOOM_EXT_SWITCHES_OFS {ofs('switches')}u
#define DOOM_EXT_DM_STARTS_OFS {ofs('dm_starts')}u
#define DOOM_EXT_NODES_OFS {ofs('nodes')}u
#define DOOM_EXT_SECTOR_DOOR_OFS {ofs('sector_door')}u
#define DOOM_EXT_SECTOR_LIFT_OFS {ofs('sector_lift')}u
#define doom_vertices ((const DoomVertex *)(uintptr_t)(DOOM_EXT_VBASE+DOOM_EXT_VERTICES_OFS))
#define doom_segs ((const DoomSeg *)(uintptr_t)(DOOM_EXT_VBASE+DOOM_EXT_SEGS_OFS))
#define doom_actor_block_bits ((const uint8_t *)(uintptr_t)(DOOM_EXT_VBASE+DOOM_EXT_ACTOR_BLOCK_BITS_OFS))
#define doom_ssectors ((const DoomSubsector *)(uintptr_t)(DOOM_EXT_VBASE+DOOM_EXT_SSECTORS_OFS))
#define doom_ss_sector ((const uint8_t *)(uintptr_t)(DOOM_EXT_VBASE+DOOM_EXT_SS_SECTOR_OFS))
#define doom_ss_floor ((const uint8_t *)(uintptr_t)(DOOM_EXT_VBASE+DOOM_EXT_SS_FLOOR_OFS))
#define doom_ss_ceil ((const uint8_t *)(uintptr_t)(DOOM_EXT_VBASE+DOOM_EXT_SS_CEIL_OFS))
#define doom_ss_mover_hurt ((const uint8_t *)(uintptr_t)(DOOM_EXT_VBASE+DOOM_EXT_SS_MOVER_HURT_OFS))
#define doom_ss_door ((const uint8_t *)(uintptr_t)(DOOM_EXT_VBASE+DOOM_EXT_SS_DOOR_OFS))
#define doom_doors ((const DoomDoorConfig *)(uintptr_t)(DOOM_EXT_VBASE+DOOM_EXT_DOORS_OFS))
#define doom_door_triggers ((const DoomDoorTrigger *)(uintptr_t)(DOOM_EXT_VBASE+DOOM_EXT_DOOR_TRIGGERS_OFS))
#define doom_door_use_groups ((const DoomDoorGroupTrigger *)(uintptr_t)(DOOM_EXT_VBASE+DOOM_EXT_DOOR_USE_GROUPS_OFS))
#define doom_door_walk_groups ((const DoomDoorGroupTrigger *)(uintptr_t)(DOOM_EXT_VBASE+DOOM_EXT_DOOR_WALK_GROUPS_OFS))
#define doom_door_shoot_groups ((const DoomDoorGroupTrigger *)(uintptr_t)(DOOM_EXT_VBASE+DOOM_EXT_DOOR_SHOOT_GROUPS_OFS))
#define doom_lifts ((const DoomLiftConfig *)(uintptr_t)(DOOM_EXT_VBASE+DOOM_EXT_LIFTS_OFS))
#define doom_lift_triggers ((const DoomLiftTrigger *)(uintptr_t)(DOOM_EXT_VBASE+DOOM_EXT_LIFT_TRIGGERS_OFS))
#define doom_pickups ((const DoomPickup *)(uintptr_t)(DOOM_EXT_VBASE+DOOM_EXT_PICKUPS_OFS))
#define doom_teleports ((const DoomTeleportTrigger *)(uintptr_t)(DOOM_EXT_VBASE+DOOM_EXT_TELEPORTS_OFS))
#define doom_switches ((const DoomSwitchMarker *)(uintptr_t)(DOOM_EXT_VBASE+DOOM_EXT_SWITCHES_OFS))
#define doom_dm_starts ((const DoomDeathmatchStart *)(uintptr_t)(DOOM_EXT_VBASE+DOOM_EXT_DM_STARTS_OFS))
#define doom_nodes ((const DoomNode *)(uintptr_t)(DOOM_EXT_VBASE+DOOM_EXT_NODES_OFS))
#define doom_sector_door ((const uint8_t *)(uintptr_t)(DOOM_EXT_VBASE+DOOM_EXT_SECTOR_DOOR_OFS))
#define doom_sector_lift ((const uint8_t *)(uintptr_t)(DOOM_EXT_VBASE+DOOM_EXT_SECTOR_LIFT_OFS))

static const uint8_t doom_level_code[DOOM_LEVEL_COUNT] PROGMEM = {{
{emit_vals([level_code_byte(c,f) for c,f in zip(a.map_codes,a.families)],16,lambda v:f'0x{v:02x}u')}
}};
static const uint8_t doom_level_family_start[DOOM_LEVEL_FAMILY_COUNT+1u] PROGMEM = {{
{emit_vals(family_starts(a.families),16,lambda v:str(v)+'u')}
}};

{math}
#endif
'''
    a.output_header.parent.mkdir(parents=True,exist_ok=True);a.output_header.write_text(h)
    print(f'native-hot catalog: levels={len(levels)}, support slot={support_slot}, meta={meta_ofs}, map={image_size}, music-slot={music_slot}, preview={preview_slot}, preview-table={preview_table_ofs}, level-slot={slot_size}, dependency={len(bundle)}')
    for name,_ in SECTIONS:print(f' {name:24s} ofs={layout[name][0]:5d} slot={layout[name][1]:5d}')
    for code,family,l in zip(a.map_codes,a.families,levels):
        m=l['meta'];print(f" {family}:{code}: support={len(l['support'])} verts={m['vertex_count']} segs={m['seg_count']} ss={m['ssector_count']} nodes={m['node_count']} lifts={m['lift_count']} tele={m['teleport_count']}")

if __name__=='__main__':main()
