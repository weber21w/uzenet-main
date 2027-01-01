"""Cyrax's jumping body slam: UMK3 rules and separately pinned MK3 evidence."""
import struct
from source_combat import check_executable,script
from source_object_flags import function

VX=0x19999
VY=-0x146666
GRAVITY=0x16199
START=13
HOLD=14
BODY_FLAG=4


def verify(exe):
    base=check_executable(exe)
    checks={0x80073b20:0x34040003,0x80073b28:0x34040004,
        0x80073b50:0x34c69999,0x80073b58:0x3463999a,
        0x80073b60:0x34426199,0x80073b78:0x34040001,
        0x80073bcc:0x00000000,0x80073be4:0x2442000d,
        0x80073c4c:0x3404000e,0x80073cac:0xac82000c,
        0x80073cbc:0xac820010,0x800732ac:0x34040020}
    for a,w in checks.items():
        actual=struct.unpack_from('<I',exe,a-base+2048)[0]
        assert actual==w,(hex(a),hex(actual),hex(w))
    body=function('MKSLAM.C','robo2_slam')
    assert 'obj->ograv.pos=SCY(0x1a000);' in body
    assert 'do_backup();' in body and 'process_sleep(14);' in body
    stick=function('MKSLAM.C','stick_him_with_me')
    assert 'oxvel.pos=obj->oxvel.pos;' in stick and 'oyvel.pos=obj->oyvel.pos;' in stick
    assert 'match_ani_points' not in stick
    victim=function('MKSLAM.C','thrown_by_robo2')
    assert victim.index('set_half_damage(obj);')<victim.index('damage_to_me(0x1a,obj);')
    assert 'current_proc->pdata.p_hit++;' in victim
    reducer=function('MKJOY.C','bar_reducer')
    assert 'M_HALF_DAMAGE' in reducer and reducer.count('(*damage)>>=2;')==2
    from source_damage_freeze import verify_retail_half
    retail_half=verify_retail_half(exe)
    return dict(retail_half_evidence=retail_half,authority='UMK3 MKSLAM robo2_slam/thrown_by_robo2; MKANI ANI_ADJUSTX/double_next_a9; MKJOY bar_reducer',
        flight_start=START,velocity=VY,gravity=GRAVITY,away_velocity=VX,stop_height=13,
        still_sleeps=HOLD,backup_rate=2,raw_damage=26,protected_damage=13,combo_damage_counter=26,
        native_grab_adjust=4,first_pair=14,pair_rate=4,
        damage_version_note='Correct named half protection using supplied retail reducer; incomplete UMK3 C erroneously shifts both flags by two. https://ultimatemk.com/umk3strats/ lists Cyrax throw as8%.',
        supplied_mk3=dict(instructions={hex(a):hex(w) for a,w in checks.items()},
            raw_damage=32,backup=False,note='MK3 confirms jump physics and velocity copying; UMK3 C adds backup, protection and explicit hit/damage counters'))


def owner_program(attacker,fraction=0):
    """Independent process visits; physics adds gravity after both fighters."""
    rows=[];y=fraction;vy=0
    for pose,t,dx,flip in script(attacker,35,0,3):
        for n in range(t):rows.append(dict(pose=pose,write=n==0,dx=dx//8 if n==0 else 0,pre_y=y,post_y=y,vy=0,copy=False))
    assert len(rows)==9
    rows.extend(dict(rows[-1],write=False,dx=0) for _ in range(4))
    frames=attacker.animation(35,part=1);vy=VY;n=0
    while True:
        write=n>0 and (n-1)%4==0 and (n-1)//4<len(frames)
        pose=frames[min((n-1)//4,len(frames)-1)] if n else rows[-1]['pose']
        pre=y;copy=vy;vy+=GRAVITY;y+=vy
        rows.append(dict(pose=pose,write=write,dx=0,pre_y=pre,post_y=y,vy=vy,copied_vy=copy,copy=True))
        n+=1
        if y>>16>=13:break
    release=len(rows)
    rows.extend(dict(rows[-1],write=False,dx=0,pre_y=y,post_y=y,vy=0,copy=False) for _ in range(HOLD))
    duck=attacker.animation(4)
    for pose in reversed(duck):
        rows.extend(dict(pose=pose,write=True,dx=0,pre_y=fraction,post_y=fraction,vy=0,copy=False) for _ in range(2))
    return dict(rows=rows,release=release,backup=release+HOLD,owner_end=len(rows))
