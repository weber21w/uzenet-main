"""Recover commands from the supplied MK3 executable using MOVES.H's SMOVE.

Addresses belong to SCUS_94201. Callback wrappers were identified from their
do_zap/do_body_prop argument IDs, as defined by MKZAP.H and MKPROP.H.
Command entries run newest-to-oldest; SW_UP/DOWN/LEFT/RIGHT are 6/7/8/9.
"""
import hashlib
import struct

EXE_SHA256 = 'd8a0a07b40a630256e5da4c7205a5708fdec1f05d759a0b40dd861e26257eaf3'


def recover(executable):
    assert hashlib.sha256(executable).hexdigest() == EXE_SHA256
    base = struct.unpack_from('<I', executable, 0x18)[0]
    rows = []
    for name, address, routine in [
        ('kano-swipe', 0x8009c624, 0x8002cf54),
        ('kano-knife', 0x8009c650, 0x8002d334),
        ('subzero-ice', 0x8009cbc0, 0x8002d4b4),
        ('liu-fireball', 0x8009d6a8, 0x8002d5f4),
        ('liu-low-fireball', 0x8009d708, 0x8002d614),
        ('sonya-square', 0x8009cdf0, 0x8002d214),
        ('liu-flying-kick', 0x8009d64c, 0x8002d254),
        ('liu-bicycle-kick', 0x8009d6d8, 0x8002d234),
        # Stryker: do_zap 0x1a/0x19 wrappers and do_body_prop 0x12/0x11.
        ('stryker-low-grenade', 0x8009d190, 0x8002d674),
        ('stryker-high-grenade', 0x8009d218, 0x8002d654),
        ('stryker-baton-trip', 0x8009d1bc, 0x8002d2d4),
        ('stryker-baton-toss', 0x8009d134, 0x8002d2b4),
    ]:
        p1, p2, transfer, predicate, callback, *words = struct.unpack_from(
            '<HHIII14H', executable, address-base+2048)
        assert p1 == p2 and callback == routine
        right = [x for x in words[1:7] if x]
        left = [x for x in words[7:13] if x]
        assert left == [{8: 9, 9: 8}.get(x, x) for x in right]
        rows.append(dict(move=name, address=hex(address), callback=hex(callback),
            legal_buttons=p1, transfer=transfer, predicate=hex(predicate), window_ticks=words[0],
            facing_right=list(reversed(right)), facing_left=list(reversed(left))))
    words = struct.unpack_from('<13H', executable, 0x8009c2b8-base+2048)
    assert words == (24, 9, 7, 0, 0, 0, 0, 8, 7, 0, 0, 0, 0)
    rows.append(dict(move='sonya-ring', address='0x8009c2b8', window_ticks=24,
        legal_buttons=128, facing_right=[7, 9], facing_left=[7, 8],
        source_caller='MOVES.C sonya_lp_close, executable 0x8002b764'))
    words = struct.unpack_from('<13H', executable, 0x8009c280-base+2048)
    assert words == (32,7,8,8,0,0,0,7,9,9,0,0,0)
    for address,expected in ((0x8002b6c4,0x34040020),
            (0x8002b6cc,0x24c6c280),(0x8002b6d0,0x0c00b921),
            (0x8002b700,0x3402061a),(0x8002d0dc,0x0c019249),
            (0x8002d0e0,0x34040001)):
        assert struct.unpack_from('<I',executable,address-base+2048)[0]==expected
    rows.append(dict(move='sonya-bike',address='0x8009c280',window_ticks=32,
        legal_buttons=32,facing_right=[8,8,7],facing_left=[9,9,7],
        source_caller='MOVES.C sonya_hk_close, executable 0x8002b6bc',
        callback='0x8002d0d4',body_propell=1,rejected_victim_action=0x061a,
        implemented=True))
    # MOVES.C robo1 close routines. Records are newest-to-oldest directions.
    for name,address,button,window,right,routine in (
            ('sektor-homing-rocket',0x8009c14c,16,22,[8,7,9],0x8002c9e4),
            ('sektor-rocket',0x8009c130,128,32,[9,9],0x8002c92c),
            ('sektor-teleport',0x8009c1a0,64,24,[9,9],0x8002ca90),
            # robo2_lk_close and robo2_block: back back LK, forward down block.
            ('cyrax-net',0x8009c168,64,32,[8,8],0x8002cb24),
            ('cyrax-teleport',0x8009c1bc,8,24,[7,9],0x8002c6ec),
            ('cyrax-air-grab',0x8009c1d8,8,24,[9,7],0x8002c6ec),
            # robo2_hk_close: HK closes with LK held over 0x10 ticks; not
            # after two hits, nor on a netted opponent.
            ('cyrax-bomb-full',0x8009c1a0,96,24,[9,9],0x8002c804),
            ('cyrax-bomb-mid',0x8009c184,96,24,[8,8],0x8002c804),
            # Smoke (MK3): back back LP throws the spear (do_zap 0x1e),
            # forward forward LK is the robots' teleport punch (body propel 8)
            # and up up run turns him invisible (do_stationary STAT_INVISO).
            ('smoke-spear',0x8009c5d4,128,20,[8,8],0x8002d6d4),
            ('smoke-teleport',0x8009c48c,64,24,[9,9],0x8002d1b4),
            ('smoke-inviso',0x8009c604,12,40,[6,6],0x8002cf94)):
        if name.startswith('smoke'):
            # SMOVE header: legal buttons twice, transfer, predicate, callback.
            p1,p2,_,_,callback=struct.unpack_from('<HHIII',executable,address-16-base+2048)
            assert p1==p2==button and callback==routine,name
        words=struct.unpack_from('<13H',executable,address-base+2048)
        left=[{8:9,9:8}.get(x,x) for x in right];pad=[0]*(6-len(right))
        assert words==(window,*right,*pad,*left,*pad),(name,words)
        rows.append(dict(move=name,address=hex(address),window_ticks=window,legal_buttons=button,
            facing_right=right[::-1],facing_left=left[::-1],source_caller='MOVES.C executable '+hex(routine)))
    for address,expected in ((0x8002f5c8,0x8c620440),(0x8002f5d0,0x94420488),(0x8002f5d8,0x2c420002)):
        assert struct.unpack_from('<I',executable,address-base+2048)[0]==expected
    next(c for c in rows if c['move']=='subzero-ice')['victim_hit_limit_exclusive']=2
    from source_sky_ice import verify as sky_verify
    for c in sky_verify(executable)['commands']:
        rows.append(dict(c,move='subzero-sky-'+c['variant']))
    from source_clone import verify as clone_verify
    rows.append(clone_verify(executable)['command'])
    return rows


