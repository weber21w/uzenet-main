"""Persist verified follow-up controls and separate candidates from assignments.

Optional research tool: captures/rankings are not needed by the game build.
This audit changes catalog annotations only, never runtime voice event slots.
"""
import csv,hashlib,html,json,os
from pathlib import Path

R=Path(__file__).resolve().parents[1];O=R/'build/voice-states'
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
fine=json.loads((O/'fine-voice-rankings.json').read_text())
cases=[];proof={}
folders=[O/'gen'/n for n in ('remaining-16','remaining-180','followups-block')]
folders.extend(O/'guy'/n for n in ('followups-16','followups-180'))
for folder in folders:
    plan=json.loads((folder/'plan.json').read_text());period=plan['period']
    steps=list(csv.reader((folder/'steps.csv').open()))
    commands=[r for r in csv.reader((folder/'commands.csv').open())
              if r[0]=='combat' and r[2]=='c06309']
    for name in ('plan.json','inputs.txt','steps.csv','commands.csv','events.csv'):
        proof[(folder/name).relative_to(R).as_posix()]=sha(folder/name)
    for n,case in enumerate(plan['cases']):
        local=[(int(r[0])%period,bytes.fromhex(r[1]),bytes.fromhex(r[2]))
               for r in steps[n*period:(n+1)*period]]
        assert len(local)==period
        calls=[dict(field=int(r[1])%period,command=int(r[3],16)&255,
                    lane=int(r[4],16)&255,pose=int(r[12])) for r in commands
               if n*period+126<=int(r[1])<(n+1)*period]
        super_move=plan['fighter']=='gen' or case['name'].startswith('double')
        if super_move:
            assert any(a[6]==16 and a[0xbe]==144-48*(n%3+1) for t,a,b in local)
        if plan['fighter']=='gen':
            late=[v for v in calls if v['command']==24 and v['lane']==0]
            countdown=[v['field'] for v in calls if v['command']==31 and v['lane']==0]
            if folder.name=='remaining-16':
                assert len(late)==1 and late[0]['pose']==97
                assert len(countdown)>=3 and all(59<=b-a<=61 for a,b in zip(countdown,countdown[1:]))
            else:assert not late and not countdown
            if folder.name=='followups-block':
                assert any(b[5]==2 and b[0x21]==14 for t,a,b in local)
                assert min(b[0x3e] for t,a,b in local)<144
        if plan['fighter']=='guy' and super_move:
            startup=21 if case['name'].endswith('-p') else 22
            assert any(v['command']==startup and v['lane']==0 for v in calls)
        cases.append(dict(fighter=plan['fighter'],fixture=folder.name,case=n,
            name=case['name'],super_input_accepted=super_move,
            minimum_defender_hp=min(b[0x3e] for t,a,b in local),commands=calls))

countdown=next(v for v in fine if v['fighter']=='gen' and v['rom_offset']==612941)
sample=next(v for v in countdown['candidates'] if v['file'].endswith('/PL11.PAC_00014.wav'))
assert sample['correlation']>.85 and sample['partial_correlation']>.87
assert sample['source_time_coverage']==1
evidence_path=R/'assets/sfx/voice_evidence.json';evidence=json.loads(evidence_path.read_text())
report=dict(source_rom_sha256=sha(R/'assets/Street Fighter Alpha 2 (USA).sfc'),
    cases=cases,source_sha256=proof,fine_ranking_sha256=sha(O/'fine-voice-rankings.json'),
    new_fixtures=27,total_control_cases=33,runtime_assignments_changed=False,
    confirmed=[dict(fighter='Gen',use='Recurring Shitenshu countdown sound after a successful hit',
        command=31,rom_offset=612941,brr_sha256=countdown['brr_sha256'],
        source=sample['file'],source_sha256=sample['source_sha256'],
        waveform_correlation=sample['correlation'],partial_correlation=sample['partial_correlation'],
        cadence_fields=60,runtime_hook=False)],
    findings=[
        'Gen late command 0x18 and recurring 0x1F occur in all three close hit controls, but neither occurs in the far or actual crouch-block controls. Chip damage alone is insufficient.',
        'Gen PL11.PAC_00014.wav positively matches the recurring 0x1F sample. Runtime integration awaits the actual Shitenshu countdown mechanic; no unused event slot or audio payload is allocated.',
        'Gen command 0x18 remains unresolved. Whole-clip rankings favor a short common grunt, but matching that short fragment is insufficient to identify the full 0.44-second source.',
        'Guy punch-super startup requests 0x15; kick-super startup requests 0x16. Both later request 0x18. Current generic super assignment is not validated by these captures.',
        'Guy special2 is a candidate for kick-super startup (spectral similarity 0.81426); special3 is a candidate for repeated 0x18 combo grunts (0.78821). Waveform evidence remains weak, so neither is assigned.',
        'Dan hurricane2 has no positive match to the later kick command 0x1B. Broader pitch alignment and full-source-coverage comparisons do not resolve it.'
    ],
    limitations=['These are the listed controller-driven fixtures, not an exhaustive move/voice inventory.',
        'Follow-up button presses are recorded as attempts; only explicitly checked super states and meter consumption prove super input acceptance.',
        'Waveform and spectral scores are comparison measures, not probabilities. Candidate scores do not authorize an event mapping.',
        'No gameplay, timing, mixer, packed data or installed ROM changes in this audit.'])
