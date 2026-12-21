"""Sub-Zero ice clone: UMK3 rules with the retail command and shared art.

The supplied disc is MK3. Keep its differing predicates and CPU lifetime
explicit; UMK3 C is authoritative for the port. This is an offline oracle,
not evidence that the runtime clone process has been implemented.
"""
import hashlib
import struct
from pathlib import Path
from source_combat import check_executable

SOURCE = Path(__file__).resolve().parents[1] / 'build/reference/umk3/src'
KEEP = 0xfff


def verify(exe):
    base = check_executable(exe)
    def word(a):return struct.unpack_from('<I', exe, a-base+2048)[0]
    checks = {
        0x80096e5c:0x800669fc, 0x8002d13c:0x0c019249, 0x8002d140:0x34040004,
        0x80066a34:0x0c00a177, 0x80066a90:0x34040004,
        0x80066aa4:0x3405001b, 0x80066aac:0x3c050004,
        0x80066ab0:0x34a5cccc, 0x80066ab4:0x3c06fffa,
        0x80066ac0:0x34c6e667, 0x80066ac8:0x34076ccc,
        0x80066ad0:0x24420004, 0x80066ad8:0x34020003,
        0x80066ae4:0x0c00b750, 0x80066b0c:0x3405001a,
        0x80066b1c:0x34040003,
        0x80066bc4:0x3042ffbf, 0x80066bdc:0x0c014384,
        0x80066c10:0xac6204bc, 0x80066c18:0x2405fffd,
        0x80066c28:0x34040001, 0x80066c8c:0x3410002a,
        0x80066c9c:0x34100040, 0x80066d00:0x34040006,
        0x80066d58:0x34040004, 0x80066d68:0x34040003,
        0x80066e14:0x24420003, 0x80066e5c:0x2442fffd,
        0x80066f8c:0x00021cc3, 0x80066f90:0x00021483,
        0x80066fd4:0x00021cc3, 0x80066fd8:0x00021483,
        0x80067104:0x0c00a246, 0x80067100:0x24a53cd0,
        0x8002f408:0x2c420100, 0x8002f42c:0x34020610,
        0x800282ac:0x30630001, 0x800282b0:0x14600002,
        0x800282b4:0x34028000, 0x800282b8:0x34024000,
        0x80063cd8:0x0c00d83c, 0x80063cdc:0x34040003,
        0x80063ce0:0x0c01c895, 0x80063ce4:0x34040005,
        0x80063ce8:0x0c018f40}
    for a, expected in checks.items():
        assert word(a)==expected, (hex(a),hex(word(a)),hex(expected))
    sounds=struct.unpack_from('<6H',exe,word(0x80097798+4*4)-base+2048)
    assert sounds==(197,198,199,200,201,202)
    raw=struct.unpack_from('<HHIII14H',exe,0x8009cb94-base+2048)
    assert raw[:5]==(128,128,1,0x8002f3e0,0x8002d134)
    assert raw[5:]==(20,8,7,0,0,0,0,9,7,0,0,0,0,0)
    # Guard against accidentally importing MK3's behavior when modifying
    # this oracle. These branches are present in the referenced UMK3 source.
    moves=(SOURCE/'MOVES.C').read_text();props=(SOURCE/'MKPROP.C').read_text()
    react=(SOURCE/'MKREACT.C').read_text();ani=(SOURCE/'MKANI.C').read_text()
    for fragment in ['get_his_p_hit(current_proc)>=1',
        'get_tsl(l_sz_decoy,current_proc->pa8)<(0x40*4)',
        'get_his_action(current_proc)==ACT_FROZEN']:
        assert fragment in moves
    for fragment in ['(long)current_proc->a11<SCX(0x5)',
        '(is_he_joy()==SYSTEM_CARRY_SET)?0x2a:0x20',
        'is_he_blocking(&temp,0)==SYSTEM_CARRY_SET || is_jade_protected()==SYSTEM_CARRY_SET',
        'shake_collision_check(6);','animate2(obj_decoy,obj->oshape);']:
        assert fragment in props
    assert 'his_ochar_sound(5);' in react
    assert 'pa0->oxpos.pos=pa8->oxpos.pos;' in ani and 'pa0->oypos.pos=pa8->oypos.pos;' in ani
    return dict(command=dict(move='subzero-clone',address='0x8009cb94',callback='0x8002d134',
        predicate='0x8002f3e0',legal_buttons=128,transfer=1,window_ticks=20,
        facing_right=[7,8],facing_left=[7,9]),
        instructions={hex(a):hex(v) for a,v in checks.items()},
        sound_events=dict(create_and_death=201,freeze=202),
        body_propell=4,owner_entry='0x800669fc',child_entry='0x80066b3c',
        umk3=dict(victim_hit_limit_exclusive=1,cooldown_ticks=256,forbid_frozen=True,
            minimum_integer_gap=4,collision_fields=dict(human=42,cpu=32),
            blocking_immune=True,shake_cycles=6,shake_half_fields=3,delete_delay=3),
        retail_differences=['No victim hit-count guard in q_sz_decoy',
            'No close-gap creation rejection in decoy_proc',
            'Human/CPU collision loops are64/42 fields instead of UMK3 C42/32',
            'No blocking/Jade exclusion at decoy_collision_check entry'],
        source_sha256={n:hashlib.sha256((SOURCE/n).read_bytes()).hexdigest()
            for n in ['MOVES.C','MKPROP.C','MKUTIL.C','MKANI.C','MKREACT.C']},
        source='MOVES q_sz_decoy/sz_lp_close; MKPROP prop_do_sz_decoy/decoy_proc/decoy_collision_check; MKUTIL flight_call; MKANI init_anirate/next_anirate; MKREACT r_decoy_freeze')


