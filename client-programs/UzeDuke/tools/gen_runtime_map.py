#!/usr/bin/env python3
"""Generate compact optimized E1M1 runtime geometry for DoomWireframe.

Pass 21 keeps the BBC-reference BSP/seg layout and adds E1M1's missing
type-36 one-shot lowering floor alongside reusable lifts and selected THINGS.
"""
from __future__ import annotations
import argparse, os, sys, types, math
from pathlib import Path

LIFT_WALK_SPECIALS={10,88,120,121}
LIFT_USE_SPECIALS={21,62,122,123}
LOWER_STAY_WALK_SPECIALS={36}
LIFT_SPECIALS=LIFT_WALK_SPECIALS|LIFT_USE_SPECIALS
MOVER_FLOOR_SPECIALS=LIFT_SPECIALS|LOWER_STAY_WALK_SPECIALS
TELEPORT_SPECIALS={39,97}
DAMAGE_SPECIALS={4,5,7,16}
PK_SSG=0; PK_ROCKET_WEAPON=1; PK_PLASMA_WEAPON=2; PK_CHAINGUN=3; PK_SHELLS=4; PK_SHELL_BOX=5
PK_ROCKET=6; PK_ROCKET_BOX=7; PK_CELL=8; PK_CELL_PACK=9; PK_BULLETS=10; PK_BULLET_BOX=11
PK_STIM=12; PK_MEDI=13; PK_ARMOR=14; PK_MEGA_ARMOR=15
PICKUP_KIND_BY_THING={82:PK_SSG,2001:PK_SSG,2003:PK_ROCKET_WEAPON,2004:PK_PLASMA_WEAPON,2002:PK_CHAINGUN,
                      2008:PK_SHELLS,2049:PK_SHELL_BOX,2010:PK_ROCKET,2046:PK_ROCKET_BOX,
                      2047:PK_CELL,17:PK_CELL_PACK,2007:PK_BULLETS,2048:PK_BULLET_BOX,
                      2011:PK_STIM,2012:PK_MEDI,2018:PK_ARMOR,2019:PK_MEGA_ARMOR}

def install_stubs():
    pg=types.ModuleType('pygame')
    class Surface:
        def __init__(self,*a,**k): pass
        def fill(self,*a,**k): pass
        def subsurface(self,*a,**k): return self
        def blit(self,*a,**k): pass
    pg.Surface=Surface; pg.Rect=lambda *a,**k:None; pg.init=lambda:None
    pg.draw=types.SimpleNamespace(line=lambda *a,**k:None)
    pg.display=types.SimpleNamespace(set_mode=lambda *a,**k:Surface(),set_caption=lambda *a,**k:None,get_surface=lambda:Surface())
    pg.font=types.SimpleNamespace(SysFont=lambda *a,**k:None)
    pg.time=types.SimpleNamespace(Clock=lambda:types.SimpleNamespace())
    pg.transform=types.SimpleNamespace(); pg.surfarray=types.SimpleNamespace()
    sys.modules['pygame']=pg
    sc=types.ModuleType('span_clip_6502'); sc.TOP_RECORDS=1; sc.BOT_RECORDS=2
    sys.modules['span_clip_6502']=sc

def rows(vals,n,fmt=str):
    if not vals: return '    0,'
    return '\n'.join('    '+', '.join(fmt(v) for v in vals[i:i+n])+',' for i in range(0,len(vals),n))

