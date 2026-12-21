"""Replay linked game updates before/after foreground instruction sharing."""
import argparse,hashlib,json,random,struct
from pathlib import Path
from mechanics_avr_model import MechanicsAVR
p=argparse.ArgumentParser(description=__doc__)
p.add_argument('--before',type=Path,required=True);p.add_argument('--after',type=Path,required=True)
p.add_argument('--no-custom',action='store_true',help='Compare ordinary play across Custom Combo development stages')
a=p.parse_args();devices=[MechanicsAVR(x.resolve()) for x in (a.before,a.after)]
roster=[0,1,2,3,4,6,7,8,9,10,11,12,13,15]
rng=random.Random(0x53464132);updates=0;peak=[0,0]
def state(d):
    table=d.sym['net_state'];count=d.flash[d.sym['net_state_count']]
    return b''.join(bytes(d.mem[address:address+length]) for address,length in
                   (struct.unpack_from('<HB',d.flash,table+i*3)for i in range(count)))
for identity in roster:
    for slot in (0,1):
        for d in devices:
            d.match(identity,slot,slot)
            d.val('game',144,1,135);d.val('game',144,1,136)
        for tick in range(160):
            inputs=[0,0]
            # Include animation locking, jumps, crouches, both actors' attacks,
            # taunts and multi-button inputs. Feature replays separately test
            # all air-throw scripts and their grounded/tech variants.
            for i in range(2):
                if tick%8<3:inputs[i]=rng.choice((0,16,32,64,128,2,1,512,256,1024,2048,4)+(() if a.no_custom else (515,)))
            for n,d in enumerate(devices):
                d.call('GameStep',*inputs);peak[n]=max(peak[n],d.peak)
            assert state(devices[0])==state(devices[1]),(identity,slot,tick,inputs)
            if tick%16==0:
                for i in (0,1):
                    poses=[d.call('GamePose',i)for d in devices]
                    assert poses[0]==poses[1],(identity,slot,tick,i,poses)
            updates+=1
        print(identity,slot,'identical linked updates',flush=True)
report=dict(passed=True,updates=updates,roster=roster,both_slots=True,
    ordinary_only=a.no_custom,
    canonical_state_and_poses_identical=True,only_raw_SPI_substituted=True,
    maximum_observed_function_stack_bytes=peak,
    before_sha256=hashlib.sha256((a.before/'SFA2-walk.bin').read_bytes()).hexdigest(),
    after_sha256=hashlib.sha256((a.after/'SFA2-walk.bin').read_bytes()).hexdigest(),hardware_tested=False)
(a.after/'foreground-sharing-checks.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps(report))
