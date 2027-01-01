"""Source-owned CPU thresholds and the port's existing difficulty profiles.

UMK3 has ten dynamic difficulty columns. This port currently selects columns
2/4/7 for its three internal levels; this is a port policy, not a recovered
retail difficulty-menu mapping. Keep that choice consistent at every caller.
The rest of MKDRONE's decision/process tree remains separate work.
"""
import hashlib,json,re
from source_object_flags import SOURCE,function

LEVELS=(2,4,7)
TABLES=('d_randpers','rpt_counter','rpt_counter_airborns')


def policy():
    text=(SOURCE/'MKDRONE.C').read_text();tables={}
    for name in TABLES:
        match=re.search(r'WORD\s+'+name+r'\[\]\s*=\s*\{([^}]+)\}',text)
        assert match,name
        values=tuple(int(n) for n in re.findall(r'\d+',match[1]))
        assert len(values)==10 and all(0<=n<=1000 for n in values),name
        tables[name]=values
    body=function('MKCOMBO.C','process_combo_table')
    match=re.search(r'if\s*\(am_i_joy\(\)==SYSTEM_CARRY_CLR\)\s*\{\s*process_sleep\((\d+)\);\s*if\s*\(diff<(\d+)\)\s*return;',body)
    assert match,'Native drone combo sleep/difficulty branch changed'
    sleep,threshold=map(int,match.groups())
    assert (sleep,threshold)==(4,2)
    return dict(authority='UMK3 MKDRONE probability tables and MKCOMBO process_combo_table',
        source_sha256={n:hashlib.sha256((SOURCE/n).read_bytes()).hexdigest() for n in ('MKDRONE.C','MKCOMBO.C')},
        port_levels=list(LEVELS),port_level_policy='Existing columns2/4/7; levels above2 clamp to column7. This is an adaptation of the native ten-column difficulty system.',
        native_probability_tables=tables,combo_sleep_fields=sleep,combo_min_native_difficulty=threshold,
        limitations='Native decision trees, repeat/abuse tracking, scheduler and random-number consumption are not implemented by this export. Existing randper approximations remain scaled to256.')


def odds(data=None):
    data=policy() if data is None else data
    return bytes(min(255,(data['native_probability_tables'][name][level]*256+500)//1000)
        for name in TABLES for level in LEVELS)


def definitions():
    data=policy()
    return [f'#define MK_CPU_LEVEL_{name} {value}' for name,value in zip(('EASY','NORMAL','HARD'),LEVELS)]+[
        f'#define MK_CPU_COMBO_SLEEP {data["combo_sleep_fields"]}',
        f'#define MK_CPU_COMBO_THRESHOLD {data["combo_min_native_difficulty"]}']


def export(out):
    data=policy();data['port_odds_bytes']=list(odds(data))
    (out/'cpu-rules.json').write_text(json.dumps(data,indent=2)+'\n')
