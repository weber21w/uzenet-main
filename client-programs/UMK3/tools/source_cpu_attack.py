"""Extract original selector bodies/menus for independent host execution."""
import hashlib,re
from source_object_flags import SOURCE,function
ACTIONS={'d_elbow':1,'d_knee':2,'d_slam':3,'d_stalk_crossk':4,'d_sweep_kick':5,'d_lo_kick':6,'d_rapid_lo':7,'d_walk_in_4_combos':8,'d_propell_attack':9,'stalk_in_close':10,'run_in_close':11,'perhaps_flipk':12,'d_zap':13,'d_fflip_jump':14,'d_jump_up_kick':15,'d_fflip_kick_jump':16,'run_in_close_now':17}
TABLES=('dtbl_avc','dtbl_ac','dtbl_ach','dtbl_af','dtbl_avf','dtbl_avfh')
PROBABILITIES=('rpt_cornered','rpt_counter_airborns','rpt_anti_kano')
FUNCTIONS=('cornered_attack','d_attack','d_attack_very_far','dont_zap_towards_jumper','d_attack_far','d_attack_close','d_attack_very_close','q_airborn_counter','nr_drone_zone','nr_kano_abuser_check')
def extracted():
    raw=(SOURCE/'MKDRONE.C').read_bytes()
    assert hashlib.sha256(raw).hexdigest()=='266a8e9830ad20a507df0154e0c4c3bbc1ba94f0c2ed9f73e703208eacd6390f'
    text=re.sub(r'/\*.*?\*/|//[^\n]*','',raw.decode(),flags=re.S);tables={};odds={}
    for name in TABLES:
        body=re.search(r'FUNC\s+'+name+r'\[\]\s*=\s*\{([^}]+)\}',text)[1]
        count=int(re.search(r'\(FUNC\)(\d+)',body)[1]);entries=re.findall(r'\b(?:d_\w+|run_in_close|stalk_in_close|perhaps_flipk)\b',body)
        assert count==len(entries);tables[name]=entries
    for name in PROBABILITIES:
        odds[name]=[int(x) for x in re.findall(r'\d+',re.search(r'WORD\s+'+name+r'\[\]\s*=\s*\{([^}]+)\}',text)[1])];assert len(odds[name])==10
    system=(SOURCE/'SYSTEM.H').read_text()
    assert re.search(r'#define\s+SCF_X\s+80\b',system)
    assert '#define SCX(_x) ((long)(SCALE_FACTOR_X*(long)(_x)))' in system
    assert '#define SCALE_FACTOR_X ((float)SCF_X/100)' in system
    bodies={name:function('MKDRONE.C',name) for name in FUNCTIONS}
    dist=function('MKDRONE.C','dist_retp');walk=function('MKDRONE.C','d_walk_in_4_combos')
    assert 'return(SYSTEM_ZERO_SET);' in re.sub(r'\s+','',dist)
    assert '==SYSTEM_ZERO_SET)' in re.sub(r'\s+','',walk)
    return dict(tables=tables,odds=odds,bodies=bodies,thresholds=[69*80//100,120*80//100,240*80//100],source_sha256=hashlib.sha256(raw).hexdigest(),movement_caveat='C dist_retp returns SYSTEM_ZERO_SET and d_walk_in_4_combos exits after stalking; supplied MK3 instructions confirm this (source_cpu_movement.verify). UMK3 retail remains unverified.')
