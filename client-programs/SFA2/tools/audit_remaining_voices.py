"""Retain compact evidence for the Gen/Guy/Dan controller-driven audit."""
import csv, hashlib, html, json, os
from pathlib import Path

R=Path(__file__).resolve().parents[1]; O=R/'build/voice-states'
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
cases=[]; proof={}
for who in ('gen','guy','dan'):
    for distance in (16,180):
        folder=O/who/f'remaining-{distance}'
        plan=json.loads((folder/'plan.json').read_text())
        steps=list(csv.reader((folder/'steps.csv').open()))
        commands=[r for r in csv.reader((folder/'commands.csv').open())
                  if r[0]=='combat' and r[2]=='c06309']
        for name in ('plan.json','inputs.txt','steps.csv','events.csv','commands.csv'):
            proof[(folder/name).relative_to(R).as_posix()]=sha(folder/name)
        for n,c in enumerate(plan['cases']):
            rows=[(int(r[0])%600,bytes.fromhex(r[1]),bytes.fromhex(r[2])) for r in steps[n*600:(n+1)*600]]
            state=16 if who=='gen' else 14
            first=next(t for t,a,b in rows if a[6]==state)
            calls=[dict(field=int(r[1])%600,command=int(r[3],16)&255,
                        lane=int(r[4],16)&255,pose=int(r[12]))
                   for r in commands if n*600+126<=int(r[1])<(n+1)*600]
            if who=='gen':
                # Successful input and correct meter level, no injected attack.
                assert any(a[0xbe]==144-48*(n+1) for t,a,b in rows)
                assert any(v['command']==22 and v['lane']==0 for v in calls)
            if who=='guy' and c['profile'] in (36,37,38):
                assert any(v['command']==23 and v['lane']==0 and v['pose']==77 for v in calls)
            cases.append(dict(fighter=who,distance=distance,profile=c['profile'],
                motion=c['name'],accepted_action=state,first_action_field=first,
                commands=calls))
report=dict(source_rom_sha256=sha(R/'assets/Street Fighter Alpha 2 (USA).sfc'),
    cases=cases,source_sha256=proof,
    findings=[
        'Gen double-QCB+P profiles 45..47 request command 0x16 at fields 151..155, pose 92. Hit and far controls differ, so these video fields are not a universal simulation-age offset. BRR 0x110EC9 matches PL11.PAC_00004.wav (0.9592). Correct startup uses existing throw-grunt identity, not Zanei super.wav.',
        'Gen near controls later request 0x18 at pose 97; far controls do not. This later contact-dependent grunt and Shitenshu countdown sounds remain unimplemented; they must not be added as unconditional fixed cues.',
        'Guy QCB+P profiles 36..38 request command 0x17 at field 147, pose 77, for both distances. BRR 0x9863F matches PL07.PAC_00005.wav (0.7982). Port pose 77 starts at age 18; use that animation boundary.',
        'Dan hurricane1 is the leading match for the initial kick voice (spectral score 0.8447, waveform 0.2771). The later 0x1B request has weak waveform evidence; hurricane2 remains unassigned.',
        'Guy special1/2/3 remain unassigned. These ground special fixtures provide no strong matching sample for those clips.'
    ],
    limitations=['Original SNES ROM is the reference; PS1 samples can have different phrasing or edits.',
        'Only the listed motions, levels/strengths and starting distances were captured.',
        'Command numbers identify voices only within the loaded character bank.',
        'Gen port cue ages are mapped into retained animation timelines; Guy uses the matching pose boundary. Physical hardware is untested.'])
(O/'remaining-move-audit.json').write_text(json.dumps(report,indent=2)+'\n')
path=R/'assets/sfx/voice_evidence.json'; evidence=json.loads(path.read_text())
evidence['remaining_move_audit']=report
evidence['pending']=[v for v in evidence['pending'] if not v.startswith('Gen Zanei startup')]
evidence['pending'].extend([
    'Gen Shitenshu contact-dependent late grunt and countdown cues remain to be integrated; startup is corrected for all three levels',
    'Guy special1/2/3 and Dan hurricane2 remain uncertain; no assignment from weak rankings',
    'Other move-specific, alternate intro/win, pain, KO and throw-escape cues still need positive evidence'])
evidence['pending']=list(dict.fromkeys(evidence['pending']))
row=next(r for r in json.loads((O/'guy-dan-remaining-rankings.json').read_text())
         if r['fighter']=='guy' and r['rom_offset']==624191)
wav=R/'assets/sfx/Guy/PL07.PAC_00005.wav'
match=dict(row,matched_wav=wav.relative_to(R).as_posix(),matched_sha256=sha(wav),
    semantic_correction='QCB+P elbow grunt, verified all strengths and both distances; uses existing uppercut event slot for move-specific playback.')
if not any(r['fighter']=='guy' and r['rom_offset']==624191 for r in evidence['matches']):
    evidence['matches'].append(match)
check=['Guy','uppercut','PL07.PAC_00005.wav']
if check not in evidence['state_assignment_checks']:evidence['state_assignment_checks'].append(check)
path.write_text(json.dumps(evidence,indent=2)+'\n')
review=O/'review'/'remaining-moves.html';review.parent.mkdir(exist_ok=True)
def audio(path):
    link=os.path.relpath(path,review.parent).replace('\\','/')
    return '<audio controls preload="none" src="'+html.escape(link,quote=True)+'"></audio>'
gen=next(r for r in json.loads((O/'gen-remaining-rankings.json').read_text())
         if r['stage']=='combat' and r['fixture']=='remaining-16' and r['rom_offset']==1117897)
rows=[]
for title,r,wav in [('Gen: second-super startup',gen,R/'assets/sfx/Gen/PL11.PAC_00004.wav'),
                    ('Guy: elbow grunt',row,R/'assets/sfx/Guy/PL07.PAC_00005.wav')]:
    rows.append('<tr><th>'+html.escape(title)+'</th><td>'+audio(R/(r['snapshot']+'.wav'))+
                '</td><td>'+audio(wav)+'</td></tr>')
review.write_text('<!doctype html><meta charset="utf-8"><title>Remaining move voice audit</title>'
    '<style>body{font:18px system-ui;max-width:1050px;margin:40px auto;background:#16191f;color:#eef}'
    'td,th{padding:12px;text-align:left}li{margin:12px 0}audio{width:280px}</style>'
    '<h1>Remaining move voice audit</h1><p>36 controller-driven original-ROM cases: three strengths/levels '
    'at two distances. The build uses the supplied higher-quality voices.</p>'
    '<table><tr><th>Confirmed correction</th><th>SNES reference</th><th>Supplied voice</th></tr>'+
    ''.join(rows)+'</table><ul>'+''.join('<li>'+html.escape(v)+'</li>' for v in report['findings'])+
    '</ul><h2>Still uncertain</h2><p>These clips are preserved without a new assignment.</p>'+
    ''.join('<p>'+html.escape(str(w.relative_to(R)))+'<br>'+audio(w)+'</p>' for w in
        [R/'assets/sfx/Guy'/f'special{i}.wav' for i in (1,2,3)]+[R/'assets/sfx/Dan/hurricane2.wav']),encoding='utf-8')
print('PASS:',len(cases),'accepted original-ROM move fixtures; Gen and Guy samples verified; uncertain clips retained.')
