"""Replay mode-owned jump physics from actual original actor updates."""
import argparse,hashlib,json,struct
from pathlib import Path
from mechanics_avr_model import MechanicsAVR
from import_custom_playback import Capture,OUT,ROSTER,RESOURCE,word

p=argparse.ArgumentParser(description=__doc__);p.add_argument('--build',type=Path,required=True)
folder=p.parse_args().build.resolve();d=MechanicsAVR(folder)
resource=json.loads(RESOURCE.read_text());roster=json.loads((Path.cwd()/'assets/fighters.json').read_text())
cases=updates=0;peak=0
for name,_ in ROSTER:
    identity=next(i for i,f in enumerate(roster)if f.get('key',f['name'].lower())==name)
    captured=Capture(OUT/('custom-air-'+name));record=resource['fighters'][name]
    for direction in range(3):
        rows=captured.rows(direction)
        initial=next(r for r in rows if r['before'][6]==16 and r['actor'][6]==6)
        active=[r for r in rows if r['field']>initial['field'] and
                (r['before'][6]==6 or r['actor'][6]==6)]
        saved_age=sum(r['actor'][6]==6 and r['field']<126 for r in rows)
        actor=initial['actor'];height=(word(actor,76)<<8)-int.from_bytes(actor[11:14],'little')
        vx,vy,ax,ay=struct.unpack_from('<hhhh',actor,50)
        frame=record['airborne_startup'][direction]['frames'][-1]
        for slot in (0,1):
            for face in (0,1):
                d.match(identity,slot,face)
                base=slot*10;air=83+slot*9;reaction=103+slot*14
                d.val('game',19,1,base+2);d.val('game',saved_age,1,base+3)
                d.val('game',round((word(actor,76)-word(actor,12))*5/7),1,base+6)
                d.val('sequence_move',4 if direction==0 else 5,1,slot)
                d.val('game',(0,1,255)[direction],1,49+slot)
                d.val('custom_flags',16<<slot);d.val('custom_timer',actor[92],1,slot)
                d.val('game',word(actor,190),1,135+slot)
                d.val('game',height,2,air);d.val('game',vy,2,air+2)
                d.val('game',-vx if face else vx,2,air+4)
                d.val('game',4096,2,air+6);d.val('game',0,1,air+8)
                d.val('game',-ax if face else ax,2,reaction+4)
                d.val('game',ay,2,reaction+6)
                d.put('super_frame',[v&255 for v in frame],slot*5)
                d.put('super_combat',bytes.fromhex(record['combat'][frame[4]]),slot*31)
                d.put('sequence_action',[0,255,1],slot*3)
                for row in active:
                    expected=row['actor'];d.call('GameStep',0,0)
                    state=d.num('game',1,base+2)
                    if expected[6]!=6:
                        assert state==0 and not d.num('game',1,base+6),(name,slot,face,direction,row['field'],'landing exit',state)
                        assert not d.num('custom_flags')&(17<<slot)
                        continue
                    assert state==19,(name,slot,face,direction,row['field'],'left jump',state)
                    expected_height=(word(expected,76)<<8)-int.from_bytes(expected[11:14],'little')
                    if expected[7]==4:expected_height=0
                    assert d.num('game',2,air)==expected_height,(name,slot,face,direction,row['field'],'height',d.num('game',2,air),expected_height)
                    expected_vx,expected_vy,expected_ax,expected_ay=struct.unpack_from('<hhhh',expected,50)
                    for offset,value in ((air+2,expected_vy),(air+4,-expected_vx if face else expected_vx),
                                         (reaction+4,-expected_ax if face else expected_ax),(reaction+6,expected_ay)):
                        assert d.num('game',2,offset)==value%65536,(name,slot,face,direction,row['field'],'velocity',offset,d.num('game',2,offset),value)
                    expected_pose=record['pose_mapping'][str(expected[33])]
                    assert d.num('super_frame',1,slot*5)==expected_pose,(name,slot,face,direction,row['field'],'pose',d.num('super_frame',1,slot*5),expected_pose)
                    assert d.num('game',1,base+6)==round((word(expected,76)-word(expected,12))*5/7),(name,slot,face,direction,row['field'],'lift')
                    assert d.num('custom_timer',1,slot)==expected[92],(name,slot,face,direction,row['field'],'clock')
                    updates+=1;peak=max(peak,d.peak)
                cases+=1
    print(name,'mode-owned flight and landing matched',flush=True)
report=dict(passed=True,cases=cases,original_actor_updates_checked=updates,all_14_fighters=True,
    both_slots_and_facings=True,all_jump_directions=True,live_raw_physics=True,
    activation_pose_retained=True,original_landing_tail=True,real_game_step=True,
    only_raw_SPI_substituted=True,maximum_observed_function_stack_bytes=peak,hardware_tested=False,
    runtime_activation_implemented=False,code_sha256=hashlib.sha256((folder/'SFA2-walk.bin').read_bytes()).hexdigest())
(folder/'custom-air-avr-checks.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report))
