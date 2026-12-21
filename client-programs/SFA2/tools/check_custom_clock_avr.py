"""Compare the linked mode clock with eligible original actor updates."""
import argparse,hashlib,json
from pathlib import Path
from import_custom_playback import Capture,OUT,ROSTER,word
from mechanics_avr_model import MechanicsAVR

p=argparse.ArgumentParser(description=__doc__);p.add_argument('--build',type=Path,required=True)
folder=p.parse_args().build.resolve();device=MechanicsAVR(folder)
vectors=set();source_updates=0;proof={}
for name,_ in ROSTER:
    capture=Capture(OUT/('custom-controls-'+name+'-v1'))
    for case in range(len(capture.plan['cases'])):
        for row in capture.rows(case):
            before,after=row['before'],row['actor']
            if not before[92] or not after[92] or after[5] or after[92]>before[92]:continue
            expected_timer=before[92]-1
            expected_meter=max(0,word(before,190)-int(bool(expected_timer)))
            assert (after[92],word(after,190))==(expected_timer,expected_meter),(name,case,row['field'])
            vectors.add((before[92],word(before,190),after[92],word(after,190)))
            source_updates+=1
    proof.update(capture.proof())
for timer,meter,expected_timer,expected_meter in sorted(vectors):
    device.fresh();device.val('custom_timer',timer);device.val('game',meter,1,135)
    device.call('CustomClock',0)
    assert device.num('custom_timer')==expected_timer and device.num('game',1,135)==expected_meter
cases=len(vectors)
for owner in (0,1,2):
    for first in (0,1,2,78,174):
        for second in (0,1,2,78,174):
            device.fresh()
            device.put('custom_timer',[first,second])
            device.put('custom_flags',[255])
            device.val('game',144,1,135);device.val('game',77,1,136)
            device.call('CustomClock',owner)
            for slot,(timer,meter) in enumerate(((first,144),(second,77))):
                run=bool(timer and (not owner or owner==slot+1))
                remaining=timer-int(run)
                assert device.num('custom_timer',1,slot)==remaining
                assert device.num('game',1,135+slot)==meter-int(run and remaining>0)
            assert device.num('custom_flags')==255,'The current-move latch must survive expiry'
            cases+=1
for ending_offset in (26,27):
    device.fresh();device.put('custom_timer',[100,100]);device.val('game',1,1,ending_offset)
    device.call('CustomClock',0);assert device.get('custom_timer',2)==bytes([100,100]);cases+=1
for slot in (0,1):
    for meter in (0,47,48,143,144):
        device.match(0,slot)
        device.val('custom_timer',1,1,slot);device.val('game',meter,1,135+slot)
        device.call('GainSuper',slot,9)
        assert device.num('game',1,135+slot)==meter and device.num('game_meter_event')==0
        cases+=1
device.match(0);device.put('custom_combos',[255]*11);device.call('Round')
assert device.get('custom_combos',11)==bytes(11)
report=dict(passed=True,cases=cases,original_actor_updates_checked=source_updates,unique_source_vectors=len(vectors),
            clock_during_contact_pause=True,super_pause_owner_only=True,sticky_move_flag_preserved=True,
            gain_suppression_and_round_reset=True,only_raw_SPI_substituted=True,hardware_tested=False,
            code_sha256=hashlib.sha256((folder/'SFA2-walk.bin').read_bytes()).hexdigest(),source_sha256=proof)
(folder/'custom-clock-avr-checks.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps({k:v for k,v in report.items() if k!='source_sha256'}))
