"""Stryker's baton toss: MKPROP prop_do_swat_zoom, zoom_hit, zoom_blocked and
MKREACT r_zoom/r_zoom_flipped, from the supplied MK3 executable.

The toss shares Sonya's leg-grab ABI (paired rush kind 14). Its rules,
victim tables and strike follow hers in the same SPI blocks; Stryker's own
slot (6) selects them, since only Sonya (2) and Stryker reach kind 14.

He hops forward at 0x99999, losing 1/64 of his speed each field, and checks
STRKTBL 0x15 every field until he lands. A hit freezes the victim (r_zoom)
while he slides on at his current speed, now grounded, until he is 39 pixels
past or 77 from a stage edge. Then both scripts run together: his ANIM 66
part 1 and the victim's ANIM 58 part 0, three fields a picture: the victim
rides the baton from behind him, over the front to overhead. He flies at him
from there (r_zoom_flipped: 0x66666 towards, -0x51999,
0x6ccc, part 1 at rate 4, 32 damage) and lands on his back. A block puts
Stryker on the victim, six pixels back, and he flips away (FFLIP from its
second picture at rate 2) into a jump landing.
"""
import struct
from source_combat import check_executable,script
from source_throws import frames,MATCH,FLIGHT,DAMAGE

KEEP=0xfff
ACTIVE,END=0x1000,0x8000
LAND_UP=2
CARRY=48              # throw rows reserved for the slide past the victim
NO_IMPACT=16          # victim row flag: damage without a ground impact
SPEED,RISE,GRAVITY=0x99999,-0x1b333,0x1e99
PAST,EDGE=39,77
FLIGHT_V,FLIGHT_VY,FLIGHT_G,FLIGHT_RATE,DAMAGE_POINTS=-0x66666,-0x51999,0x6ccc,4,32
BLOCK_V,BLOCK_VY,BLOCK_G,BLOCK_RATE,BLOCK_BACK=-0xcccc,-0x6cccc,0x5199,2,6


