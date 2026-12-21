"""Kano knife swipe: MKSTAT/MKREACT and supplied SCUS_94201 code/data.

This disc's SMOVE has no predicate. The external UMK3 ct_*2 assembly is
unavailable, so q_kano_swipe must not be attached to it by guesswork.
"""
import struct
from source_combat import check_executable, script, STRIKE_TABLES


def recover(exe, fighter):
    base=check_executable(exe)
    def word(a):return struct.unpack_from('<I',exe,a-base+2048)[0]
    expected={
        0x8002cf5c:0x0c01da9a, 0x8002cf60:0x3404000a,
        0x80077380:0x34020117, 0x80077388:0x0c00ba7e,
        0x80077390:0x0c01c85e, 0x80077394:0x00002021,
        0x800773a8:0x34020004, 0x800773ac:0xa4620484,
        0x800773b0:0x34020012, 0x800773b4:0x0c014ef3,
        0x800773bc:0x0c014618, 0x800773c0:0x34040002,
        0x800773e4:0x8c440048, 0x800773e8:0x0c013ec9,
        0x800773f0:0x34040004, 0x800773fc:0x34020618,
        0x80077400:0x0c014618, 0x80077410:0x34040008,
        0x80077414:0x0c009c80, 0x80077418:0xa4400484,
        0x8007741c:0x0c014618, 0x80077420:0x34040004,
        0x80077424:0x0c00aab9,
        0x800613bc:0x0c0185e6, 0x800613cc:0x34050020,
        0x800613d8:0x3c060004, 0x800613e4:0x34c6cccc,
        0x800613ec:0x34040008, 0x800613f0:0x3c030003,
        0x800613fc:0x34633333, 0x80061400:0x0c018885,
    }
    for a,v in expected.items():assert word(a)==v,(hex(a),hex(word(a)),hex(v))
    assert word(0x80097b18+10*4)==0x80077368
    table=word(STRIKE_TABLES)
    address=word(table+0x12*4)
    raw=struct.unpack_from('<hhhhHHH',exe,address-base+2048)
    assert raw==(109,20,75,67,0x1c01,0x1a03,1)
    assert word(0x80096b88+0x1c*4)==0x8006138c
    parts=[script(fighter,65,part,rate) for part,rate in enumerate((2,4,4))]
    assert [[hex(p) for p,_,_,_ in part] for part in parts]==[
        ['0x224c','0x2260','0x2274'],
        ['0x1a14','0x1a28','0x1a14','0x1a3c'],
        ['0x1a50','0x1a64','0x1a50','0x1a78']]
    poses=[]
    for part in parts[:2]:
        for pose,ticks,dx,flip in part:
            assert dx==flip==0
            poses.extend([pose]*ticks)
    poses.extend([poses[-1]]*8)
    for pose,ticks,dx,flip in parts[2]:
        assert dx==flip==0
        poses.extend([pose]*ticks)
    assert len(poses)==46
    return dict(move='kano-swipe',engine_slot=1,animation=65,strike=18,
        address=hex(address),raw_strike=list(raw),box=list(raw[:4]),flags=raw[6],
        reaction=53,native_reaction=28,block_reaction=1,damage=26,chip=3,
        parts=parts,poses=poses,collision_pose=parts[0][-1][0],start=6,end=6,
        power=4,power_end=22,length=46,control_field=47,sound='ST_KANO_AX',
        executable_callback='0x80077368',reaction_callback='0x8006138c',
        source=['MKSTAT.C stat_do_kano_swipe','MKREACT.C r_kano_swipe/stumble_back_vel'],
        limitations='Supplied MK3 SMOVE predicate is zero; UMK3 external command table association is unavailable.')
