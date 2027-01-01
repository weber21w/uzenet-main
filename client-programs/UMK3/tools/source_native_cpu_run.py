"""Reuse the human Run table for complete native CPU animation cycles.

All first-pass frame/rate/loop/callback data comes from the supplied PS1 scripts.
Only Smoke needs three additional image words; its first50 fields do not expose
all twelve frames at rate6. Other fighters can wrap within the existing table.
"""
import struct

def plan(metadata):
    scripts=metadata['fighters'];assert [s['engine_slot'] for s in scripts]==[1,2,3,5,6,4,7,8]
    assert metadata['table']['fields']==50 and metadata['table']['record_bytes']==2
    periods=[(len(s['frames'])-s['loop_start'])*s['rate'] for s in scripts]
    intros=[s['loop_start']*s['rate'] for s in scripts]
    assert periods==[33,30,27,48,36,36,36,72] and intros==[0,0,6,0,0,0,0,0]
    smoke=scripts[7];assert smoke['rate']==6 and smoke['loop_start']==0 and len(smoke['frames'])==12 and smoke['footsteps']==[3,9]
    assert all(0<=v<32768 for s in scripts for v in s['frames'])
    return dict(periods=periods,intros=intros,smoke_tail=struct.pack('<3H',*smoke['frames'][9:12]),tail_words=smoke['frames'][9:12],cache_bytes=6)

def advance(phase,period,intro):
    phase+=1
    return phase-period if phase>period+intro else phase

def source_word(script,field):
    cursor=(field-1)//script['rate'];count=len(script['frames']);loop=script['loop_start']
    if cursor>=count:cursor=loop+(cursor-loop)%(count-loop)
    step=(field-1)%script['rate']==0 and cursor in script['footsteps']
    return script['frames'][cursor]|(32768 if step else 0)

def cached_word(table,tail,slot,phase):
    if phase<50:return struct.unpack_from('<H',table,(slot*50+phase)*2)[0]
    assert slot==7 and 50<=phase<=72
    if phase<55:return struct.unpack_from('<H',table,(slot*50+49)*2)[0]
    pose=struct.unpack_from('<H',tail,((phase-55)//6)*2)[0]
    return pose|(32768 if phase==55 else 0)

def header(metadata):
    p=plan(metadata)
    return '#pragma once\nstatic const u8 cpu_run_periods[8] PROGMEM={'+','.join(map(str,p['periods']))+'};\n'
