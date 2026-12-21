"""Sektor's two MKZAP rockets: rocket1_proc, rocket2_proc and rocket_hunt.

Integer models of the native process, one entry per sleep. The runtime uses
the same 32-bit steps; tools/check_rockets.py compares it with these.
"""
import struct
from source_combat import check_executable

START,FAST,LIMIT=0x33333,0x59999,0xb3333
HOMING=0x4cccc
RISE=0x8800
# rocket_routines: 8 sleeps level, 16 climbing, then at most 128 hunting.
CLIMB,HUNT,LAST=8,24,24+128
AIM_Y=54


def verify(exe):
    base=check_executable(exe)
    def word(a):return struct.unpack_from('<I',exe,a-base+2048)[0]
    checks={0x8006ac34:0x34040003,0x8006ac48:0x34040004,0x8006ac6c:0x34a59999,0x8006ac78:0x34a53333,
        0x8006ac80:0x34060003,0x8006ac88:0x34050012, # straight rocket
        0x8006ad94:0x34a5cccc,0x8006ad98:0x34060003,0x8006ada4:0x34020080,0x8006adbc:0x34020012, # homing
        0x8006afc8:0x24500036,0x8006afd8:0x28420006,
        0x80027fd0:0x00041043,0x80027fdc:0x00051043,0x8006b4e4:0x34040005}
    for a,w in checks.items():assert word(a)==w,(hex(a),hex(word(a)),hex(w))
    table=struct.unpack_from('<IHHIHHIHH',exe,0x80096f64-base+2048)
    assert table==(0x8006b340,0x2b84,8,0x8006b2c8,0x8800,16,0x8006af84,0x2b84,0x3333),table
    return dict(source='MKZAP.C rocket1_proc/rocket1_flight_call/rocket2_proc/rr_up/rocket_hunt/rocket_explode/point_rocket',
        instructions={hex(a):hex(w) for a,w in checks.items()},routines='0x80096f64')


def length(a,b):
    """get_rough_hypotenuse."""
    a,b=abs(a),abs(b)
    return a+(b>>1) if a>b else b+(a>>1)


def divide(a,b):return abs(a)//b*(-1 if a<0 else 1)


def straight(velocity):
    """rocket1_flight_call, after each sleep; signed object velocity."""
    velocity+=velocity>>4
    return max(-LIMIT,min(LIMIT,velocity))


def hunt(x,y,vx,vy,tx,ty):
    """One rocket_hunt pass on integer roots; None means explode now."""
    dx,dy=tx-x,ty-y+AIM_Y
    if length(dx,dy)<6:return None
    dx*=START;dy*=START
    h=length(dx,dy)>>16
    dx=divide(dx,h)+vx-(vx>>4);dy=divide(dy,h)+vy-(vy>>4)
    h=length(dx,dy)>>16
    return divide(dx,h)*5,divide(dy,h)*5


def direction(vx,vy):
    """point_rocket: projectile script part, zero based."""
    x,y=abs(vx),abs(vy)
    part=0 if y>=(7*x)>>1 else 1 if y>=x else 2 if x<=(7*y)>>1 else 3
    return part+(4 if vy>0 else 0)