def eligible(elapsed, victim_hits=0, frozen=False):
    return elapsed>=256 and victim_hits<1 and not frozen


def owner(fighter, initial_y=0):
    """Relative native16.16 Y, before/after global physics on each field.

    Initial integer Y may be airborne; ground_player changes integer only.
    Facing is resolved by air_init_special, and away_x_vel chooses the same
    opponent side for the negative horizontal velocity below.
    """
    ring=fighter.animation(27)[1:]
    assert ring==[0x1ac0,0x1aac,0x1a98,0x1a84,0x1a70,0x1a5c,0x1a48]
    land_pose=fighter.animation(26)[0];y=initial_y
    if y>>16>0:y &= 65535
    vy=-0x51999;rows=[];landing=None
    for age in range(256):
        pose=KEEP if age==0 else ring[((age-1)//3)%len(ring)]
        if age and y>>16>=0:
            landing=age;y&=65535
            for n in range(3):rows.append(dict(age=age+n,pose=land_pose,y=y,post_y=y,vx=0,vy=0,write=n==0,land=True))
            break
        vy+=0x6ccc;post=y+vy
        rows.append(dict(age=age,pose=pose,y=y,post_y=post,vx=-0x4cccc,vy=vy,
            write=age>0 and (age-1)%3==0,land=False))
        y=post
    assert landing is not None
    return dict(fields=rows,landing=landing,return_field=len(rows),animation=27,rate=3,
        entry_velocity_y=-0x51999,gravity=0x6ccc,away_velocity=0x4cccc,
        landing_pose=land_pose,landing_fields=3)


def child(x=0,y=0,face=False,cpu=False,hit=None,boss=False,gap=100):
    """Native process wakes; collision uses check_x before same-wake shake.

    Full roots and the owner's actual object image are captured at child
    dispatch. No first-stance pose replacement is permitted. A contact or
    ordinary expiration keeps the object three more fields, with no checks.
    """
    if gap<4:return dict(fields=[],delete=0,reason='close-gap',freeze_blast=[0])
    rows=[];end=10+(32 if cpu else 42);finish=None;reason=None
    for age in range(160):
        check=not boss and 10<age<=end+36
        check_x=x
        if age<10:x+=(3 if face else -3)*65536
        if finish is None:
            if boss and age==10:finish=age;reason='boss'
            elif check and age==hit:finish=age;reason='contact'
            elif age==end+36:finish=age;reason='expired'
            elif age>=end and (age-end)%3==0:
                x+=(3 if (age-end)%6==0 else -3)*65536
        if finish is not None and age>=finish+3:
            return dict(fields=rows,delete=age,reason=reason,freeze_blast=[0,finish],death=finish)
        rows.append(dict(age=age,x=x,y=y,check_x=check_x,check=check and (finish is None or finish==age),
            dying=finish is not None,death_sound=finish==age))
    raise AssertionError('clone process did not terminate')


def squeeze(box):
    left,top,right,bottom=box
    dx=abs(right-left);dy=abs(bottom-top)
    sx=(dx>>3)+(dx>>2);sy=(dy>>3)+(dy>>2)
    return left+sx,top+sy,right-sx,bottom-sy


def collision(clone_box,victim_box,blocking=False,jade=False):
    if blocking or jade:return False
    l,t,r,b=squeeze(clone_box);vl,vt,vr,vb=victim_box
    return not (l>vr or t>vb or r<vl or b<vt)


def recover(fighter):
    return dict(verify(fighter.executable),model_only=True,runtime_enabled=False,
        owner_ground=owner(fighter),child_human=child(),child_cpu=child(cpu=True),
        collision='3/8 shrink on each side of both axes of the captured image multipart bounds; defender unsqueezed; inclusive overlap; no STRKTBL',
        picture='copies actual current owner object image and flags without M_FIGHTER; full roots and face copied; frozen palette',
        reaction='r_decoy_freeze -> freeze blast + owner ochar sound5 -> shared r_freeze (UMK3 156 fields)')


if __name__=='__main__':
    import json
    from psx_assets import Disc,Fighter
    root=Path(__file__).resolve().parents[1]
    d=Disc(next((root/'assets/ps1-data').glob('*Track 01*.bin')))
    f=Fighter(d.get('SUBZERO/SUBZERO.BIN'),d.get('MK3.EXE'));d.file.close()
    data=recover(f);(root/'build/actors/clone-recovery.json').write_text(json.dumps(data,indent=2)+'\n')
    print('Recovered clone:',data['command'],'owner return',data['owner_ground']['return_field'],
        'child deletes',data['child_human']['delete'],data['child_cpu']['delete'])


def export(out, fighter, atlas, allocate):
    """Reuse the native controlled-flight ABI; land against the live Y root."""
    import json
    verify(fighter.executable)
    ring=fighter.animation(27)[1:];data=[];y=0;vy=-0x51999
    for age in range(64):
        picture=KEEP if not age else atlas[ring[((age-1)//3)%len(ring)]]
        vy+=0x6ccc;post=y+vy
        data.append(struct.pack('<HihHhHH',picture|(0x2000 if age else 0),-0x4cccc,
            y//65536,y&65535,post//65536,post&65535,picture|0x8000))
        y=post
    stream=allocate(b''.join(data));rule=allocate(struct.pack('<IBBBB',stream,64,255,64|4,27))
    (out/'psx_clone_assets.h').write_text('#pragma once\n'+f'#define PSX_CLONE_RULES {rule}UL\n')
    report=recover(fighter);report.update(model_only=False,runtime_enabled=True,rule=rule,stream=stream,
        fields=64,landing='live integer floor; shared three-field angle landing')
    (out/'clone-recovery.json').write_text(json.dumps(report,indent=2)+'\n')
