"""UMK3 anti-repeat predicates and their native55Hz timestamp ownership.

The supplied MK3 inline net handler uses a different last-net timer parameter.
Keep that evidence separate from the UMK3 C rules the port targets.
"""
import struct
from source_combat import check_executable
from source_object_flags import function

NET_TICKS=80
NET_AFTER_BLOCK=48
ZOOM_AFTER_BLOCK=32


def verify(exe):
    base=check_executable(exe)
    checks={0x8002cb6c:0x34020607,0x8002cb80:0x2c420003,
            0x8002cb9c:0x0c00b319,0x8002cba0:0x34070040}
    for address,w in checks.items():
        actual=struct.unpack_from('<I',exe,address-base+2048)[0]
        assert actual==w,(hex(address),hex(actual),hex(w))
    net=function('MOVES.C','q_robo_net')
    assert 'get_his_p_hit(current_proc)>=3' in net and 'ACT_CAUGHT_NET' in net
    assert 'get_tsl(l_block_fk,current_proc->pa8)<0x30' in net
    assert 'get_tsl(l_net,current_proc->pa8)<0x50' in net
    assert 'get_tsl(l_block_fk,current_proc->pa8)<0x20' in function('MOVES.C','q_swat_zoom')
    stamp=function('MKSTAT.C','update_l_block_fk')
    assert 'if (f_block==1)' in stamp
    assert 'update_tsl(l_block_fk,current_proc->pdata.p_otherguy);' in stamp
    for attack in ('do_flip_kick','do_flip_punch'):
        assert 'update_l_block_fk();' in function('MKSTAT.C',attack)
    producer=function('MKZAP.C','do_proj_robo_net')
    assert producer.index('robo_open_chest(obj);')<producer.index('update_tsl(l_net,obj);')<producer.index('get_proj_obj_m(obj)')
    return dict(authority='UMK3 MOVES q_robo_net/q_swat_zoom; MKSTAT update_l_block_fk; MKZAP do_proj_robo_net',
        clock='floor((WORD)irq*55/60)',net_ticks=NET_TICKS,net_after_block=NET_AFTER_BLOCK,
        zoom_after_block=ZOOM_AFTER_BLOCK,hit_ceiling=3,netted_target_rejected=True,
        stamp_owner='Defender of a blocked angled air punch/kick; net producer after chest-open sleep',
        supplied_mk3=dict(inline_net='0x8002cb24',check_tsl_timer_parameter=64,
            note='UMK3 q_robo_net uses <80 plus the blocked-flip guard; this differs from the supplied MK3 handler'),
        instructions={hex(a):hex(w) for a,w in checks.items()})


def elapsed(now,stamp):return (now-stamp)&65535 if stamp else 0x780
def net_allowed(now,last_net,last_block,hits=0,netted=False):
    return hits<3 and not netted and elapsed(now,last_net)>=NET_TICKS and elapsed(now,last_block)>=NET_AFTER_BLOCK
def zoom_allowed(now,last_block):return elapsed(now,last_block)>=ZOOM_AFTER_BLOCK
