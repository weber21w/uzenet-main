"""MKZAP flight processes and MKANI's first-wake animation semantics.

The native object root and its 16.16 X fraction are gameplay state. Cropping,
centering and viewport scaling are only renderer offsets.
"""
FIGHTERS=(1,2,3,5,6,4,7,8)
RATES=(1,4,3,4,3,2,4,4)
# Sektor's straight rocket accelerates from this; see source_rockets.py.
VELOCITIES=(0x66666,0x80000,0x66666,0x66666,0x33333,0x4cccc,0x66666,0x80000)  # Cyrax: net_proc set_proj_vel; Stryker: swat_bomb_proc; Smoke: the spear (MK3 0x80068e70)


def verify_transfer(executable):
    """Retail strike-to-fastxfer chain, independent of the firing process."""
    import hashlib,struct
    from source_combat import check_executable
    from source_object_flags import SOURCE,function
    base=check_executable(executable)
    checks={0x8004ff54:0x24216b88,0x8004ff5c:0x8c240000,
        0x8004ff60:0x0c013fe5,0x8004ffac:0x8c500440,
        0x8004ffd4:0x0c00a246,0x8004ffd8:0x02202821,
        0x8004ffe4:0x34420004,0x8004ffe8:0xa602047a}
    for a,w in checks.items():
        got=struct.unpack_from('<I',executable,a-base+2048)[0]
        assert got==w,(hex(a),hex(got),hex(w))
    for name in ('strike_check','strike_check_box'):
        body=function('MKJOY.C',name)
        assert 'react_xfer_him(*(reaction_tables[' in body
        assert body.index('bar_reducer(bar_reduce,&damage);')<body.index('react_xfer_him(')
    transfer=function('MKJOY.C','react_xfer_him')
    assert 'fastxfer(pxfer,jumpptr);' in transfer
    assert 'pxfer=current_proc->pdata.p_otherproc;' in transfer
    assert 'p_action' not in transfer
    assert 'PM_REACTING' in transfer
    for name in ('proj_strike_check','local_strike_check_box'):
        assert 'p_action' not in function('MKZAP.C',name)
    return dict(source='MKZAP projectile strike wrappers; MKJOY strike_check/strike_check_box/react_xfer_him; MKOS fastxfer/dispatch',
        instructions={hex(a):hex(w) for a,w in checks.items()},
        behavior='An independent free projectile damages and fastxfers its own target, regardless of the firing fighter action. Victim reaction chores execute on its next process visit.',
        source_files={n:hashlib.sha256((SOURCE/n).read_bytes()).hexdigest() for n in ['MKZAP.C','MKJOY.C','MKOS.C']})


def preflight(executable):
    """Kano's explicit box and Sonya's distinct initial STRKTBL entry."""
    import struct
    from source_combat import check_executable,STRIKE_TABLES
    from source_geometry import strike_geometry
    base=check_executable(executable)
    def get(a,fmt):return struct.unpack_from(fmt,executable,a-base+2048)
    table,=get(STRIKE_TABLES+4,'<I');address,=get(table+19*4,'<I')
    x,y,w,h,rx,damage,flags=get(address,'<hhhhHHH')
    assert (rx,damage,flags)==(0x1e04,0x1303,1)
    return [dict(fighter=1,raw_box=[96,3,68,34],geometry=(22,-76,2,54,28,1,32,4),source='MKZAP.C kano_zap_proc explicit SCX/SCY box'),
            dict(fighter=3,raw_box=[x,y,w,h],geometry=strike_geometry((x,y,w,h),flags,32,4),address=hex(address),source='MKZAP.C sonya_zap_proc initial strike 0x13; flight uses 0x12')]


def phase(fighter,elapsed,count):
    """elapsed=1 is the release field, before projectile_flight's first wake."""
    if elapsed==1:return 0
    rate=RATES[FIGHTERS.index(fighter)]
    n=(elapsed-2)//rate
    return min(n+1,count-1) if fighter==2 else 1+n%(count-1)


def initial(fighter):
    return (38,47) if fighter==2 else (0,0)


def first_advance(fighter):
    # Kano ANIM_PROJECTILE part 2 begins with ANI_ADJUSTXY(0x00200050).
    return (64,27) if fighter==1 else (0,0)


def slave_creation(fighter):
    # Kano setup_proj_obj; Sub-Zero/Sonya/Liu ANI_SLADD.
    return {1:3,2:9,3:12,4:8,5:12,6:8,7:9,8:6}[fighter]


def slave_matches_after(fighter,low=False):
    # Only SLANI matches again. double_next_a9 advances Kano without a match.
    return ([12,16,20] if low else [16,20,24]) if fighter==5 else []