def main():
    ap=argparse.ArgumentParser(); ap.add_argument('--source',required=True,type=Path); ap.add_argument('--output',required=True,type=Path)
    args=ap.parse_args(); src=args.source.resolve(); install_stubs(); sys.path.insert(0,str(src)); old=Path.cwd(); os.chdir(src)
    try: import doom_wireframe as d
    finally: os.chdir(old)

    verts=list(d.fp_vertexes)
    door_secs=sorted(sec for sec,kind in d.ANIM_SECTORS.items() if kind=='ceil')
    lift_secs=set(); stay_bottom_secs=set()
    for ld in d.linedefs:
        if ld[3] in MOVER_FLOOR_SPECIALS and ld[4]:
            tagged={si for si,s in enumerate(d.sectors) if s[6]==ld[4]}
            lift_secs.update(tagged)
            if ld[3] in LOWER_STAY_WALK_SPECIALS: stay_bottom_secs.update(tagged)
    lift_secs=sorted(lift_secs)
    if len(lift_secs)>7: raise SystemExit('E1M1 lift role encoding overflow')
    door_id_by_sec={sec:i for i,sec in enumerate(door_secs)}
    lift_id_by_sec={sec:i for i,sec in enumerate(lift_secs)}

    def neighbours(sec):
        out=set()
        for ld in d.linedefs:
            sides=[sd for sd in (ld[5],ld[6]) if sd!=0xffff]
            secs=[d.sidedefs[sd][5] for sd in sides]
            if sec in secs: out.update(x for x in secs if x!=sec)
        return out

    doors=[]
    for sec in door_secs:
        floor_ps,closed_ps=d.fp_sectors[sec][0],d.fp_sectors[sec][1]; nb=neighbours(sec)
        open_world=min(d.sectors[n][1] for n in nb)-4
        doors.append((sec,floor_ps,closed_ps,d._prescale_height(open_world)))
    lifts=[]
    for sec in lift_secs:
        top_ps=d.fp_sectors[sec][0]; nb=neighbours(sec)
        if sec in stay_bottom_secs:
            # Vanilla type 36: W1 fast lower to 8 above highest neighboring floor.
            bottom_world=(max(d.sectors[n][0] for n in nb)+8) if nb else d.sectors[sec][0]
            cfg=0x03  # stay at bottom + fast
        else:
            bottom_world=min(d.sectors[n][0] for n in nb) if nb else d.sectors[sec][0]
            cfg=0x00
        lifts.append((sec,top_ps,min(top_ps,d._prescale_height(bottom_world)),cfg))

    SF_SOLID=1; SF_NOVT1=2; SF_NOVT2=4; SF_TWOSIDED=8
    segs=[]
    for i,sv in enumerate(d.fp_segs_vwh):
        s,fi,bi,fh,ch=sv[0],sv[1],sv[2],sv[3],sv[4]; flags=0
        if bi is None: flags|=SF_SOLID; bfh=bch=0
        else:
            flags|=SF_TWOSIDED; bfh,bch=d.fp_sectors[bi][0],d.fp_sectors[bi][1]
            if bch<=fh or bfh>=ch: flags|=SF_SOLID
        nv=d._seg_novt_flags[i]
        if nv&d._SF_NOVT1: flags|=SF_NOVT1
        if nv&d._SF_NOVT2: flags|=SF_NOVT2
        lf=lift_id_by_sec.get(fi); lb=lift_id_by_sec.get(bi)
        if lf is not None and lb is not None: raise SystemExit('E1M1 seg borders two lift sectors')
        if lf is not None: flags|=((lf+1)&7)<<4
        elif lb is not None: flags|=0x80|(((lb+1)&7)<<4)
        fd=(door_id_by_sec.get(fi,-1)+1) if fi in door_id_by_sec else 0
        bd=(door_id_by_sec.get(bi,-1)+1) if bi in door_id_by_sec else 0
        segs.append((s[0],s[1],fh,ch,bfh,bch,flags,(fd&15)|((bd&15)<<4),fi,bi))

    collision_by_key={}
    for v1,v2,fh,ch,bfh,bch,flags,door_roles,fi,bi in segs:
        if not(flags&SF_SOLID): continue
        key=tuple(sorted((v1,v2))); door=0xff
        if flags&SF_TWOSIDED:
            if fi in door_id_by_sec: door=door_id_by_sec[fi]
            elif bi in door_id_by_sec: door=door_id_by_sec[bi]
        prev=collision_by_key.get(key)
        if prev is None or (prev==0xff and door!=0xff): collision_by_key[key]=door
    collision=[(a,b,did) for (a,b),did in sorted(collision_by_key.items())]

    door_triggers=[]
    for ld in d.linedefs:
        if ld[3] not in d._DOOR_SPECIALS or ld[6]==0xffff: continue
        sec=d.sidedefs[ld[6]][5]
        if sec in door_id_by_sec: door_triggers.append((ld[0],ld[1],door_id_by_sec[sec]))
    lift_triggers=[]
    for ld in d.linedefs:
        if ld[3] not in MOVER_FLOOR_SPECIALS or not ld[4]: continue
        mask=0
        for sec in lift_secs:
            if d.sectors[sec][6]==ld[4]: mask|=1<<lift_id_by_sec[sec]
        if mask: lift_triggers.append((ld[0],ld[1],mask|(0x80 if ld[3] in LIFT_USE_SPECIALS else 0)))

    ssecs=[]; ssfloor=[]; ssceil=[]; ssmeta=[]; ss_sector=[]
    for count,first in d.fp_ssectors:
        ssecs.append((count,first))
        if count:
            fi=d.fp_segs_vwh[first][1]; ss_sector.append(fi); ssfloor.append(d.fp_sectors[fi][0]); ssceil.append(d.fp_sectors[fi][1])
            dr=(door_id_by_sec.get(fi,-1)+1) if fi in door_id_by_sec else 0
            lr=(lift_id_by_sec.get(fi,-1)+1) if fi in lift_id_by_sec else 0
            hurt=1 if d.sectors[fi][5] in DAMAGE_SPECIALS else 0
            ssmeta.append((dr&15)|((lr&7)<<4)|(0x80 if hurt else 0))
        else: ss_sector.append(0); ssfloor.append(0); ssceil.append(0); ssmeta.append(0)

    if len(d.sectors)>255: raise SystemExit('E1M1 bot sector graph requires <=255 sectors')
    nav_best={}
    for ld in d.linedefs:
        if ld[5]==0xffff or ld[6]==0xffff: continue
        a=d.sidedefs[ld[5]][5]; b=d.sidedefs[ld[6]][5]
        if a==b: continue
        x1,y1=verts[ld[0]]; x2,y2=verts[ld[1]]
        mx=int(round((x1+x2)/2.0)); my=int(round((y1+y2)/2.0))
        width2=(x2-x1)*(x2-x1)+(y2-y1)*(y2-y1)
        key=(a,b) if a<b else (b,a)
        if key not in nav_best or width2>nav_best[key][0]: nav_best[key]=(width2,mx,my)
    nav_by_sector=[[] for _ in d.sectors]
    for (a,b),(_,mx,my) in nav_best.items():
        nav_by_sector[a].append((b,mx,my));nav_by_sector[b].append((a,mx,my))
    nav_offsets=[0]; nav_edges=[]
    for edges in nav_by_sector:
        nav_edges.extend(sorted(edges));nav_offsets.append(len(nav_edges))

    teleport_dests=[]
    for x,y,ang,typ,flags in d.things:
        if typ==14:
            ss=d.find_subsector(x,y); teleport_dests.append((ss_sector[ss],x,y,(((int(ang)%360)*256+180)//360)&255))
    teleports=[]
    for ld in d.linedefs:
        if ld[3] not in TELEPORT_SPECIALS or not ld[4]: continue
        tagged={si for si,sec in enumerate(d.sectors) if sec[6]==ld[4]}
        dst=next((td for td in teleport_dests if td[0] in tagged),None)
        if dst is None: continue
        _,x,y,ang=dst; teleports.append((ld[0],ld[1],x,y,ang,1 if ld[3]==97 else 0))
    if len(teleports)>8: raise SystemExit('E1M1 compact teleport used-mask supports <=8 triggers')

    dmstarts=[]; pickups=[]
    for x,y,ang,typ,flags in d.things:
        if typ==11:
            dmstarts.append((x,y,(((int(ang)%360)*256+180)//360)&255))
        kind=PICKUP_KIND_BY_THING.get(typ)
        if kind is not None:
            pickups.append((x,y,d.find_subsector(x,y),kind))

    nodes=[(n[0],n[1],n[2],n[3],n[12],n[13]) for n in d.nodes]
    sint=[max(-256,min(256,round(math.sin(a*2*math.pi/256.0)*256))) for a in range(256)]
    recip=[0]+[min(65535,(64*256+vy//2)//vy) for vy in range(1,1024)]

    vert_text='\n'.join(f'    {{{x},{y}}},' for x,y in verts)
    seg_text='\n'.join(f'    {{{v1}u,{v2}u,{fh},{ch},{bfh},{bch},0x{fl:02x}u,0x{dr:02x}u}},' for v1,v2,fh,ch,bfh,bch,fl,dr,fi,bi in segs)
    ss_text='\n'.join(f'    {{{c}u,{f}u}},' for c,f in ssecs)
    collision_text='\n'.join(f'    {{{v1}u,{v2}u,{door}u}},' for v1,v2,door in collision) or '    {0u,0u,0u},'
    door_text='\n'.join(f'    {{{sec}u,{floor},{closed},{opened}}},' for sec,floor,closed,opened in doors) or '    {0u,0,0,0},'
    door_trigger_text='\n'.join(f'    {{{v1}u,{v2}u,{door}u}},' for v1,v2,door in door_triggers) or '    {0u,0u,0u},'
    lift_text='\n'.join(f'    {{{sec}u,{top},{bottom},0x{cfg:02x}u}},' for sec,top,bottom,cfg in lifts) or '    {0u,0,0,0u},'
    lift_trigger_text='\n'.join(f'    {{{v1}u,{v2}u,0x{fl:02x}u}},' for v1,v2,fl in lift_triggers) or '    {0u,0u,0u},'
    node_text='\n'.join(f'    {{{x},{y},{dx},{dy},{c0}u,{c1}u}},' for x,y,dx,dy,c0,c1 in nodes)
    dm_text='\n'.join(f'    {{{x},{y},{a}u}},' for x,y,a in dmstarts)
    pickup_text='\n'.join(f'    {{{x},{y},{ss}u,{kind}u}},' for x,y,ss,kind in pickups) or '    {0,0,0u,0u},'
    def pack_nav_xy(x,y):
        v=(x&0x3ff)|((y&0x3ff)<<10); return v&255,(v>>8)&255,(v>>16)&255
    nav_text='\n'.join(f'    {{{nb}u,{a}u,{b}u,{c}u}},' for nb,x,y in nav_edges for a,b,c in [pack_nav_xy(x,y)]) or '    {0u,0u,0u,0u},'
    nav_offset_text=rows(nav_offsets,16,lambda v:str(v)+'u')
    ss_sector_text=rows(ss_sector,20,lambda v:str(v)+'u')
    teleport_text='\n'.join(f'    {{{v1}u,{v2}u,{x},{y},{ang}u,{fl}u}},' for v1,v2,x,y,ang,fl in teleports) or '    {0u,0u,0,0,0u,0u},'
    door_store=max(1,len(doors)); door_trig_store=max(1,len(door_triggers)); lift_store=max(1,len(lifts)); lift_trig_store=max(1,len(lift_triggers)); pickup_store=max(1,len(pickups)); coll_store=max(1,len(collision)); tele_store=max(1,len(teleports)); nav_store=max(1,len(nav_edges))
    out=f'''/* AUTO-GENERATED by tools/gen_runtime_map.py. */
#ifndef DOOM_RUNTIME_MAP_H
#define DOOM_RUNTIME_MAP_H
#include <avr/pgmspace.h>
#include <stdint.h>
#define DOOM_MAP_NAME "E1M1"
#define DOOM_MAP_CENTER_X 1200
#define DOOM_MAP_CENTER_Y -3250
#define DOOM_RUNTIME_PRESCALE 8
#define DOOM_VERTEX_COUNT {len(verts)}u
#define DOOM_SEG_COUNT {len(segs)}u
#define DOOM_SSECTOR_COUNT {len(ssecs)}u
#define DOOM_NODE_COUNT {len(nodes)}u
#define DOOM_COLLISION_EDGE_COUNT {len(collision)}u
#define DOOM_DOOR_COUNT {len(doors)}u
#define DOOM_DOOR_TRIGGER_COUNT {len(door_triggers)}u
#define DOOM_LIFT_COUNT {len(lifts)}u
#define DOOM_LIFT_TRIGGER_COUNT {len(lift_triggers)}u
#define DOOM_PICKUP_COUNT {len(pickups)}u
#define DOOM_TELEPORT_COUNT {len(teleports)}u
#define DOOM_SECTOR_COUNT {len(d.sectors)}u
#define DOOM_NAV_EDGE_COUNT {len(nav_edges)}u
#define DOOM_DM_START_COUNT {len(dmstarts)}u
#define DOOM_BSP_ROOT {len(nodes)-1}u
#define DOOM_NF_SUBSECTOR 0x8000u
#define DOOM_SEG_SOLID 0x01u
#define DOOM_SEG_NOVT1 0x02u
#define DOOM_SEG_NOVT2 0x04u
#define DOOM_SEG_TWOSIDED 0x08u
#define DOOM_SEG_LIFT_ID_MASK 0x70u
#define DOOM_SEG_LIFT_BACK 0x80u
#define DOOM_EYE_HEIGHT_PS 6
#define DOOM_SPAWN_X 1056
#define DOOM_SPAWN_Y -3616
#define DOOM_SPAWN_ANGLE 64u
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

typedef struct __attribute__((packed)) {{int16_t x,y;}} DoomVertex;
typedef struct __attribute__((packed)) {{uint16_t v1,v2; int8_t ff,fc,bf,bc; uint8_t flags,door_roles;}} DoomSeg;
typedef struct __attribute__((packed)) {{uint8_t count; uint16_t first;}} DoomSubsector;
typedef struct __attribute__((packed)) {{uint16_t v1,v2; uint8_t door;}} DoomCollisionEdge;
typedef struct __attribute__((packed)) {{uint8_t sector; int8_t floor,closed,opened;}} DoomDoorConfig;
typedef struct __attribute__((packed)) {{uint16_t v1,v2; uint8_t door;}} DoomDoorTrigger;
typedef struct __attribute__((packed)) {{uint8_t sector; int8_t top,bottom; uint8_t flags;}} DoomLiftConfig;
typedef struct __attribute__((packed)) {{uint16_t v1,v2; uint8_t flags;}} DoomLiftTrigger;
typedef struct __attribute__((packed)) {{int16_t x,y; uint16_t ss; uint8_t kind;}} DoomPickup;
typedef struct __attribute__((packed)) {{uint16_t v1,v2; int16_t x,y; uint8_t angle,flags;}} DoomTeleportTrigger;
typedef struct __attribute__((packed)) {{uint8_t neighbour,b0,b1,b2;}} DoomNavEdge;
typedef struct __attribute__((packed)) {{int16_t x,y; uint8_t angle;}} DoomDeathmatchStart;
typedef struct __attribute__((packed)) {{int16_t x,y,dx,dy; uint16_t child0,child1;}} DoomNode;
static const DoomVertex doom_vertices[DOOM_VERTEX_COUNT] PROGMEM={{
{vert_text}
}};
static const DoomSeg doom_segs[DOOM_SEG_COUNT] PROGMEM={{
{seg_text}
}};
static const DoomSubsector doom_ssectors[DOOM_SSECTOR_COUNT] PROGMEM={{
{ss_text}
}};
static const int8_t doom_ss_floor[DOOM_SSECTOR_COUNT] PROGMEM={{
{rows(ssfloor,20,lambda v:str(v))}
}};
static const int8_t doom_ss_ceil[DOOM_SSECTOR_COUNT] PROGMEM={{
{rows(ssceil,20,lambda v:str(v))}
}};
static const uint8_t doom_ss_mover_hurt[DOOM_SSECTOR_COUNT] PROGMEM={{
{rows(ssmeta,20,lambda v:str(v)+'u')}
}};
static const uint8_t doom_ss_sector[DOOM_SSECTOR_COUNT] PROGMEM={{
{ss_sector_text}
}};
static const uint16_t doom_nav_offsets[DOOM_SECTOR_COUNT+1u] PROGMEM={{
{nav_offset_text}
}};
static const DoomNavEdge doom_nav_edges[{nav_store}u] PROGMEM={{
{nav_text}
}};
static const DoomCollisionEdge doom_collision_edges[{coll_store}u] PROGMEM={{
{collision_text}
}};
static const DoomDoorConfig doom_doors[{door_store}u] PROGMEM={{
{door_text}
}};
static const DoomDoorTrigger doom_door_triggers[{door_trig_store}u] PROGMEM={{
{door_trigger_text}
}};
static const DoomLiftConfig doom_lifts[{lift_store}u] PROGMEM={{
{lift_text}
}};
static const DoomLiftTrigger doom_lift_triggers[{lift_trig_store}u] PROGMEM={{
{lift_trigger_text}
}};
static const DoomPickup doom_pickups[{pickup_store}u] PROGMEM={{
{pickup_text}
}};
static const DoomTeleportTrigger doom_teleports[{tele_store}u] PROGMEM={{
{teleport_text}
}};
static const DoomDeathmatchStart doom_dm_starts[DOOM_DM_START_COUNT] PROGMEM={{
{dm_text}
}};
static const DoomNode doom_nodes[DOOM_NODE_COUNT] PROGMEM={{
{node_text}
}};
static const int16_t doom_sin256[256] PROGMEM={{
{rows(sint,12,lambda v:str(v))}
}};
static const uint16_t doom_recip64_88[1024] PROGMEM={{
{rows(recip,12,lambda v:str(v)+'u')}
}};
#endif
'''
    args.output.parent.mkdir(parents=True,exist_ok=True); args.output.write_text(out)
    print('wrote',args.output)
    print('vertices',len(verts),'segs',len(segs),'subsectors',len(ssecs),'nodes',len(nodes),'collision',len(collision))
    print('doors',len(doors),'lifts',len(lifts),'teleports',len(teleports),'pickups',len(pickups),'nav_edges',len(nav_edges),'dmstarts',len(dmstarts))

if __name__=='__main__': main()
