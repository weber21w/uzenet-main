"""Common MKDRONE movement contracts, checked against supplied SCUS_94201."""
import struct
from source_combat import check_executable
from source_object_flags import function,SOURCE

def verify(exe):
    base=check_executable(exe)
    checks={
      0x8005496c:0x34020030,0x80054974:0x3405003b,0x8005497c:0x0c015271,
      0x80054988:0x34030002,0x8005498c:0x14430005,0x80054994:0x0c01707a,
      0x800549a4:0x3c048009,0x800549a8:0x2484606c,0x800549ac:0x0c015943,
      0x80054a8c:0x0050102a,0x80054a90:0x14400008,
      0x80054aa0:0x2442ffff,0x80054aa4:0xa6220000,0x80054aac:0x1440ffd2,
      0x80054ab4:0x0c01533d,0x80054d08:0x0c013bf6,0x80054d10:0x34020002,
      0x80054d1c:0x03e00008,0x80054f40:0x34040040,
      0x80054f48:0x0c0152b6,0x80054f4c:0x34050033,
    }
    for address,expected in checks.items():
        got=struct.unpack_from('<I',exe,address-base+2048)[0]
        assert got==expected,(hex(address),hex(got),hex(expected))
    walk=function('MKDRONE.C','d_stalk_a11');run=function('MKDRONE.C','d_run_a11')
    for text in (walk,run):
        assert text.index('am_i_facing_him()')<text.index('process_sleep(1)')<text.index('d_check_winner_status()')<text.index('d_next_anirate()')<text.index('d_beware()')<text.index('d_get_x_dist<pa11')
    assert run.index('process_sleep(1)')<run.index('reduce_turbo_bar()')<run.index('d_check_winner_status()')
    assert 'return(SYSTEM_ZERO_SET);' in function('MKDRONE.C','dist_retp')
    assert '==SYSTEM_ZERO_SET)' in function('MKDRONE.C','d_walk_in_4_combos')
    return dict(executable='SCUS_94201',words={hex(a):hex(v) for a,v in checks.items()},stalk_entry=0x800549c4,run_entry=0x80054ad8,stop_return_entry=0x80054cf4,return_word=2,walk_combo_arrival='reaction exit, not dtbl_w4c; confirmed for supplied MK3, UMK3 retail remains unverified')
