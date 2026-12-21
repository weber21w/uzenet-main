"""Check activation through GameStep against retained original playback."""
import argparse, hashlib, json, struct
from pathlib import Path
from mechanics_avr_model import MechanicsAVR
from import_custom_playback import RESOURCE, ROOT, ROSTER, Capture, OUT, word

p=argparse.ArgumentParser(description=__doc__)
p.add_argument('--build',type=Path,required=True)
p.add_argument('--air-only',action='store_true')
args=p.parse_args();folder=args.build.resolve();d=MechanicsAVR(folder)
source=json.loads(RESOURCE.read_text());roster=json.loads((ROOT/'assets/fighters.json').read_text())
cases=updates=0
for name,_ in ([] if args.air_only else ROSTER):
    identity=next(i for i,f in enumerate(roster)if f.get('key',f['name'].lower())==name)
    profile=source['fighters'][name]['profiles']['99']
    for slot in (0,1):
        for face in (0,1):
            d.match(identity,slot,face)
            d.val('game',144,1,135+slot)
            for age,frame in enumerate(profile['frames'],1):
                inputs=[0,0];inputs[slot]=259 if age==1 else 0
                d.call('GameStep',*inputs)
                expected=[v&255 for v in frame]
                if age==len(profile['frames']):expected[3]=0
                assert list(d.get('super_frame',5,slot*5))==expected,(name,slot,face,age,'frame',list(d.get('super_frame',5,slot*5)),expected)
                assert d.num('game',1,slot*10+2)==(0 if age==len(profile['frames']) else 19),(name,age,'state')
                assert d.num('custom_timer',1,slot)==(174 if age==len(profile['frames']) else 0),(name,age,'clock')
                assert d.num('game',1,135+slot)==144,(name,age,'meter during startup')
                assert (d.call('GameSuperPause')&255)==(slot+1 if expected[3]&1 else 0),(name,age,'freeze')
                updates+=1
            cases+=1
    print(name,'ground activation and freeze matched',flush=True)

# Every compact edge chord, meter boundary and slot; no delayed chord assembly.
buttons=(1,2,1024,256,512,2048)
for slot in ([] if args.air_only else (0,1)):
    for meter in (0,47,48,96,144):
        for bits in range(64):
            d.match(0,slot);d.val('game',meter,1,135+slot)
            inputs=[0,0];inputs[slot]=sum(v for i,v in enumerate(buttons)if bits&(1<<i))
            d.call('GameStep',*inputs)
            punches=bits&7;kicks=bits>>3
            accepted=meter>=48 and punches and kicks and (punches.bit_count()>1 or kicks.bit_count()>1)
            assert (d.num('sequence_move',1,slot)==99)==bool(accepted),(slot,meter,bits,'recognition')
            cases+=1

air_cases=air_updates=0
for name,_ in ROSTER:
    identity=next(i for i,f in enumerate(roster)if f.get('key',f['name'].lower())==name)
    record=source['fighters'][name];capture=Capture(OUT/('custom-air-'+name))
    for direction in range(3):
        rows=capture.rows(direction)
        first=next(r for r in rows if r['actor'][6]==16 and r['before'][6]==6)
        before=first['before'];age=sum(r['actor'][6]==6 and r['field']<first['field'] for r in rows)
        profile=record['airborne_startup'][direction]
        for slot in (0,1):
            for face in (0,1):
                d.match(identity,slot,face)
                base=slot*10
                d.val('game',144,1,135+slot)
                d.val('game',4 if identity<2 else 19,1,base+2)
                d.val('game',age,1,base+3)
                d.val('game',round((word(before,76)-word(before,12))*5/7),1,base+6)
                d.val('sequence_move',4 if direction==0 else 5,1,slot)
                dx=(0,1,255)[direction]
                if identity<2 and face:dx=(-dx)&255
                d.val('game',dx,1,49+slot)
                for n,frame in enumerate(profile['frames'],1):
                    inputs=[0,0];inputs[slot]=259 if n==1 else 0
                    d.call('GameStep',*inputs)
                    expected=[v&255 for v in frame]
                    expected[1]=round((word(before,76)-word(before,12))*5/7)
                    if n==len(profile['frames']):expected[3]=0
                    assert list(d.get('super_frame',5,slot*5))==expected,(name,slot,face,direction,n,'air activation frame',list(d.get('super_frame',5,slot*5)),expected)
                    assert d.num('custom_flags')&(16<<slot),(name,direction,n,'air ownership')
                    assert d.num('custom_timer',1,slot)==(174 if n==len(profile['frames']) else 0)
                    if n in(1,len(profile['frames'])):
                        air=83+slot*9;reaction=103+slot*14
                        height=(word(before,76)<<8)-int.from_bytes(before[11:14],'little')
                        assert d.num('game',2,air)==height,(name,slot,face,direction,n,'saved height')
                        vx,vy,ax,ay=struct.unpack_from('<hhhh',before,50)
                        for offset,value in ((air+2,vy),(air+4,-vx if face else vx),
                                             (reaction+4,-ax if face else ax),(reaction+6,ay)):
                            assert d.num('game',2,offset)==value%65536,(name,slot,face,direction,n,'saved velocity',offset,d.num('game',2,offset),value)
                    air_updates+=1
                assert d.num('sequence_move',1,slot)==(4 if direction==0 else 5)
                assert d.num('game',1,base+3)==age,(name,slot,face,direction,'saved jump age',d.num('game',1,base+3),age)
                assert not d.num('game',1,83+slot*9+8)
                air_cases+=1
    print(name,'air activation preserved the jump',flush=True)
report=dict(passed=True,cases=cases,original_startup_updates=updates,all_14_fighters=True,
    airborne_cases=air_cases,airborne_startup_updates=air_updates,
    both_slots_and_facings=True,fresh_button_chords_and_meter_boundaries=True,
    startup_pose_timing_and_freeze=True,only_raw_SPI_substituted=True,hardware_tested=False,
    code_sha256=hashlib.sha256((folder/'SFA2-walk.bin').read_bytes()).hexdigest())
(folder/'custom-activation-avr-checks.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps(report))
