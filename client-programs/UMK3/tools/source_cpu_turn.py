"""Source turnaround wake order and supplied raw scripts."""
import hashlib,re
from source_object_flags import SOURCE,function

def contract():
    # Ignore the commented-out old speed call before checking active code.
    text=function('MKDRONE.C','d_turnaround_jsrp')
    text=re.sub(r'/\*.*?\*/|//[^\n]*','',text,flags=re.S);active=re.sub(r'\s+','',text)
    assert 'init_anirate(2);' in active and 'd_get_char_ani(ANIM_TURN);' in active
    assert active.index('process_sleep(1);')<active.index('d_beware();')<active.index('next_anirate();')
    assert 'while(GET_LONG(current_proc->pa9)!=0);' in active
    init=re.sub(r'\s+','',function('MKANI.C','init_anirate'))
    assert 'p_anicount=(anispeed!=NEVER_ANI)?1:anispeed;' in init
    assert 'd_turnaround_jsrp();' in function('MKDRONE.C','d_turnaround') and 'd_reaction_exit();' in function('MKDRONE.C','d_turnaround')
    assert re.search(r'#define\s+ANIM_TURN\s+0x0?3\b',(SOURCE/'MKGUYS.H').read_text())
    return dict(source_sha256={n:hashlib.sha256((SOURCE/n).read_bytes()).hexdigest() for n in ('MKDRONE.C','MKANI.C','MKGUYS.H')},
        rate=2,first_animation_wake=1,production_integrated=False,
        scope='Original UMK3 process order plus supplied MK3 raw animation commands. Return picture may be replaced by the next process in the same wake; not a displayed final hold or a retail-UMK3/hardware proof.')

def recover(fighter):
    start=fighter.u32(3*4);words=[fighter.u32(start+4*i) for i in range(5)]
    a,b,flip,c,end=words
    assert a>15 and b>15 and flip==2 and c==a and end==0
    return dict(raw_cursor=start,raw_words=words,entry_field_holds_previous_picture=True,
        displayed=[dict(field=t,pose=a if t<3 else b,flip=0) for t in range(1,5)],
        beware_fields=[1,2,3,4,5],return_field=5,return_picture=a,return_flip=1,
        source_continuation='d_reaction_exit -> reaction_exit -> drone_entry in the same wake')
