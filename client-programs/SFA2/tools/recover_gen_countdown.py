"""Retain Shitenshu expiry observations without depending on captures to build.

These are video-field observations at the fixture's speed setting, not yet
an instruction-level recovery of the status update routine or cancellation.
"""
import csv,hashlib,json
from pathlib import Path
R=Path(__file__).resolve().parents[1];O=R/'build/voice-states';sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
levels=[];proof={}
for mode in ('hit','block'):
    folder=O/'gen'/('countdown-'+mode)
    plan=json.loads((folder/'plan.json').read_text());assert plan['period']==1800
    steps=list(csv.reader((folder/'steps.csv').open()))
    commands=[r for r in csv.reader((folder/'commands.csv').open()) if r[0]=='combat' and r[2]=='c06309']
    for name in ('plan.json','inputs.txt','steps.csv','events.csv','commands.csv'):
        proof[(folder/name).relative_to(R).as_posix()]=sha(folder/name)
    for level in range(1,4):
        n=level-1;rows=[(int(r[0])%1800,bytes.fromhex(r[1]),bytes.fromhex(r[2])) for r in steps[n*1800:level*1800]]
        assert len(rows)==1800
        assert any(a[6]==16 and a[0xbe]==144-48*level for t,a,b in rows)
        calls=[dict(field=int(r[1])%1800,command=int(r[3],16)&255,lane=int(r[4],16)&255,
                    pose=int(r[12])) for r in commands if n*1800+126<=int(r[1])<level*1800]
        pulse=[c['field'] for c in calls if c['command']==31 and c['lane']==0]
        late=[c['field'] for c in calls if c['command']==24 and c['lane']==0]
        by_field={t:b for t,a,b in rows}
        if mode=='block':
            assert not pulse and not late
            assert any(b[5]==2 and b[0x21]==14 for t,a,b in rows)
            levels[level-1]['block_control']=dict(final_hp=by_field[1799][0x3e],late_voice_fields=late,countdown_voice_fields=pulse)
            continue
        assert len(pulse)==9 and len(late)==1
        assert all(60<=b-a<=61 for a,b in zip(pulse,pulse[1:]))
        hp_before=by_field[pulse[0]-1][0x3e]
        hp_after=[by_field[t][0x3e] for t in pulse]
        assert hp_after==[hp_before-level*(i+1) for i in range(9)]
        reaction=next(t for t,a,b in rows if t>pulse[-1] and b[5]==2)
        dizzy=next(t for t,a,b in rows if t>reaction and b[5]==0 and b[6]==18)
        idle=next(t for t,a,b in rows if t>dizzy and b[5]==0 and b[6]==0)
        assert 32<=reaction-pulse[-1]<=33
        levels.append(dict(level=level,profile=44+level,
            startup_voice_fields=[c['field'] for c in calls if c['command']==22 and c['lane']==0],
            late_voice_fields=late,countdown_voice_fields=pulse,hp_before_countdown=hp_before,
            hp_after_each_pulse=hp_after,forced_reaction_field=reaction,
            dizzy_action_entry_field=dizzy,return_to_idle_field=idle))
report=dict(schema=1,source_rom_sha256=sha(R/'assets/Street Fighter Alpha 2 (USA).sfc'),
    status='recovered reference; not integrated',fixture=dict(attacker='Gen',original_id=17,
    victim='Ryu',victim_id=0,initial_distance=16,speed_byte=0,fields_per_case=1800),
    observed=dict(pulses=9,video_fields_between_pulses=[60,61],damage_per_pulse_by_level=[1,2,3],
        blocked_attempt_starts_countdown=False,countdown_voice_command=31,
        countdown_source='assets/sfx/Gen/PL11.PAC_00014.wav',
        countdown_source_sha256=sha(R/'assets/sfx/Gen/PL11.PAC_00014.wav')),
    levels=levels,source_sha256=proof,
    limitations=['Only the tested Ryu hit/block fixtures at full initial health; cancellation, low-health and other victims are not recovered.',
        'Field spacing has one-field scheduler quantization. Do not silently treat absolute capture field numbers as simulation ages.',
        'The final reaction precedes original action 18 (dizzy); the observed action-18 duration varies and is not a fixed 100-tick dizzy timer.',
        'The port has no countdown state or cancellation path. Adding periodic audio alone would be incorrect.'])
(R/'assets/gen-countdown.json').write_text(json.dumps(report,indent=2)+'\n')
(O/'countdown-recovery.json').write_text(json.dumps(report,indent=2)+'\n')
e=R/'assets/sfx/voice_evidence.json';evidence=json.loads(e.read_text());evidence['gen_countdown_recovery']=report
e.write_text(json.dumps(evidence,indent=2)+'\n')
print('PASS: three complete nine-pulse hit sequences and three chip/block negatives, through forced dizzy and recovery.')
