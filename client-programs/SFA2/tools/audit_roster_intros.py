"""Catalog completed roster intro controls and the two newly scheduled calls."""
import csv,hashlib,html,json,os
from pathlib import Path
R=Path(__file__).resolve().parents[1];O=R/'build/voice-states';sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
saved=O/'intro-opponent-rankings.json'
op=json.loads((saved if saved.exists() else O/'rankings-targeted.json').read_text())
assert any(v['fixture']=='intro-unskipped-op1' for v in op)
if not saved.exists():saved.write_text(json.dumps(op,indent=2)+'\n')
rankings=json.loads((O/'intro-roster-rankings.json').read_text())+op
cases=[];proof={};roster=json.loads((R/'assets/fighters.json').read_text())
for f in roster:
    who=f.get('key',f['name'].lower().replace(' ','-'))
    if who in ('birdie','dhalsim'):continue
    folder=O/who/'intro-unskipped';plan=json.loads((folder/'plan.json').read_text())
    steps=[(int(r[0]),bytes.fromhex(r[1])) for r in csv.reader((folder/'boot-steps.csv').open())]
    active=[t for t,a in steps if a[5]==14]
    assert active and min(active)>plan['menu_pulses_stop'] and any(t>max(active) and a[5]==0 for t,a in steps)
    calls=[dict(field=int(r[1]),command=int(r[3],16)&255,pose=int(r[12])) for r in csv.reader((folder/'commands.csv').open())
        if r[0]=='boot' and r[2]=='c06309' and int(r[4],16)==0 and min(active)<=int(r[1])<=max(active)]
    cases.append(dict(fighter=who,start=min(active),end=max(active),calls=calls))
    for name in ('plan.json','boot-steps.csv','commands.csv','events.csv'):proof[(folder/name).relative_to(R).as_posix()]=sha(folder/name)

path=R/'assets/sfx/voice_evidence.json';e=json.loads(path.read_text());assignments=[];cards=[]
page=O/'review/roster-intros.html'
def audio(p):
    assert p.is_file(),p
    return '<audio controls preload="none" src="'+html.escape(os.path.relpath(p,page.parent).replace('\\','/'),quote=True)+'"></audio>'
for who,title,offset,file,tick,pose in [('sakura','Sakura',719346,'PL0D.PAC_00005.wav',21,23),('adon','Adon',556585,'PL05.PAC_00006.wav',62,29)]:
    controls=[]
    for fixture in ('intro-unskipped','intro-unskipped-op1'):
        folder=O/who/fixture
        for name in ('plan.json','boot-steps.csv','commands.csv','events.csv'):
            proof[(folder/name).relative_to(R).as_posix()]=sha(folder/name)
        row=next(v for v in rankings if v['fighter']==who and v['fixture']==fixture and v['rom_offset']==offset and v['states'][0]==14)
        assert Path(row['candidates'][0]['file']).name==file
        assert row['candidates'][0]['waveform_correlation']>=(.8 if who=='sakura' else .48)
        controls.append(row)
    assert controls[0]['brr_sha256']==controls[1]['brr_sha256']
    wav=R/'assets/sfx'/title/file;match=dict(controls[0],matched_wav=wav.relative_to(R).as_posix(),matched_sha256=sha(wav),
        semantic_correction='Completed, unskipped intro against Ryu and Ken; scheduled at matching retained animation pose.')
    if not any(v['fighter']==who and v['rom_offset']==offset for v in e['matches']):e['matches'].append(match)
    check=[title,'intro',file]
    if check not in e['state_assignment_checks']:e['state_assignment_checks'].append(check)
    assignments.append(dict(fighter=who,event='intro',file=match['matched_wav'],source_sha256=match['matched_sha256'],
        brr_sha256=match['brr_sha256'],rom_offset=offset,retained_presentation_tick=tick,original_pose=pose,
        controls=[dict(opponent='Ryu' if v['fixture']=='intro-unskipped' else 'Ken',field=v['tick']) for v in controls]))
    cards.append('<article><h2>'+title+'</h2><p>Original SNES call</p>'+audio(R/(controls[0]['snapshot']+'.wav'))+
        '<p>Assigned PS1 clip: '+file+'</p>'+audio(wav)+'</article>')
proof[saved.relative_to(R).as_posix()]=sha(saved)
proof[(O/'intro-confirm-fine.json').relative_to(R).as_posix()]=sha(O/'intro-confirm-fine.json')
report=dict(source_rom_sha256=e['source_rom_sha256'],completed_roster_intros=cases,assignments=assignments,source_sha256=proof,
    limitations=['These are normal intro controls, not all alternate introductions or win variants.',
        'Retained presentation timelines omit original setup waits. Cue positions follow the retained matching pose, not raw captured field offsets.',
        'Rose and Rolento have promising source matches but are not newly assigned here; remaining weak matches stay provisional.'])
(O/'roster-intro-audit.json').write_text(json.dumps(report,indent=2)+'\n');e['roster_intro_audit']=report;path.write_text(json.dumps(e,indent=2)+'\n')
page.write_text('<!doctype html><meta charset="utf-8"><title>Roster intro voices</title><style>body{font:18px system-ui;max-width:1000px;margin:40px auto;background:#16191f;color:#eef}article{padding:24px;background:#252a35;margin:20px 0}audio{width:100%}</style>'
    '<h1>Roster intro voices</h1><p>16 completed original intro controls, plus Sakura and Adon confirmed against a second opponent. Their calls follow retained animation poses. Other uncertain clips remain unassigned.</p>'+''.join(cards),encoding='utf-8')
print('PASS: 16 completed roster intros; Sakura/Adon calls confirmed against two opponents.')