def verify(executable):
    base=check_executable(executable)
    def word(a):return struct.unpack_from('<I',executable,a-base+2048)[0]
    def jal(t):return 0x0c000000|((t>>2)&0x3ffffff)
    expected={
        0x80096e4c+0x11*4:0x80064cc8,              # prop table: prop_do_swat_zoom
        0x80064ce4:0x34020211,                     # ACT_ZOOM
        0x80064cf4:0x34040001,0x80064cfc:0x34050001,  # get_char_ani(ANIM_TABLE2,ANIM_SWAT_ZOOM)
        0x80064d0c:0x34040002,                     # local_ochar_sound(2): ST_SWAT_ZOOM
        0x80064d14:0x3c060009,0x80064d24:0x34c69999,  # towards_x_vel 0x99999
        0x80064d28:0x3c02fffe,0x80064d2c:0x34424ccd,  # oyvel -0x1b333
        0x80064d34:0x34021e99,                     # ograv 0x1e99
        0x80064d98:0x8c440054,                     # strike_check_a0(obj,0x15)
        0x80064d38:jal(0x80027cd4),0x80064d5c:jal(0x80027cd4),  # sans_repell_3 before and in the dash
        0x80064eac:jal(0x80027cd4),                # and on each field of the slide
        0x80065108:0x00051183,0x80065110:0x00a22823,  # zoom_damping: vx-=vx>>6
        0x80064e54:0x284200b3,                     # d_front_me<0xb3: set_his_noedge
        0x80064e88:0x34040004,                     # local_ochar_sound(4): ST_SWAT_ZOOM_THROW
        0x80064ec8:0x2c42004d,                     # closest_edge<0x4d ends the slide
        0x80064f04:0x28420027,                     # get_x_dist<0x27 keeps sliding
        0x80064f74:0x3405003a,                     # get_his_char_ani(ANIM_TABLE1,58)
        0x80064fbc:0x34040003,                     # double_mframew(3)
        0x80064fd0:0x3c058006,0x80064fd4:0x24a5f5fc,  # xfer_otherguy(r_zoom_flipped)
        0x80065004:0x3404000a,0x8006500c:0x34040006,  # process_sleep(10), mframew(6)
        0x80065044:0x3402061e,                     # zoom_blocked: ACT_ZOOM_SD
        0x80065060:0x2405fffa,                     # multi_adjust_xy(obj,-6,0)
        0x80065074:0x3405001a,                     # ANIM_FFLIP
        0x8006507c:0x3405cccc,0x80065080:0x3c06fff9,0x8006508c:0x34c63334,
        0x80065094:0x34075199,0x800650a4:0x34020002,  # flight(0xcccc,-0x6cccc,0x5199,2)
        0x8005f600:0x3c05fff9,0x8005f604:0x34a5999a,  # r_zoom_flipped: -0x66666 (towards)
        0x8005f608:0x3c06fffa,0x8005f60c:0x34c6e667,0x8005f638:0x34076ccc,
        0x8005f618:0x34020004,0x8005f650:0x34040020,  # rate 4, damage 0x20
        0x80064f6c:0x00002021,                     # get_his_char_ani table 1
        0x80064f30:jal(0x80028eb8),0x80064fc0-8:jal(0x800518e0),
        0x80064fd8:jal(0x80028918),0x8005f654:jal(0x800629ac),  # land_on_my_back
        0x80065024-0x14:jal(0x8002aae4)}
    for a,v in expected.items():assert word(a)==v,(hex(a),hex(word(a)),hex(v))
    assert word(0x80096b88+0x32*4)==0x8005f5a4   # r_zoom: reaction_start, then wait
    return dict(entry='0x80064cc8',hit='0x80064e3c',blocked='0x80065030',flipped='0x8005f5fc',
        speed=SPEED,rise=RISE,gravity=GRAVITY,damping='vx-=vx>>6 every field of the hop',
        past=PAST,edge=EDGE,strike=0x15,victim_animation=58,owner_animation=66,
        flight=dict(vx=FLIGHT_V,vy=FLIGHT_VY,gravity=FLIGHT_G,rate=FLIGHT_RATE,toward=True),
        damage=DAMAGE_POINTS,blocked_flight=dict(vx=BLOCK_V,vy=BLOCK_VY,gravity=BLOCK_G,rate=BLOCK_RATE,back=BLOCK_BACK),
        source='MK3 EXE prop_do_swat_zoom 0x80064cc8; UMK3 MKPROP.C prop_do_swat_zoom/zoom_hit/zoom_blocked, MKREACT.C r_zoom/r_zoom_flipped',
        not_ported=['set_his_noedge near a wall','the victim group sound'],
        instructions={hex(a):hex(v) for a,v in expected.items()})


def hop():
    """Fields of the hop: (y, fraction, velocity, post) with physics after."""
    y=0;vy=RISE;v=SPEED;rows=[]
    for n in range(64):
        if n:v-=v>>6
        rows.append((y,v,vy))
        vy+=GRAVITY;y+=vy
        if n and rows[-1][0]>>16>=1:break
    return rows


def record(pose,velocity,y,post,flags=0,collision=None,vertical=True,no_repell=False):
    return dict(pose=pose,flags=flags,velocity=velocity,y=y,post=post,
        collision=pose if collision is None else collision,vertical=vertical,no_repell=no_repell)


