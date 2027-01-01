"""Compact flags for the port's existing native reaction dispatch.

These flags encode the retained C baseline in reference/reaction_start_baseline.c.
They optimize its classification; they do not establish new original-game rules.
"""
BLOCK=1
BLOCK_COUNT=2
HIT_COUNT=4
PROTECTION=8
NO_BLOCK=16
RESET_POWER=32
SKIP_CORNER=64
FALL=128


def policy(kind):
    assert 0<=kind<62
    block=14<=kind<32 or kind==48
    counter_block=kind in (2,3)
    hit=not block and not counter_block and kind not in (49,50,59)
    return (BLOCK*block | BLOCK_COUNT*counter_block | HIT_COUNT*hit |
            PROTECTION*(kind==37 or 42<=kind<=46) |
            NO_BLOCK*(kind==9 or 40<=kind<=44) |
            RESET_POWER*(kind not in (39,49,50)) |
            SKIP_CORNER*(kind in (49,50)) | FALL*(kind in (4,55)))


def record(offset,length,landing,getup,descent,kind):
    import struct
    assert 0<=offset<1<<24,'Reaction stream exceeds24-bit bank addressing'
    return struct.pack('<IBBBB',offset|(policy(kind)<<24),length,landing,getup,descent)