def runtime_programs(commands):
    """Six rows per supported fighter, preserving MOVES switch priority.

    flags: oldest-of-three1, Sub-Zero victim-hit guard2, bike-release victim guard4;
    custom predicates: leg8, slide16, LK release32, Kano roll guard64;128 permits airborn_xfer. Results retain the
    existing action ABI. Two appended bytes select ground/air variants before
    fighter visits. All button bits here are the internal mapped keys.
    """
    rows={c['move']:c for c in commands}
    def motion(name,trigger,result,flags=0):
        c=rows[name];history=0
        for direction in c['facing_right']:history=(history<<4)|{6:4,7:2,8:3,9:1}[direction]
        legal=sum(port for native,port in [(16,256),(128,1024),(32,1),(64,2048),(8,512),(4,32768)] if c['legal_buttons']&native)
        return dict(name=name,history=history,mask=(1<<(len(c['facing_right'])*4))-1,legal=legal,trigger=trigger,window=c['window_ticks'],result=result,flags=flags)
    def custom(name,result,flags):return dict(name=name,history=0,mask=0,legal=0,trigger=0,window=0,result=result,flags=flags)
    charge=custom('kano-charge-release',12,32|64)
    charge.update(window=81,legal=65535)
    liu_charge=custom('liu-bicycle-kick',12|128,32)
    liu_charge.update(window=128,legal=2048)
    programs=[
        [charge,motion('kano-swipe',256,13),motion('kano-knife',256,11)],
        [custom('subzero-slide',12,16),motion('subzero-clone',1024,12|64,128),motion('subzero-sky-on',256,11|64),motion('subzero-sky-behind',256,11|128,1),motion('subzero-sky-front',256,11|192,1),motion('subzero-ice',1024,11,2)],
        [motion('sonya-bike',1,12|128,1|4),motion('sonya-ring',1024,11),custom('sonya-leg-grab',12|64,8),motion('sonya-square',256,12)],
        [liu_charge,motion('liu-fireball',256,11,128),motion('liu-low-fireball',1024,11|128),motion('liu-flying-kick',1|2048,12)],
        [motion('sektor-homing-rocket',256,11,1),motion('sektor-rocket',1024,11),motion('sektor-teleport',2048,12,2|128)],
        [motion('cyrax-net',2048,11),motion('cyrax-teleport',512,12),motion('cyrax-bomb-full',1,11,2),motion('cyrax-bomb-mid',1,11,2),motion('cyrax-air-grab',512,12)],
        [motion('stryker-baton-trip',1024,12),motion('stryker-low-grenade',1024,11),motion('stryker-high-grenade',256,11),motion('stryker-baton-toss',1,12|64)],
        [motion('smoke-spear',1024,11),motion('smoke-teleport',2048,12,2|128),motion('smoke-inviso',32768,12)]]
    assert all((r['result']&~63)==0 for n in (0,2,4) for r in programs[n] if (r['result']&63)==11), 'Only Sub-Zero and Liu cast producers own variant bits'
    # Preserve the old runtime decode as exported data. Airborne transfers
    # select their variant at switch dispatch, before either fighter visits.
    for slot,program in enumerate(programs):
        for row in program:
            kinds=[]
            for air in (False,True):
                result=row['result']|(64 if air and row['flags']&128 else 0)
                action=result&63;fighter=(1,2,3,5,6,4,7,8)[slot]
                if action==11:
                    kind=(12 if result&128 else 16 if result&64 else 0) if fighter==5 else 16+(result>>6) if result>>6 else 0
                elif action==12:kind=(15 if fighter==5 else 13) if result&128 else 14 if result&64 else 0
                elif action==13:kind=12
                else:raise AssertionError(('Unknown special action',action))
                kinds.append(kind)
            # Sektor's rockets select their flight by kind; his teleport is
            # one program on the ground and in the air.
            if row['name']=='sektor-homing-rocket':kinds=[1,1]
            if row['name'] in ('sektor-teleport','cyrax-teleport','smoke-teleport'):kinds=[0,0]
            # Smoke's invisibility is rush kind 12, his PSX_INVISO_PROGRAM.
            if row['name']=='smoke-inviso':kinds=[12,12]
            # Cyrax's bombs: strike kinds 13 (mid) and 14 (full) pick bomb3's cast.
            if row['name']=='cyrax-bomb-full':kinds=[14,14]
            if row['name']=='cyrax-bomb-mid':kinds=[13,13]
            if row['name']=='cyrax-air-grab':kinds=[20,20]
            # Stryker's grenades share his own bomb33 cast; kind 1 picks the
            # high flight (13 and up would pick Cyrax's bomb cast).
            if row['name']=='stryker-low-grenade':kinds=[0,0]
            if row['name']=='stryker-high-grenade':kinds=[1,1]
            row['kind']=[16,16] if row['name']=='subzero-clone' else kinds
    empty=custom('end',0,0);empty['kind']=[0,0]
    packed=b''.join(struct.pack('<4H5B',*[r[k] for k in ('history','mask','legal','trigger','window','result','flags')],*r['kind']) for p in programs for r in p+[empty]*(6-len(p)))
    assert len(packed)==len(programs)*6*13
    return programs,packed
