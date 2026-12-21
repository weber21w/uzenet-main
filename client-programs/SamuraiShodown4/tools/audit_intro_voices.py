"""Record original presentation commands and keep uncertain identities unassigned."""
import csv,hashlib,html,json,os
from pathlib import Path
R=Path(__file__).resolve().parents[1];O=R/'build/voice-states';sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
rankings=json.loads((O/'intro-rankings.json').read_text());cases=[];proof={}
for who in ('gen','guy','dan','sagat'):
    folder=O/who/'intro-unskipped';plan=json.loads((folder/'plan.json').read_text())
    steps=[(int(r[0]),bytes.fromhex(r[1])) for r in csv.reader((folder/'boot-steps.csv').open())]
    active=[t for t,a in steps if a[5]==14]
    assert active and min(active)>plan['menu_pulses_stop']
    assert any(t>max(active) and a[5]==0 for t,a in steps),'Intro did not complete'
    commands=[dict(field=int(r[1]),command=int(r[3],16)&255,pose=int(r[12]))
        for r in csv.reader((folder/'commands.csv').open()) if r[0]=='boot' and r[2]=='c06309'
        and int(r[4],16)==0 and min(active)<=int(r[1])<=max(active)]
    assert [c['command'] for c in commands]=={'gen':[],'guy':[25],'dan':[28],'sagat':[]}[who]
    for name in ('plan.json','inputs.txt','boot-steps.csv','events.csv','commands.csv'):
        proof[(folder/name).relative_to(R).as_posix()]=sha(folder/name)
    cases.append(dict(fighter=who,intro_first_field=min(active),intro_last_field=max(active),
        menu_pulses_stop=plan['menu_pulses_stop'],voice_queue_calls=commands))
report=dict(source_rom_sha256=sha(R/'assets/Street Fighter Alpha 2 (USA).sfc'),cases=cases,source_sha256=proof,
    findings=['Guy intro requests command 0x19 / BRR 0x97B86, the same sample also requested by his spin kick and kick-super finisher. Source identity is exact; the matching PS1 recording remains unconfirmed.',
        'Dan intro requests command 0x1C / BRR 0x127412. Hurricane2 is a weak candidate (fine waveform 0.28724); no runtime intro assignment is made.',
        'Gen and Sagat complete these intros without a P1 voice queue call. This does not prove that every intro variant or other port is silent. Sagat laughter is not added from these captures.'],
    limitations=['Menu inputs stop before observed intro entry; both completion and original actor primary state 14 are checked.',
        'Only these four normal intro fixtures, each against Ryu; alternate intros are not exhaustive.',
        'Early title/menu audio observed before primary state 14 is excluded from intro attribution.'])
(O/'intro-voice-audit.json').write_text(json.dumps(report,indent=2)+'\n')
path=R/'assets/sfx/voice_evidence.json';e=json.loads(path.read_text());e['intro_voice_audit']=report
e['filter_fit_review']=dict(report='build/voice-states/filter-fit-rankings.json',sha256=sha(O/'filter-fit-rankings.json'),
    finding='Held-out filter fitting supports the existing Gen countdown identity but does not resolve the remaining Guy/Dan/Gen candidates. No new voice slots assigned.')
path.write_text(json.dumps(e,indent=2)+'\n')
page=O/'review/intro-countdown.html'
def audio(p):
    assert p.is_file(),p
    return '<audio controls preload="none" src="'+html.escape(os.path.relpath(p,page.parent).replace('\\','/'),quote=True)+'"></audio>'
cards=[]
for who,off in [('guy',621446),('dan',1209362)]:
    row=next(v for v in rankings if v['fighter']==who and v['rom_offset']==off and v['states'][0]==14)
    cards.append('<article><h2>'+who.capitalize()+' original intro</h2>'+audio(R/(row['snapshot']+'.wav'))+'</article>')
countdown=json.loads((R/'assets/gen-countdown.json').read_text())
table=''.join('<tr><td>'+str(v['level'])+'</td><td>'+str(v['hp_before_countdown'])+'</td><td>'+str(v['hp_after_each_pulse'][-1])+'</td><td>'+str(v['dizzy_action_entry_field'])+'</td></tr>' for v in countdown['levels'])
page.write_text('<!doctype html><meta charset="utf-8"><title>Intro and countdown audit</title>'
    '<style>body{font:18px system-ui;max-width:1000px;margin:40px auto;background:#16191f;color:#eef}li{margin:14px 0}td,th{padding:12px}audio{width:100%}</style>'
    '<h1>Intro and countdown audit</h1><p>Installed Build 16 unchanged. Six long Gen controls and four completed intro captures.</p>'
    '<h2>Gen countdown</h2><p>Hit controls produce nine pulses at 60–61 video-field spacing, with 1/2/3 life removed per pulse by level. Chip/block controls stay silent. A forced reaction leads into original dizzy action 18.</p>'
    '<table><tr><th>Level</th><th>Life before pulses</th><th>After nine pulses</th><th>Dizzy entry field</th></tr>'+table+'</table>'
    '<p>These are observed fields, not hardcoded simulation ages. Cancellation and low-health behavior remain to be recovered.</p>'
    '<h2>Intros</h2><ul>'+''.join('<li>'+html.escape(v)+'</li>' for v in report['findings'])+'</ul>'+''.join(cards),encoding='utf-8')
print('PASS: four completed, unskipped intro controls; only primary-state-14 voice calls attributed to intros.')
