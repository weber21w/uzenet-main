"""Replay the victim side of original CC contacts through linked game updates.

Strike receives source-derived region flags and a seeded damage amount. This
isolates contact clocks, reaction pose selection and return to input handling;
controller collision/region acquisition and projectile physics are separate.
"""
import argparse,hashlib,json
from pathlib import Path
from import_custom_playback import Capture,OUT,RESOURCE,ROOT,combat_record
from mechanics_avr_model import MechanicsAVR
p=argparse.ArgumentParser(description=__doc__);p.add_argument('--build',type=Path,required=True)
folder=p.parse_args().build.resolve();d=MechanicsAVR(folder)
source_bytes=RESOURCE.read_bytes();source=json.loads(source_bytes)
rom=(ROOT/'assets/Street Fighter Alpha 2 (USA).sfc').read_bytes();proof={};cases=updates=0
for name,identity in(('ryu',0),('ken',1),('sagat',2)):
    c=Capture(OUT/('custom-contact-'+name+'-v2'));proof.update(c.proof());raw=(c.folder/'frames.bin').read_bytes()
    for case in(0,4):
        event=next(f for f in range(c.period)if raw[(case*c.period+f)*576+4+46] and raw[(case*c.period+f)*576+4+39])
        b=raw[(case*c.period+event)*576:(case*c.period+event+1)*576];actor,victim=b[4:260],b[260:516]
        assert victim[162]==0,'Retain the actual victim identity, not the requested menu fixture ID'
        packed=bytes.fromhex(combat_record(actor,b[516:532],b[532:548],b[548:576],True,rom));impact=packed[17:30]
        for slot in(0,1):
            target=slot^1;face=slot;d.match(identity,slot,face)
            if identity==0:
                d.val('game_player',0);d.val('game_opponent',2);d.call('FighterSelect');d.call('Round');d.val('game',0,1,26)
            d.val('game',128,2,0);d.val('game',160,2,10)
            d.val('game',0,1,4);d.val('game',1,1,14)
            d.val('custom_flags',1<<slot);d.val('game',19,1,slot*10+2)
            d.val('sequence_move',6 if case==0 else 8,1,slot)
            d.mem[0x3200:0x320d]=impact;d.setword(12,0x3200);d.r[14]=d.r[15]=0
            body=victim[67]not in(0,8);d.r[10]=129|(64 if body else 0);d.r[8]=impact[12]
            d.call('Strike',target,face,1,0,0)
            assert d.num('custom_pause',1,target)==victim[46]
            d.val('game',21,1,slot*10+2) # Quarantine the already tested attacker.
            for field in range(event+1,c.period):
                if not c.eligible[(case*c.period+field)*2]&2:continue
                d.call('GameStep',0,0)
                expected=raw[(case*c.period+field)*576+260:(case*c.period+field)*576+516]
                state=d.num('game',1,target*10+2)
                assert d.num('custom_pause',1,target)==expected[46],(name,case,slot,field,'pause',d.num('custom_pause',1,target),expected[46])
                if expected[5]==2:
                    assert state==5,(name,case,slot,field,'hurt state',state)
                    pose=d.call('GamePose',target)-d.num('walk_cache',2,200+target*18)
                    want=source['fighters']['ryu']['pose_mapping'][str(expected[33])]
                    assert pose==want,(name,case,slot,field,'pose',pose,want,d.num('game',1,133+target))
                    assert d.num('custom_flags')&(4<<target)
                else:
                    assert state==0,(name,case,slot,field,'return to input',state)
                    assert not d.num('custom_flags')&(4<<target)
                    break
                updates+=1
            else:raise AssertionError((name,case,slot,'No recovery'))
            cases+=1
        print(name,c.plan['cases'][case]['name'],'victim clocks and poses matched',flush=True)
report=dict(passed=True,cases=cases,original_victim_updates=updates,both_slots_and_facings=True,
    reaction_entry_counter_and_recovery_replay=True,source_hurt_poses=True,
    source_region_selection_seeded=True,attacker_quarantined_after_contact=True,
    controller_collision_acquisition_tested=False,projectile_physics_tested=False,
    only_raw_SPI_substituted=True,hardware_tested=False,source_sha256=proof,
    resource_sha256=hashlib.sha256(source_bytes).hexdigest(),
    code_sha256=hashlib.sha256((folder/'SFA2-walk.bin').read_bytes()).hexdigest())
(folder/'custom-contact-victim-checks.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps({k:v for k,v in report.items()if k!='source_sha256'}))
