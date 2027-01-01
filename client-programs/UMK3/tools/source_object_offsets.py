"""MKANI integer-only offsets after an independent object process transfer."""
import hashlib
from source_geometry import scale
from source_object_flags import SOURCE,function


def verify():
    body=function('MKANI.C','do_next_a9_frame')
    offset=body.split('case ANI_OFFSET_XY:',1)[1].split('break;',1)[0]
    assert 'obj->oflags & M_FLIPH' in offset
    assert 'obj->oxpos.u.intpos=offset+' in offset
    assert 'obj->oypos.u.intpos=offset+' in offset
    assert 'obj->oxpos.pos=' not in offset and 'obj->oypos.pos=' not in offset
    match=function('MKANI.C','match_ani_points')
    assert 'pa0->oxpos.pos=pa8->oxpos.pos;' in match
    assert 'pa0->oypos.pos=pa8->oypos.pos;' in match
    bike=function('MKPROP.C','bike_hit_call')
    assert 'match_him_with_me_f();' in bike
    for field in ('ograv','oxvel','oyvel'):
        assert f')->{field}.pos=obj->{field}.pos;' in bike
    assert 'match_ani_points(' in function('MKUTIL.C','match_him_with_me_f')
    return dict(source='MKANI.C ANI_OFFSET_XY and match_ani_points',
        source_sha256=hashlib.sha256((SOURCE/'MKANI.C').read_bytes()).hexdigest(),
        distinction='Initial match copies full roots; later animation offsets replace integer halves and retain the target fractions, using its current flip.')


def offset_root(owner,target,raw,percent,flipped=False):
    delta=scale(raw,percent)
    if flipped:delta=-delta
    return ((owner>>16)+delta)*65536+(target&65535)


def rebase_flight(origin,before,after):
    """Retain ongoing velocity/gravity when an owner relocates the object."""
    return origin+after-before
