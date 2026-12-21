"""Summarize executed SNES sound queues without guessing voice semantics."""
import csv,hashlib,json
from pathlib import Path

R=Path(__file__).resolve().parents[1];O=R/'build/voice-states'

def commands(folder):
    result=[]
    for r in csv.reader((folder/'commands.csv').open()):
        if r[0]!='combat' or r[2]!='c06309':continue
        result.append(dict(field=int(r[1]),command=int(r[3],16)&255,
                           channel=int(r[4],16)&255,hp=[int(r[8]),int(r[9])],
                           states=[int(r[10]),int(r[11])],poses=[int(r[12]),int(r[13])]))
    return result

def main():
    cases=[];proof={}
    for plan in sorted(O.glob('*/*-all/plan.json')):
        folder=plan.parent;meta=json.loads(plan.read_text())
        trace=folder/'commands.csv'
        if not trace.exists():continue
        rows=commands(folder)
        observations=[dict(field=int(r[1]),hp=int(r[5])) for r in csv.reader((folder/'events.csv').open()) if r[0]=='combat']
        for p in (plan,trace,folder/'inputs.txt',folder/'events.csv'):
            proof[p.relative_to(R).as_posix()]=hashlib.sha256(p.read_bytes()).hexdigest()
        for case in meta['cases']:
            first=case['first_field'];last=first+case['fields']
            part=[r for r in rows if first+126<=r['field']<last]
            health=[r['hp'][0] for r in part]+[r['hp'] for r in observations if first+126<=r['field']<last]
            cases.append(dict(fighter=meta['fighter'],mode=meta['mode'],opponent_id=meta['opponent_id'],
                              button=case['button'],first_field=first,fields=case['fields'],
                              minimum_observed_hp=min(health,default=144),
                              original_ko=any(r['hp'][0]>=32768 for r in part),
                              commands=sorted(set(r['command'] for r in part)),
                              events=part))
    tech=[]
    for c in cases:
        if c['mode']!='tech':continue
        control=next((v for v in cases if v['fighter']==c['fighter'] and v['mode']=='thrown'),None)
        if control:
            tech.append(dict(fighter=c['fighter'],escape_hp=c['minimum_observed_hp'],control_hp=control['minimum_observed_hp'],
                             damage_reduced=c['minimum_observed_hp']>control['minimum_observed_hp'],
                             escape_commands=c['commands'],control_commands=control['commands']))
    report=dict(source_rom_sha256=hashlib.sha256((R/'assets/Street Fighter Alpha 2 (USA).sfc').read_bytes()).hexdigest(),
                method='Controller-driven fixtures, all eight DSP channels, BRR content-change detection, and executed CPU queue calls',
                limitations=['Results apply to these normal-hit, HP=1 KO and normal-throw fixtures, not every possible attack or KO.',
                             'No clip is assigned from a weak waveform ranking or absence of an event.',
                             'Queue command numbers alone are not character-specific sample identities.'],
                cases=cases,throw_escape_controls=tech,source_sha256=proof)
    dest=O/'command-audit.json';dest.write_text(json.dumps(report,indent=2)+'\n')
    print('Cases:',len(cases),'normal-hit cases:',sum(c['mode']=='damage' for c in cases),
          'KO controls:',sum(c['original_ko'] for c in cases if c['mode']=='ko'))
    for t in tech:print(t)
    print(dest)

if __name__=='__main__':main()
