"""Sub-Zero sky ice, recovered from UMK3 C and the supplied retail instructions.

Native-coordinate rules for the shared caster and independent projectile path.
Runtime evidence lives in sky-ice.json and the matched-ROM AVR reports.
"""
import struct
from source_combat import check_executable,STRIKE_TABLES
from source_casts import actor_events

COMMANDS=(('on',0x8009c2d4,0x8002d3d4),('behind',0x8009c2f0,0x8002d3f4),('front',0x8009c30c,0x8002d414))


def verify(exe):
    base=check_executable(exe)
    def word(a):return struct.unpack_from('<I',exe,a-base+2048)[0]
    checks={0x8002c218:0x24c6c2d4,0x8002c254:0x24c6c2f0,0x8002c288:0x24c6c30c,
        0x8002c240:0x0c00b0b5,0x8002c274:0x0c00b0b5,0x8002c2a8:0x0c00b0b5,
        0x8006d788:0x0c0145af,0x8006d78c:0x00002821,
        0x8006d794:0x34040002,0x8006d7ac:0x34040003,
        0x8006d7b8:0x34040003,0x8006d7bc:0x0c014709,
        0x8006d840:0x2442fe91,0x8006d83c:0x34040008,
        0x8006d860:0x34425999,0x8006d86c:0x2463ff5d,
        0x8006d87c:0x244200d9,0x8006d894:0x34050012,
        0x8006d8b4:0x34426666,0x8006d8c0:0x34040003}
    for a,v in checks.items():assert word(a)==v,(hex(a),hex(word(a)),hex(v))
    entries=[word(0x80096ee4+i*4) for i in (5,6,7)]
    assert entries==[0x8006d728,0x8006d678,0x8006d6d0]
    rows=[]
    for variant,a,callback in COMMANDS:
        w=struct.unpack_from('<13H',exe,a-base+2048)
        right=list(reversed([n for n in w[1:7] if n]));left=list(reversed([n for n in w[7:13] if n]))
        assert left==[{8:9,9:8}.get(n,n) for n in right]
        assert word(callback+8)==0x0c01a2e4 and word(callback+12)==0x34040005+len(rows)
        rows.append(dict(variant=variant,address=hex(a),callback=hex(callback),window_ticks=w[0],legal_buttons=16,facing_right=right,facing_left=left))
    table=word(STRIKE_TABLES+4*4);address=word(table+18*4)
    strike=struct.unpack_from('<hhhhHHH',exe,address-base+2048)
    assert strike==(23,63,48,126,0x2c05,0,1),strike
    sounds=struct.unpack_from('<6H',exe,word(0x80097798+4*4)-base+2048)
    assert sounds==(197,198,199,200,201,202),sounds
    return dict(commands=rows,animation=65,strike_address=hex(address),strike_raw=list(strike),sound_events=list(sounds[:4]),actor_entry='0x8006d750',projectile_entry='0x8006d7e0',
        release=21,actor_return=48,drop_delay=8,initial_y_below_ceiling=-367,drop_y_adjust=217,
        drop_velocity=0x95999,impact_velocity=0x36666,ground_offset=-163,strike=18,
        source='MOVES sz_hp_close/sky_ice_xfer; MKZAP doice5/sky_ice_proc; MKANI double_next_a9/find_part2',
        clone_exclusion='reject matching PID_DECOY owner oid; unrelated decoy process does not exclude',
        instructions={hex(a):hex(v) for a,v in checks.items()})


def actor(fighter):
    verify(fighter.executable)
    def expand(p,rate):return [pose for pose,t in actor_events(fighter,p,rate,65) for _ in range(t)]
    intro=expand(0,3);windup=expand(1,2);post=expand(2,3)
    assert len(intro)==9 and len(windup)==12 and len(post)==18
    retract=[p for p in reversed(fighter.animation(65,0)) for _ in range(3)]
    return intro+windup+post+retract


def projectile(fighter,ceiling,ground,fraction=0,hit=None):
    """One record per native sleep, before then after display_object_lists.

    hit is a projectile wake, relative to creation. Collision runs before the
    floor test, and impact suppresses subsequent strike checks immediately.
    """
    assert 0<=fraction<65536 and (hit is None or hit>=9)
    frames=fighter.animation(65,3);fall,*impact=frames
    y=(ceiling-367)*65536+fraction;velocity=0;result=[];break_age=None;break_start=None
    for age in range(256):
        pose=fall;check=False;sound=None
        if age==8:
            y+=217*65536;velocity=0x95999;sound=1
        if age>=9 and break_age is None:
            check=True
            if age==hit:
                velocity=0x36666;break_age=age;break_start='contact';sound='2-or-3'
            elif y>>16>=ground-163:
                velocity=0;y=(ground-163)*65536+(y&65535);break_age=age;break_start='floor'
        if break_age is not None:
            n=(age-break_age)//3
            if n>=len(impact):return dict(fields=result,delete=age,break_age=break_age,break_start=break_start)
            pose=impact[n]
        before=y;y+=velocity
        result.append(dict(age=age,pose=pose,y=before,post_y=y,velocity=velocity,check=check,sound=sound))
    raise AssertionError('sky ice did not terminate')


def recover(fighter,arenas):
    return dict(verify(fighter.executable),model_only=True,actor_fields=actor(fighter),
        projectile_frames=fighter.animation(65,3),stages=[dict(stage=i,ceiling=a.ceiling,ground=a.ground,
            miss=projectile(fighter,a.ceiling,a.ground)) for i,a in enumerate(arenas)])

if __name__=='__main__':
    import json
    from pathlib import Path
    from psx_assets import Disc,Fighter
    from psx_backgrounds import Arena
    root=Path(__file__).resolve().parents[1];d=Disc(next((root/'assets/ps1-data').glob('*Track 01*.bin')));e=d.get('MK3.EXE')
    data=recover(Fighter(d.get('SUBZERO/SUBZERO.BIN'),e),[Arena(d,e,i) for i in range(11)]);d.file.close()
    (root/'build/actors/sky-ice-recovery.json').write_text(json.dumps(data,indent=2)+'\n')
    print('Recovered native sky ice:',len(data['actor_fields']),'actor fields;',len(data['stages']),'arena trajectories; runtime evidence is in sky-ice.json')
