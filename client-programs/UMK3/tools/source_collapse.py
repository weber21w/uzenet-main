"""MKCANNED collapse_on_ground: native thud sleeps then a permanent floor pose.

The supplied MK3 executable's body adjustments accompany its artwork. Liu's
Y adjustment is +2 there; the UMK3 C table has -2 for its different artwork.
"""
import struct
from source_combat import check_executable,script

NATIVE_IDS=(0,4,1,13,7,8,5,14)
ADJUSTS=((-56,0),(-67,0),(-61,5),(-63,2),(-47,4),(-47,4),(-70,-3),(-47,4))


def verify(exe):
    base=check_executable(exe)
    expected={0x800760c4:0x34420400,0x800760c8:0x0c013bf6,
        0x800760d8:0x34040004,0x800760e0:0x3405003f,
        0x800760e8:0x3404001e,0x800760ec:0x0c014371,
        0x8007610c:0x24217a1c,0x80076128:0x0c014678,
        0x80076130:0x0c018b63,0x8007613c:0x2403ffef,
        0x80076144:0x0c00a2e2}
    for a,v in expected.items():
        assert struct.unpack_from('<I',exe,a-base+2048)[0]==v,hex(a)
    values=[struct.unpack_from('<hh',exe,0x80097a1c+n*4-base+2048) for n in NATIVE_IDS]
    assert tuple(values)==ADJUSTS
    return dict(entry='0x8007609c',thud_animation=63,rate=4,noedge=True,
        adjustment_table='0x80097a1c',adjustments=values,clear_shadow=True,
        source='MKCANNED collapse_on_ground; supplied PS1 animation/body offsets',
        instructions={hex(a):hex(v) for a,v in expected.items()})


def recipe(fighter,slot):
    poses=script(fighter,63,0,4)
    assert len(poses)==(6,6,6,7,6,4,7,6)[slot]
    assert all(not dx and not flip for p,t,dx,flip in poses)
    stream=[(p,0,0) for p,t,dx,flip in poses for _ in range(t)]
    writes=[n==0 for p,t,dx,flip in poses for n in range(t)]
    motion=[(0,0)]*len(stream)
    dx,dy=ADJUSTS[slot]
    stream.append((script(fighter,30,1,1)[-1][0],0,0))
    # Last record is a one-time position event, not a velocity/flight sample.
    motion.append((dx*65536,dy*65536));writes.append(True)
    return dict(kind=55,short=0,animation=63,landing=0,getup=len(stream),
        length=len(stream),stream=stream,motion=motion,velocity=0,flight=None,
        floor=len(stream)-1,adjust=[dx,dy],writes=writes)
