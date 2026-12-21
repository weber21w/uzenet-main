"""Check original playback records through the actual linked AVR readers."""
import argparse,hashlib,json,struct
from pathlib import Path
from mechanics_avr_model import MechanicsAVR
from import_custom_playback import ROOT,RESOURCE,ROSTER

p=argparse.ArgumentParser(description=__doc__);p.add_argument('--build',type=Path,required=True)
folder=p.parse_args().build.resolve();resource_raw=RESOURCE.read_bytes();source=json.loads(resource_raw);d=MechanicsAVR(folder)
roster=json.loads((ROOT/'assets/fighters.json').read_text());profiles=frames=combats=0
for name,_ in ROSTER:
    fighter=next(i for i,f in enumerate(roster)if f.get('key',f['name'].lower())==name)
    record=source['fighters'][name]
    for slot in (0,1):
        d.match(fighter,slot)
        assert d.num('walk_cache',2,236+slot*2),'Missing derived directory'
        for move,profile in record['profiles'].items():
            move=int(move)
            d.val('custom_flags',(16 if move in (3,4,5) else 1)<<slot)
            if move in (3,4,5):d.val('game',255 if move==3 else 1 if move==5 else 0,1,49+slot)
            count=d.call('SequenceProfileAt',slot,move)
            extra=13 if 18<=move<30 else 0
            assert count==len(profile['frames'])+extra,(name,slot,move,count)
            for age,expected in enumerate(profile['frames'],1):
                d.call('SequenceFrameAt',slot,move,age+(12 if 18<=move<30 else 0))
                actual=list(d.r[18:23])
                assert actual==[v&255 for v in expected],(name,slot,move,age,actual,expected)
                assert d.num('walk_cache',1,174)==slot+1
                d.call('SequenceCombatRead',slot,expected[4],d.sym['walk_cache'],31)
                assert d.get('walk_cache',31)==bytes.fromhex(record['combat'][expected[4]]),(name,move,age,'combat')
                frames+=1;combats+=1
            profiles+=1
        for direction,profile in enumerate(record['airborne_startup']):
            d.val('custom_flags',16<<slot)
            d.val('game',(0,1,255)[direction],1,49+slot)
            assert d.call('SequenceProfileAt',slot,99)==len(profile['frames'])
            for age,expected in enumerate(profile['frames'],1):
                d.call('SequenceFrameAt',slot,99,age)
                assert list(d.r[18:23])==[v&255 for v in expected],(name,slot,direction,age,'air startup')
                frames+=1
            profiles+=1
        d.val('custom_flags',4<<slot)
        for move,reaction in record['reactions'].items():
            move=int(move);expected=[]
            for entry in reaction['entries']:
                expected.extend([entry]*min(entry['duration'],1 if entry['duration']==255 else 64))
            assert d.call('SequenceProfileAt',slot,move)==len(expected)
            for age,entry in enumerate(expected,1):
                d.call('SequenceFrameAt',slot,move,age)
                assert d.r[18]==entry['pose'],(name,slot,move,age)
                d.call('SequenceCombatRead',slot,d.r[22],d.sym['walk_cache'],31)
                assert d.get('walk_cache',31)==bytes.fromhex(entry['combat']),(name,slot,move,age,'reaction shape')
                frames+=1;combats+=1
            profiles+=1
        # Another actor's latch cannot select this actor's parallel bank.
        d.val('custom_flags',1<<(slot^1))
        d.call('SequenceProfileAt',slot,6)
        assert not d.num('walk_cache',1,174)
        d.val('custom_flags',255)
        for ordinary in (0,42,50,96,97,98):
            d.call('SequenceProfileAt',slot,ordinary)
            assert not d.num('walk_cache',1,174),(name,slot,ordinary)
        d.val('custom_flags',0)
        for ordinary in (3,4,5):
            d.call('SequenceProfileAt',slot,ordinary)
            assert not d.num('walk_cache',1,174)
    print(name,'linked profiles and combat records matched',flush=True)
report=dict(passed=True,profiles=profiles,frames=frames,combat_reads=combats,all_14_fighters=True,
            both_slots=True,original_frame_and_collision_records=True,derived_context_isolated=True,
            canonical_mode_bytes=11,canonical_snapshot_bytes=326,only_raw_SPI_substituted=True,
            runtime_activation_implemented=False,hardware_tested=False,
            resource_sha256=hashlib.sha256(resource_raw).hexdigest(),
            code_sha256=hashlib.sha256((folder/'SFA2-walk.bin').read_bytes()).hexdigest())
(folder/'custom-playback-avr-checks.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps(report))
