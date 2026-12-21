"""Replay original air-normal completion and repeat inputs with live flight."""
import argparse,hashlib,json,struct
from pathlib import Path
from mechanics_avr_model import MechanicsAVR,source_pad
from import_custom_playback import Capture,OUT,RESOURCE,ROOT,ROSTER,word
p=argparse.ArgumentParser(description=__doc__);p.add_argument('--build',type=Path,required=True)
p.add_argument('--fighter',default='ryu');args=p.parse_args();folder=args.build.resolve();d=MechanicsAVR(folder)
raw=RESOURCE.read_bytes();resource=json.loads(raw);roster=json.loads((ROOT/'assets/fighters.json').read_text())
cases=updates=0
for name,_ in ROSTER:
    if args.fighter!='all'and name!=args.fighter:continue
    identity=next(i for i,f in enumerate(roster)if f.get('key',f['name'].lower())==name)
    capture=Capture(OUT/('custom-air-chain-'+name+'-v1'));record=resource['fighters'][name]
    for case,plan in enumerate(capture.plan['cases']):
        rows=capture.rows(case);initial=next(r for r in rows if r['before'][6]==16 and r['actor'][6]==6)
        actor=initial['actor'];age=sum(r['actor'][6]==6 and r['field']<126 for r in rows)
        direction=bool(plan['direction']);frame=record['airborne_startup'][int(direction)]['frames'][-1][:]
        frame[1]=round((word(actor,76)-word(actor,12))*5/7);frame[3]=0
        for slot in(0,1):
            face=slot;d.match(identity,slot,face);base=slot*10;air=83+slot*9;reaction=103+slot*14
            d.val('game',16,1,(slot^1)*10+2);d.val('game',255,1,(slot^1)*10+3)
            d.val('game',19,1,base+2);d.val('game',age,1,base+3);d.val('game',frame[1],1,base+6)
            d.val('game',int(direction),1,49+slot);d.val('sequence_move',5 if direction else 4,1,slot)
            d.val('custom_flags',16<<slot);d.val('custom_timer',actor[92],1,slot)
            d.val('game',word(actor,190),1,135+slot)
            height=(word(actor,76)<<8)-int.from_bytes(actor[11:14],'little')
            vx,vy,ax,ay=struct.unpack_from('<hhhh',actor,50)
            d.val('game',height,2,air);d.val('game',vy,2,air+2);d.val('game',-vx if face else vx,2,air+4)
            d.val('game',4096,2,air+6);d.val('game',0,1,air+8)
            d.val('game',-ax if face else ax,2,reaction+4);d.val('game',ay,2,reaction+6)
            d.put('super_frame',[v&255 for v in frame],slot*5)
            d.put('super_combat',bytes.fromhex(record['combat'][frame[4]]),slot*31)
            d.put('sequence_action',[0,255,1],slot*3)
            for row in rows:
                if row['field']<=initial['field']:continue
                expected=row['actor'];inputs=[0,0];inputs[slot]=source_pad(plan['inputs'].get(str(row['field']),0))
                d.call('GameStep',*inputs)
                if expected[6]!=6:
                    assert d.num('game',1,base+2)==0,(name,case,slot,row['field'],'landing completion')
                    break
                pose=record['pose_mapping'][str(expected[33])]
                assert d.num('super_frame',1,slot*5)==pose,(name,case,slot,row['field'],'pose',d.num('super_frame',1,slot*5),pose)
                h=(word(expected,76)<<8)-int.from_bytes(expected[11:14],'little')
                if expected[7]==4:h=0
                assert d.num('game',2,air)==h,(name,case,slot,row['field'],'height',d.num('game',2,air),h)
                vx,vy,ax,ay=struct.unpack_from('<hhhh',expected,50)
                for offset,value in((air+2,vy),(air+4,-vx if face else vx),(reaction+4,-ax if face else ax),(reaction+6,ay)):
                    assert d.num('game',2,offset)==value%65536,(name,case,slot,row['field'],'kinematics',offset,d.num('game',2,offset),value)
                updates+=1
            cases+=1
        print(name,plan['name'],'air repeat decision matched',flush=True)
report=dict(passed=True,cases=cases,original_updates=updates,both_slots_and_facings=True,
    completion_and_repeat_controller_replay=True,live_raw_flight=True,
    only_raw_SPI_substituted=True,hardware_tested=False,
    resource_sha256=hashlib.sha256(raw).hexdigest(),
    code_sha256=hashlib.sha256((folder/'SFA2-walk.bin').read_bytes()).hexdigest())
(folder/('custom-air-chain-'+args.fighter+'-checks.json')).write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report))
