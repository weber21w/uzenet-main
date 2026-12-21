"""Check every taunt against original CPU timelines in the linked AVR game."""
import argparse
import hashlib
import json
from pathlib import Path
import struct
from mechanics_avr_model import MechanicsAVR

ROOT=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser(description=__doc__)
p.add_argument('--build',type=Path,required=True)
folder=p.parse_args().build.resolve()
source=json.loads((ROOT/'assets/resources/combat/taunts.json').read_text())
roster=json.loads((ROOT/'assets/fighters.json').read_text())
device=MechanicsAVR(folder)
cases=frames=0
for name,record in source['fighters'].items():
    identity=next(i for i,f in enumerate(roster) if f.get('key',f['name'].lower())==name)
    for slot in (0,1):
        for face in (0,1):
            device.match(identity,slot,face)
            for age,expected in enumerate(record['frames'],1):
                inputs=[0,0];inputs[slot]=4 if age==1 else 0
                device.call('GameStep',*inputs)
                assert device.num('sequence_move',1,slot)==98,(name,slot,face,age,'selector')
                actual=list(struct.unpack('<BBbBB',device.get('super_frame',5,slot*5)))
                assert actual==expected,(name,slot,face,age,actual,expected)
                assert device.get('super_combat',31,slot*31).hex()==record['combat'][expected[4]],(name,age,'collision')
                assert device.call('GamePose',slot)==device.meta['fighter_registry'][identity][0]+expected[0]
                frames+=1
            device.call('GameStep',0,0)
            assert device.num('game',1,slot*10+2)==0,(name,'taunt completion')
            assert device.num('taunt_used')==1<<slot
            inputs=[0,0];inputs[slot]=4
            device.call('GameStep',*inputs)
            assert (device.num('sequence_move',1,slot)==98)==record['repeatable'],(name,'repeat limit')
            device.call('Round')
            assert device.num('taunt_used')==0,(name,'round reset')
            cases+=1
    print(name,record['updates'],'original updates matched in both slots/facings',flush=True)
# State eligibility, Select plus an attack, and the canonical snapshot field.
for state in range(24):
    device.match(0)
    device.val('game',state,1,2)
    accepted=device.call('TryTaunt',0)&255
    assert bool(accepted)==(state in (0,1,10)),state
    cases+=1
for obstruction in ('airborne','dead','ending','round_delay'):
    device.match(0)
    if obstruction=='airborne':device.val('game',10,1,6)
    elif obstruction=='dead':device.val('game',0,1,5)
    elif obstruction=='ending':device.val('game',1,1,27)
    else:device.val('game',1,1,26)
    assert not device.call('TryTaunt',0)&255,obstruction
    cases+=1
device.match(0)
device.call('GameStep',4|1,0)
assert device.num('taunt_used')==0 and device.num('sequence_move')!=98
count=device.flash[device.sym['net_state_count']]
ranges=[struct.unpack_from('<HB',device.flash,device.sym['net_state']+i*3) for i in range(count)]
assert (device.sym['taunt_used'],1) in ranges and sum(n for _,n in ranges)==326
assert (device.sym['custom_combos'],9) in ranges
report=dict(passed=True,cases=cases+1,original_frame_updates_checked=frames,all_14_fighters=True,
            both_slots_and_facings=True,original_poses_shapes_and_timing_exact=True,
            repeat_limit_and_Dan_exception=True,round_reset_and_canonical_state=True,
            real_game_step=True,only_raw_SPI_substituted=True,hardware_tested=False,
            code_sha256=hashlib.sha256((folder/'SFA2-walk.bin').read_bytes()).hexdigest())
(folder/'taunts-avr-checks.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps(report))