def owner(fighter):
    def poses(a,part,speed):
        rows=script(fighter,a,part,speed);assert all(not dx and not f for _,_,dx,f in rows),(a,part)
        return rows
    dash=poses(66,0,1);assert len(dash)==1;dash=dash[0][0]
    swing=poses(66,1,3);back=poses(66,2,6);assert len(swing)==6 and len(back)==6
    # Miss: a check every field from the first wake, ending (still checking)
    # on the field he is below his floor, where reaction_exit returns.
    fields=hop();miss=[]
    for n,(y,v,vy) in enumerate(fields):
        last=n==len(fields)-1
        # sans_repell_3 before the loop and on every wake: he dives through.
        miss.append(record(dash,v,y,y+vy+GRAVITY,(ACTIVE if n else 0)|(END if last else 0),no_repell=True))
    # Carry k: the hit on field k keeps that field's speed; ground_scan holds
    # him on his floor (integer only) and stops his gravity, not his vy.
    carries=[]
    for k in range(len(fields)):
        y,v,vy=fields[k];g=GRAVITY;stream=[]
        for m in range(CARRY):
            if m and y>>16>=1:y&=0xffff;g=0
            vy+=g;post=y+vy
            stream.append(record(dash,v,y,post,no_repell=True));y=post
        # Never reached in play: give up the catch rather than read past it.
        carries.append(stream+[record(dash,0,0,0,END,vertical=False)])
    # Paired: double_mframew(3), then part 2's first picture for ten fields
    # and the rest at six; stop_me and ground_player came first.
    hit=[record(p,0,0,0,vertical=False) for p,_,_,_ in swing for _ in range(3)]
    release=len(hit)
    hit+=[record(back[0][0],0,0,0,vertical=False)]*10
    hit+=[record(p,0,0,0,vertical=False) for p,_,_,_ in back[1:] for _ in range(6)]
    owner_end=len(hit)
    hit.append(record(back[-1][0],0,0,0,END,vertical=False))
    assert (release,owner_end)==(18,58)
    # Blocked: flight_call from the floor, FFLIP's second picture onward at
    # rate 2, then the six-field jump-up landing (jump_up_land_jump).
    flip=fighter.animation(26)[1:];jump=[p for p,_,_,_ in script(fighter,22,0,1)]
    blocked=[];y=0;vy=BLOCK_VY
    for n in range(64):
        pose=flip[min(max(0,n-1)//BLOCK_RATE,len(flip)-1)] if n else KEEP
        fall=bool(n and vy>=0);moving=bool(vy)
        vy+=BLOCK_G;post=y+vy
        blocked.append(record(pose,BLOCK_V,y,post,vertical=moving));blocked[-1]['fall']=fall;y=post
    landing=len(blocked)
    blocked+=[record(jump[1],0,0,0,vertical=False)]*3+[record(jump[0],0,0,0,vertical=False)]*3
    blocked.append(record(jump[0],0,0,0,END,vertical=False))
    return dict(dash=dash,miss=miss,carries=carries,hit=hit,release=release,owner_end=owner_end,
        blocked=blocked,blocked_landing=landing,contact_fields=len(fields))


def victim(attacker,target,o):
    """Rows of the throw table, indexed by the owner's paired age."""
    poses,_=frames(target,58,0);assert len(poses)==6 and all(off is not None for _,_,off in poses)
    tumble,_=frames(target,58,1);tumble=[p for p,_,_ in tumble]
    assert tumble[0]==poses[-1][0]
    rows=[[KEEP,0,0,0,0,0] for _ in range(CARRY)]
    y=0
    # Passed, he faces Stryker's way (the runtime sets that as the slide
    # ends), so ANI_OFFSET_XY's x is negated into Stryker's frame
    # (source_throws): the six offsets follow the baton from behind him
    # (-57) through in front (+104) to overhead.
    for p,flip,(x,y) in poses:
        assert not flip
        y+=target.ground-attacker.ground
        rows.append([p,0,-x,y,0,MATCH]);rows.extend([p,0,-x,y,0,0] for _ in range(2))
    release=len(rows);assert release==CARRY+o['release']
    # flight_call from where the script left him; damage before the first sleep.
    yy=y<<16;vy=FLIGHT_VY;n=0;flight=[]
    while True:
        p=tumble[0 if n==0 else min((n-1)//FLIGHT_RATE,len(tumble)-1)]
        vy+=FLIGHT_G;yy+=vy
        flight.append([p,0,0,yy>>16,yy&65535,FLIGHT|(DAMAGE|NO_IMPACT if n==0 else 0)])
        n+=1
        if yy>>16>=0:break
        assert n<100
    land=release+len(flight)
    for p,t,dx,flip in script(target,30,1,3):
        assert not dx and not flip;flight.extend([[p,0,0,0,0,0] for _ in range(t)])
    flight.extend([flight[-1][:4]+[0,0] for _ in range(4)])
    getup=release+len(flight)
    for p,t,dx,flip in script(target,33,0,4):
        assert not dx and not flip;flight.extend([[p,0,0,0,0,0] for _ in range(t)])
    flight=flight[:-2]
    rows.extend(flight)
    owner_end=CARRY+o['owner_end']
    while len(rows)<owner_end:rows.append(rows[-1][:4]+[0,0])
    assert len(rows)<255
    return dict(stream=rows,release=release,owner_end=owner_end,land=land,getup=getup,
        victim_end=len(rows),length=len(rows),damage=DAMAGE_POINTS,velocity=FLIGHT_V&0xffffffff)


def programs(fighters):
    a=fighters[6];report=verify(a.executable);o=owner(a)
    poses=[o['dash']]+[r['pose'] for r in o['hit']+o['blocked'] if r['pose']!=KEEP]
    return dict(report=report,owner=o,targets=[victim(a,t,o) for t in fighters],poses=list(dict.fromkeys(poses)))


def pack_owner(actor,program):
    out=[]
    for r in program:
        p=KEEP if r['pose']==KEEP else actor[r['pose']]
        c=KEEP if r['collision']==KEEP else actor[r['collision']]
        flags=r['flags']|(0x2000 if r.get('fall') else 0)
        out.append(struct.pack('<HihHhHH',p|flags,r['velocity'],r['y']>>16,r['y']&65535,
            r['post']>>16,r['post']&65535,c|(0x8000 if r['vertical'] else 0)|(0x1000 if r.get('no_repell') else 0)))
    return b''.join(out)


def export(data,maps,allocate):
    """Return Stryker's rule records, victim rule records and the strike
    geometry, for source_legs to place right after Sonya's."""
    from source_geometry import strike_geometry
    actor=maps[6];o=data['owner']
    rules=[]
    def rule(program,landing=0,flags=0,animation=66):
        rules.append((allocate(pack_owner(actor,program)),len(program),landing,flags,animation))
    rule(o['miss']);rule(o['blocked'],o['blocked_landing'],LAND_UP,26);rule(o['hit'])
    # Carry programs follow: kind 3+k for a hit on hop field k. Bit 0 marks them.
    # Kinds 0..2 mirror Sonya's: her leg rules and these are each owner's
    # own-table column 15 (PSX_OWN_PAIRED).
    for stream in o['carries']:rule(stream,0,1)
    targets=[]
    for j,t in enumerate(data['targets']):
        records=[]
        for n,(p,flip,x,y,fraction,flags) in enumerate(t['stream']):
            k=n-CARRY;owner_pose=o['hit'][min(max(k,0),len(o['hit'])-1)]['pose']
            victim_id=0x7fff if p==KEEP else maps[j][p]|flip<<15
            records.append(struct.pack('<HHihHB',actor[owner_pose],victim_id,x*65536,y,fraction,flags))
        targets.append((allocate(b''.join(records)),t['velocity'],t['owner_end'],t['land'],t['getup'],t['victim_end'],t['length'],t['damage'],t['release']))
    # STRKTBL 0x15: box (-14,28,40,36), r_zoom, no damage; flags 1.
    strike=struct.pack('<hhb7B',*strike_geometry((-14,28,40,36),1,13,0),0,0)
    return rules,targets,strike