(O/'followup-voice-audit.json').write_text(json.dumps(report,indent=2)+'\n')
evidence['followup_voice_audit']=report
match=dict(fighter='gen',rom_offset=612941,brr_sha256=countdown['brr_sha256'],
    matched_wav=sample['file'],matched_sha256=sample['source_sha256'],
    semantic_correction='Shitenshu recurring countdown cue 0x1F; identified but not wired into runtime.')
if not any(v['fighter']=='gen' and v['rom_offset']==612941 for v in evidence['matches']):evidence['matches'].append(match)
note='Gen countdown sample identified as PL11.PAC_00014.wav; runtime countdown hook still pending. Late 0x18 grunt remains unresolved; block/chip controls must stay silent.'
if note not in evidence['pending']:evidence['pending'].append(note)
evidence_path.write_text(json.dumps(evidence,indent=2)+'\n')

catalog_path=R/'assets/sfx/voice_catalog.json';catalog=json.loads(catalog_path.read_text())
for who,number,note,uses in [
    ('Gen',14,'Confirmed against original command 0x1F / BRR 0x95A4D; fine waveform 0.86428. Identified sound has no runtime hook yet.',['Shitenshu recurring countdown after a successful hit']),
    ('Guy',105,'Candidate only: kick-super startup command 0x16, spectral similarity 0.81426; weak waveform match. No game assignment.',[]),
    ('Guy',106,'Candidate only: repeated combo command 0x18, spectral similarity 0.78821; weak waveform match. No game assignment.',[]),
    ('Dan',106,'Unresolved: later kick command 0x1B does not positively match this clip. No game assignment.',[])]:
    entry=next(v for v in catalog['clips'] if v['fighter']==who and v['number']==number)
    assert not entry.get('event') and not entry.get('events')
    entry.update(assignment_evidence=note,verified_uses=uses)
catalog_path.write_text(json.dumps(catalog,indent=2)+'\n')

review=O/'review/followup-voices.html';review.parent.mkdir(exist_ok=True)
def audio(p):
    assert p.is_file(),p
    return '<audio controls preload="none" src="'+html.escape(os.path.relpath(p,review.parent).replace('\\','/'),quote=True)+'"></audio>'
cards=[]
for who,offset,filename,status in [('gen',612941,'PL11.PAC_00014.wav','Confirmed countdown identity; runtime hook pending'),
    ('guy',619601,'special2.wav','Candidate: kick-super startup'),
    ('guy',622904,'special3.wav','Candidate: repeated combo grunt'),
    ('dan',594905,'hurricane2.wav','Unresolved: later kick sound')]:
    r=next(v for v in fine if v['fighter']==who and v['rom_offset']==offset)
    c=next(v for v in r['candidates'] if v['file'].endswith('/'+filename))
    cards.append('<article><h2>'+html.escape(who.capitalize()+': '+status)+'</h2><p>'+html.escape(filename)+
        '</p><p>SNES reference</p>'+audio(R/(r['snapshot']+'.wav'))+'<p>Supplied PS1 voice</p>'+audio(R/c['file'])+'</article>')
review.write_text('<!doctype html><meta charset="utf-8"><title>Follow-up voice audit</title>'
    '<style>body{font:18px system-ui;max-width:1050px;margin:40px auto;background:#16191f;color:#eef}'
    'article{padding:24px;margin:20px 0;background:#252a35}li{margin:14px 0}audio{width:100%}</style>'
    '<h1>Follow-up voice audit</h1><p>27 new controller-driven fixtures. Candidates remain unassigned; '
    'the installed Build 16 ROM is unchanged.</p><ul>'+''.join('<li>'+html.escape(v)+'</li>' for v in report['findings'])+
    '</ul>'+''.join(cards),encoding='utf-8')
print('PASS: 33 controls / 27 new fixtures; Gen countdown identity confirmed; runtime assignments unchanged.')
