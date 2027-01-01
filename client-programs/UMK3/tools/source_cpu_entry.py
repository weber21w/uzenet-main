"""Source contracts for drone_entry ordering and its admitted action classes."""
import hashlib,re
from source_object_flags import SOURCE,function
from source_combat import script

def backup(fighter):
    start=fighter.u32(4*4);poses=[fighter.u32(start+i*4) for i in range(3)]
    assert all(p>15 for p in poses) and fighter.u32(start+12)==0
    events=script(fighter,4,0,2)
    assert len(events)==3 and all(t==2 and not dx and not flip for _,t,dx,flip in events)
    assert [p for p,_,_,_ in events]==poses
    return dict(poses=[p for p in reversed(poses) for _ in range(2)],beware_fields=[2,4],return_field=6)

def contract():
    text=(SOURCE/'MKDRONE.C').read_text()
    clean=re.sub(r'/\*.*?\*/|//[^\n]*','',text,flags=re.S)
    assert re.search(r'DCHANCE\s+c_hc\s*=\s*\{\s*200\s*,\s*d_hang_out\s*\}',clean)
    assert 'dv_hangout=2;' in re.sub(r'\s+','',function('MKDRONE.C','d_init'))
    rise=function('MKDRONE.C','d_backup_jsrp')
    assert rise.count('process_sleep(2);')==3 and rise.count('d_beware();')==2
    assert rise.count('d_do_next_a9_frame(current_proc->pa8);')==3
    def table(name):
        body=re.search(r'JUMPTBL\s+'+name+r'\[\]\s*=\s*\{([^}]+)\}',clean)[1]
        return [x.strip() for x in body.split(',') if x.strip()]
    neutral=table('counter_nonattack');unrelated=table('counter_unrelated')
    assert len(neutral)==14 and neutral[8]=='c_angle_jump' and all(x=='NULL' for i,x in enumerate(neutral) if i!=8)
    assert len(unrelated)==13 and unrelated[9]=='NULL'
    category=re.search(r'JUMPTBL\s*\*drone_catagory_table\[\]\s*=\s*\{([^}]+)\}',clean)[1]
    assert [x.strip() for x in category.split(',') if x.strip()]==['counter_zap','counter_attack_table','counter_propell','counter_nonattack','NULL','counter_unrelated','counter_sitting_duck','NULL']
    roster=re.search(r'JUMPTBL\s*\*\*ochar_cat_tables\[\]\s*=\s*\{([^}]+)\}',clean)[1]
    entries=[x.strip() for x in roster.split(',') if x.strip()]
    for char in (0,4,1,13,7,8,5,14):assert entries[char]=='drone_catagory_table'
    for n in ('r_hi_punch','r_lo_punch'):assert 'p_action=ACT_PUNCHED;' in re.sub(r'\s+','',function('MKREACT.C',n))
    stance=function('MKGUYS.C','stance_setup')
    assert 'init_anirate(' in stance and 'get_char_ani(' in stance
    assert not any(x in stance for x in ('do_next_a9_frame(', 'frame_a9(', 'process_sleep('))
    game=(SOURCE/'MKGAME.H').read_text()
    assert re.search(r'#define\s+ACT_PUNCHED\s+0x509\b',game) and re.search(r'#define\s+ACT_REACTING\s+0x503\b',game)
    return dict(source_sha256={n:hashlib.sha256((SOURCE/n).read_bytes()).hexdigest() for n in ('MKDRONE.C','MKGUYS.C','MKREACT.C','MKGAME.H')},
        initial_hangouts=2,hangout_probability=200,hangout_difficulty_maximum=4,hangout_duration_inclusive=[48,175],
        neutral_null_actions=[hex(0x300+i) for i,x in enumerate(neutral) if x=='NULL'],
        category7_has_no_counter=True,ground_punch_reaction_action='0x509',q_reacting_requires_action='0x503',
        stance_setup_changes_picture=False,
        scope='Entry control-flow order, hangout RNG and proved neutral/ground-punch action classes. Complete live action classification, defensive transfers and yielding entry processes remain separate work.')
