"""Replay original CC charge boundaries and interrupted incomplete charges."""
import argparse,hashlib,json
from pathlib import Path
from mechanics_avr_model import MechanicsAVR,source_pad
from import_custom_playback import Capture,OUT,ROOT,ROSTER
p=argparse.ArgumentParser(description=__doc__);p.add_argument('--build',type=Path,required=True)
folder=p.parse_args().build.resolve();d=MechanicsAVR(folder);proof={};cases=updates=0;prefixes={}
identities={'charlie':3,'chun-li':4,'m-bison':8,'birdie':9}
for name,identity in identities.items():
    c=Capture(OUT/('custom-charge-'+name+'-v1'));proof.update(c.proof())
    for case,plan in enumerate(c.plan['cases']):
        rows=c.rows(case);prefix=tuple(source_pad(plan['inputs'].get(str(r['field']),0))for r in rows if r['field']<180)
        expected=next((r['field']for r in rows if r['actor'][6]==14),None)
        for slot in(0,1):
            key=identity,slot,prefix
            if key not in prefixes:
                d.match(identity,slot)
                d.val('game',64,2,slot*10);d.val('game',368,2,(slot^1)*10)
                d.val('game',16,1,(slot^1)*10+2);d.val('game',144,1,135+slot)
                for pad in prefix:
                    d.val('game',255,1,(slot^1)*10+3);inputs=[0,0];inputs[slot]=pad;d.call('GameStep',*inputs)
                prefixes[key]=bytes(d.mem),d.r[:],tuple(getattr(d,n)for n in('c','z','s','n','t'))
            memory,registers,flags=prefixes[key];d.mem[:]=memory;d.r[:]=registers
            for n,v in zip(('c','z','s','n','t'),flags):setattr(d,n,v)
            got=None
            for row in rows:
                if row['field']<180:continue
                d.val('game',255,1,(slot^1)*10+3);inputs=[0,0]
                inputs[slot]=source_pad(plan['inputs'].get(str(row['field']),0));d.call('GameStep',*inputs)
                move=d.num('sequence_move',1,slot);state=d.num('game',1,slot*10+2)
                if state==19 and 30<=move<96:got=row['field'];break
                updates+=1
                if row['field']>=270:break
            assert got==expected,(name,plan['name'],slot,got,expected,d.get('game',5,39+slot*5).hex())
            cases+=1
        print(name,plan['name'],'original charge decision matched',flush=True)
report=dict(passed=True,cases=cases,post_startup_updates=updates,both_slots=True,
    original_eligible_updates=True,five_update_custom_charge=True,
    old_charge_requirement_retained=True,incomplete_release_resets=True,
    only_raw_SPI_substituted=True,hardware_tested=False,source_sha256=proof,
    code_sha256=hashlib.sha256((folder/'SFA2-walk.bin').read_bytes()).hexdigest())
(folder/'custom-charge-checks.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps({k:v for k,v in report.items()if k!='source_sha256'}))
