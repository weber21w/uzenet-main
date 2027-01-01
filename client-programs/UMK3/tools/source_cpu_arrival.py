"""Source-owned parent continuations; no assumptions about missing UMK3 tables."""
import re,struct
from source_combat import check_executable
from source_cpu_attack import extracted as attack
from source_object_flags import SOURCE,function

FUNCTIONS=('stalk_in_close','run_in_close_now','run_in_close_hard',
           'd_stalk_crossk','d_walk_in_4_combos')

def extracted():
    source=attack()  # Pins the entire original MKDRONE source hash.
    text=re.sub(r'/\*.*?\*/|//[^\n]*','',(SOURCE/'MKDRONE.C').read_text(),flags=re.S)
    tables={}
    for name in ('dtbl_ric','dtbl_rich','dtbl_w4c'):
        body=re.search(r'FUNC\s+'+name+r'\[\]\s*=\s*\{([^}]+)\}',text)[1]
        entries=re.findall(r'\bd_\w+\b',body)
        assert len(entries)==int(re.search(r'\(FUNC\)(\d+)',body)[1])
        tables[name]=entries
    # This source predicate saves/restores current_proc but does not switch
    # to p_otherproc. Keep its result abstract until the runtime is audited.
    short=function('MKUTIL.C','is_he_short')
    assert 'results=am_i_short();' in short and 'p_otherproc' not in short
    return dict(source_sha256=source['source_sha256'],tables=tables,
                bodies={name:function('MKDRONE.C',name) for name in FUNCTIONS},
                short_query='original is_he_short result; source does not switch process',
                walk_combo_return=2)

def verify_retail(exe):
    base=check_executable(exe)
    # is_he_short retains its own current_proc/pa8 around highest_mpart;
    # no p_otherproc or p_otherguy load precedes that height query.
    checks={0x80028654:0x3c10801f,0x80028658:0x8e10ec14,
            0x80028664:0x8e110494,0x80028668:0x0c0146c8,
            0x8002866c:0x02202021,0x80028670:0x3c038020,
            0x80028674:0x8463b528,0x8002867c:0x00621823,
            0x80028680:0x28630057,0x80028694:0xac30ec14,
            0x80028698:0xae110494,
            # MK3 run-close differs from the UMK3 C: hard from diff6.
            0x80054f50:0x0c016fae,0x80054f64:0x28420006,
            0x80054f9c:0x0c00a193,0x80054fe4:0x0c00a055}
    for address,expected in checks.items():
        actual=struct.unpack_from('<I',exe,address-base+2048)[0]
        assert actual==expected,(hex(address),hex(actual),hex(expected))
    source=extracted()
    assert 'diff>=5' in re.sub(r'\s+','',source['bodies']['run_in_close_now'])
    return dict(executable='SCUS_94201',words={hex(a):hex(v) for a,v in checks.items()},
                short_height_threshold=87,short_query_uses='current process actor',
                supplied_mk3_hard_run_difficulty=6,umk3_source_hard_run_difficulty=5,
                supplied_mk3_extra_query='0x80028154 after short check; absent in UMK3 run_in_close_now',
                authority='Use UMK3 source parents; MK3 executable corroborates height helper but is not interchangeable AI policy.')
