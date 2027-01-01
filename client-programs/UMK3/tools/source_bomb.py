"""Cyrax's bomb: MKZAP bomb3, rbomb4, bomb_gravity, bgrav9 and get_bomb_vel.

The supplied MK3.EXE drops the bomb SCY(0x28) below his object point, so its
fall, two bounces and wait do not depend on the throw distance; only the x
speed does (distance/0x20, halved for the mid bomb and at each bounce).
"""
import struct
from source_combat import check_executable

GRAVITY=0x6ccc          # SCY(0x8000)
BOUNCES=(-0x44000,-0x28ccc) # -SCY(0x50000), -SCY(0x30000)
DROP=0x22               # adjust_xy_a5(obj,SCX(0),SCY(0x28))
FLOOR=0x11              # p_ganiy=ground_y-SCY(0x15)
WAIT=0x40               # bgrav9 still fields before create_fx
STRIKES=5               # bgravb strike_check fields
HOLD=0x16               # UMK3 C bomb3 successful sitting duck
DUD_HOLD=0x12           # UMK3 C bomb3 denied producer
DISC_HOLD=0x12          # supplied MK3 success differs from UMK3 C
TIME=0x20               # get_bomb_vel: a11, and distance>>5
EXPLOSION_DROP=8        # robo_bomb_explode multi_adjust_xy(SCY(0x0a))


def verify(executable):
    base=check_executable(executable)
    def word(a):return struct.unpack_from('<I',executable,a-base+2048)[0]
    checks={
        0x8006a0f4:0x34060000|DROP, # bomb3 adjust_xy_a5 y
        0x8006a080:0x2c420002,      # global PID_ROBO_BOMB limit
        0x8006a10c:0x34040000|DISC_HOLD, # supplied MK3 process_sleep
        0x8006a7c4:0x34040003,      # rbomb4 init_anirate(3)
        0x8006a7d8:0x2442ffef,      # rbomb4 ground_y-0x11
        0x8006a800:0x3c05fffb,0x8006a808:0x34a5c000, # first bounce
        0x8006a810:0x3c05fffd,0x8006a818:0x34a57334, # second bounce
        0x8006a850:0x00021043,      # bomb_gravity2 xvel>>=1
        0x8006a860:0x00021040,      # bomb_gravity2 a11<<=1
        0x8006a8c0:0x24420000|GRAVITY,
        0x8006a8e0:0x34030008,0x8006a8f8:0x34020009, # klang sounds
        0x8006a960:0x34100000|WAIT,
        0x8006a9c8:0x34100000|STRIKES,
        0x8006a9d8:0x3404000a,      # explosion sound
        0x8006aa2c:0x8c440050,      # strike table row 0x14
        0x8006aac8:0x34020000|TIME,
        0x8006aad4:0x00031143,      # distance<<16 >> 5
    }
    for a,v in checks.items():assert word(a)==v,(hex(a),hex(word(a)),hex(v))
    from source_object_flags import function
    producer=function('MKZAP.C','bomb3')
    assert 'pa0->procid==PID_ROBO_BOMB' in producer
    assert 'current_proc->a3<2 && process_exist(p1p2_pick(obj,PID_PROJ1,PID_PROJ2),0xffff)==NULL' in producer
    assert 'process_sleep(0x16);' in producer and 'process_sleep(0x12);' in producer
    # projectile_jumps 0x0f/0x10: full and mid bombs pass rbomb4 their speed.
    assert word(0x80096f20)==0x80069fb8 and word(0x80096f24)==0x80069f90
    return {hex(a):hex(v) for a,v in checks.items()}


def path(ground,fraction=0):
    """Per field after the drop: (dy, x shift) for flight and wait, ending
    at the explosion field. A shift (low two bits) of 3 is the stopped bomb."""
    # Flags: 16 plays a landing clank; 32 picks clang 2 (p_store2 toggles
    # from zero, so the first landing is clang 2).
    y=((DROP-ground)<<16)+fraction;vy=0;a11=TIME;shift=0;rows=[];bounces=list(BOUNCES);clang=0
    while True:
        a11-=1;vy+=GRAVITY;before=y>>16;flags=0
        if not (vy<0 or (y>>16)<-FLOOR):
            clang^=1;flags=16|clang*32
            if a11<0 or not bounces:break
            vy=bounces.pop(0);shift+=1;a11<<=1
        y+=vy;rows.append(((y>>16)-before,shift|flags))
    # bgrav9: stop_a8 in the landing field, then 0x40 sleeps.
    rows.append((0,3|flags))
    rows+=[(0,3)]*(WAIT-1)
    assert [r[1]>>4 for r in rows if r[1]&16]==[3,1,3]
    assert all(-128<=d<128 for d,_ in rows) and len(rows)<256
    return rows


def export(out,fighter,allocate):
    # match_ani_points copies both full16.16 roots. Grounding only changes
    # the integer Y, so a grounded caster may retain any previous fraction.
    # There are52 distinct paths for the supplied Cyrax height. Enumerate
    # all WORD fractions rather than rounding this state away at creation.
    paths=[];thresholds=[];previous=None;unique={};lookup=bytearray(65536)
    for fraction in range(65536):
        rows=[(0,0)]+path(fighter.ground,fraction)
        data=b''.join(struct.pack('<bB',*r) for r in rows)
        if data!=previous:
            assert data not in unique,'Nonmonotonic fraction classes require a separate index'
            unique[data]=len(paths);paths.append(rows);thresholds.append(fraction);previous=data
        lookup[fraction]=len(paths)-1
    rows=paths[0]
    assert len(paths)<=255 and all(len(p)==len(rows) for p in paths)
    assert all([r[1] for r in p]==[r[1] for r in rows] for p in paths),'Native bomb wake/lifetime varies by fraction'
    # A two-level lookup removes the threshold-search code. Identical256-byte
    # pages share storage, fitting the resident SPI layout before the music.
    # Put these first so bomb/grenade row indices still fit16 bits after *2.
    pages=[];directory=bytearray();page_ids={}
    for start in range(0,65536,256):
        page=bytes(lookup[start:start+256])
        if page not in page_ids:page_ids[page]=len(pages);pages.append(page)
        directory.append(page_ids[page])
    assert len(pages)<=256
    classes=allocate(directory);class_pages=allocate(b''.join(pages))
    address=allocate(b''.join(b''.join(struct.pack('<bB',*r) for r in p) for p in paths))
    cuts=allocate(struct.pack('<%dH'%len(thresholds),*thresholds))
    return dict(path=address,fields=len(rows),rows=rows,paths=paths,fraction_thresholds=thresholds,
        thresholds=cuts,class_lookup=classes,class_pages=class_pages,class_page_count=len(pages),
        class_bytes=256+len(pages)*256,path_count=len(paths),path_bytes=len(rows)*len(paths)*2,
        strikes=STRIKES,hold=HOLD,dud_hold=DUD_HOLD,
        supplied_mk3_hold=DISC_HOLD,limit=2,limit_scope='global PID_ROBO_BOMB, separate from each normal projectile PID',
        initial_field='row0 creation integrates X with zero vertical velocity; row1 is first wake',
        collision='five checks starting one sleep after explosion creation; blocking counts as a hit',
        explosion_drop=EXPLOSION_DROP,ground=fighter.ground)
