"""Compare mode ground normals and cumulative drift with original updates."""
import argparse,hashlib,json
from pathlib import Path
from mechanics_avr_model import MechanicsAVR
from import_custom_playback import RESOURCE,ROOT,ROSTER
p=argparse.ArgumentParser(description=__doc__);p.add_argument('--build',type=Path,required=True)
p.add_argument('--fighter',default=None)
a=p.parse_args();folder=a.build.resolve();d=MechanicsAVR(folder)
resource_raw=RESOURCE.read_bytes();resource=json.loads(resource_raw);roster=json.loads((ROOT/'assets/fighters.json').read_text())
buttons=(1,2,1024,256,512,2048);cases=updates=0;peak=0
for name,_ in ROSTER:
    if a.fighter and name!=a.fighter:continue
    identity=next(i for i,f in enumerate(roster)if f.get('key',f['name'].lower())==name)
    record=resource['fighters'][name]
    for slot in(0,1):
        for face in(0,1):
            for move in range(6,18):
                d.match(identity,slot,face);base=10*slot
                d.val('game',280 if face else 120,2,base)
                d.val('game',120 if face else 280,2,(slot^1)*10)
                d.val('game',16,1,(slot^1)*10+2);d.val('game',255,1,(slot^1)*10+3)
                d.val('custom_timer',174,1,slot);d.val('game',144,1,135+slot)
                d.val('custom_fraction',4096,2,slot*2)
                crouch=move>=12
                if crouch:d.val('game',10,1,base+2)
                profile=record['profiles'][str(move)];fraction=4096;x=280 if face else 120
                for age,(frame,source,meta)in enumerate(zip(profile['frames'],profile['source'],profile['metadata']),1):
                    inputs=[0,0];inputs[slot]=(32 if crouch else 0)|(buttons[(move-6)%6]if age==1 else 0)
                    d.call('GameStep',*inputs)
                    if age==1 and not crouch:
                        idle,fraction=divmod(fraction+1024*25,8192);x+=-idle if face else idle
                    drift=0 if meta[0]&8 else record['drift_table'][(6 if crouch else 0)+(meta[0]&7)]*16
                    delta,fraction=divmod(fraction+(source[12]+drift)*25,8192)
                    x+=-delta if face else delta
                    expected=[v&255 for v in frame];expected[2]=delta&255
                    assert d.num('sequence_move',1,slot)==move,(name,slot,face,move,age,'move')
                    assert d.num('game',1,base+2)==19,(name,move,age,'left normal')
                    assert list(d.get('super_frame',5,slot*5))==expected,(name,slot,face,move,age,'frame',list(d.get('super_frame',5,slot*5)),expected)
                    assert d.num('game',2,base)==x,(name,slot,face,move,age,'source motion',d.num('game',2,base),x)
                    assert d.num('custom_fraction',2,slot*2)==fraction,(name,move,age,'fraction')
                    assert d.num('custom_flags')&(1<<slot),(name,move,age,'move latch')
                    assert bool(d.num('custom_flags')&(64<<slot))==crouch
                    updates+=1;peak=max(peak,d.peak)
                d.call('GameStep',0,0)
                assert d.num('game',1,base+2)==0,(name,move,'normal completion')
                cases+=1
    print(name,'ground normal timing, shapes and source drift matched',flush=True)
report=dict(passed=True,cases=cases,original_normal_updates=updates,all_14_fighters=not bool(a.fighter),
    both_slots_and_facings=True,real_game_step=True,only_raw_SPI_substituted=True,hardware_tested=False,
    maximum_observed_function_stack_bytes=peak,
    resource_sha256=hashlib.sha256(resource_raw).hexdigest(),
    code_sha256=hashlib.sha256((folder/'SFA2-walk.bin').read_bytes()).hexdigest())
(folder/('custom-ground-'+a.fighter+'-checks.json'if a.fighter else'custom-ground-avr-checks.json')).write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps(report))
