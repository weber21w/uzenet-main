"""Replay retained original whiff-cancel controllers through linked GameStep."""
import argparse,hashlib,json
from pathlib import Path
from mechanics_avr_model import MechanicsAVR
from import_custom_playback import Capture,OUT,ROSTER,RESOURCE,ROOT
p=argparse.ArgumentParser(description=__doc__);p.add_argument('--build',type=Path,required=True)
p.add_argument('--fighter',default='ryu');a=p.parse_args();folder=a.build.resolve();d=MechanicsAVR(folder)
raw=RESOURCE.read_bytes();resource=json.loads(raw);roster=json.loads((ROOT/'assets/fighters.json').read_text())
BUTTONS=((2,1),(512,2),(1024,1024),(1,256),(256,512),(2048,2048))
def pad(value):return (value&0xfc)+sum(new for old,new in BUTTONS if value&old)
cases=updates=0
prefixes={}
for name,_ in ROSTER:
    if a.fighter!='all' and name!=a.fighter:continue
    identity=next(i for i,f in enumerate(roster)if f.get('key',f['name'].lower())==name)
    capture=Capture(OUT/('custom-cancel-'+name+'-v2'));record=resource['fighters'][name]
    for index,case in enumerate(capture.plan['cases']):
        if not case.get('custom'):continue
        expected={r['field']:r for r in capture.rows(index)}
        for slot in(0,1):
            # The original can spend multiple video fields on one update.
            # Compare actor updates, as the retained animation profiles do.
            prefix=tuple(pad(case['inputs'].get(str(field),0))for field in range(180)if field in expected)
            key=identity,slot,prefix
            if key not in prefixes:
                d.match(identity,slot)
                d.val('game',120,2,slot*10);d.val('game',280,2,(slot^1)*10)
                d.val('game',16,1,(slot^1)*10+2);d.val('game',255,1,(slot^1)*10+3)
                d.val('game',144,1,135+slot)
                for value in prefix:
                    d.val('game',255,1,(slot^1)*10+3)
                    inputs=[0,0];inputs[slot]=value;d.call('GameStep',*inputs)
                prefixes[key]=bytes(d.mem),d.r[:],tuple(getattr(d,n)for n in('c','z','s','n','t'))
            memory,registers,flags=prefixes[key];d.mem[:]=memory;d.r[:]=registers
            for n,v in zip(('c','z','s','n','t'),flags):setattr(d,n,v)
            for field in range(180,261):
                if field not in expected:continue
                d.val('game',255,1,(slot^1)*10+3)
                inputs=[0,0];inputs[slot]=pad(case['inputs'].get(str(field),0))
                d.call('GameStep',*inputs)
                actor=expected[field]['actor'];state=d.num('game',1,slot*10+2)
                if actor[6] in(10,14):
                    assert state==19,(name,case['name'],slot,field,'source attack missing',state)
                    pose=record['pose_mapping'][str(actor[33])]
                    assert d.num('super_frame',1,slot*5)==pose,(name,case['name'],slot,field,'pose',d.num('super_frame',1,slot*5),pose,d.num('sequence_move',1,slot),d.num('game',1,slot*10+3))
                else:assert state!=19,(name,case['name'],slot,field,'unexpected attack',d.num('sequence_move',1,slot))
                updates+=1
            cases+=1
        print(name,case['name'],'original cancel decisions matched',flush=True)
report=dict(passed=True,cases=cases,original_updates=updates,both_slots=True,
    original_actor_updates_only=True,
    controller_replay=True,only_raw_SPI_substituted=True,hardware_tested=False,
    resource_sha256=hashlib.sha256(raw).hexdigest(),
    code_sha256=hashlib.sha256((folder/'SFA2-walk.bin').read_bytes()).hexdigest())
(folder/('custom-cancel-'+a.fighter+'-checks.json')).write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report))
