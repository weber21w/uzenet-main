"""Retain source-executed Custom Combo playback for the playable roster.

This is data recovery, not a declaration that the AVR mechanic is complete.
The resource preserves source bytes, eligibility and movement independently of
runtime packing. --check uses the retained vectors without research captures.
"""
import argparse
import hashlib
import json
import struct
from pathlib import Path
from capture_missing_mechanics import ROOT, OUT, ROSTER
from export_special_impacts import impact
from original_mechanics_art import retain_poses
from recover_custom_moves import cancel as source_special_gate, OWNER_OFFSETS

RESOURCE=ROOT/'assets/resources/combat/custom-playback.json'
BUTTONS=[2,512,1024,1,256,2048]
SELECTORS=[12,13,19,20,21,22,23,24,25,34,1,2,3,4,5,6,7,8,9,18,31]
ROM_SHA='910a29f834199c63c22beddc749baba746da9922196a553255deade59f4fc127'

def word(b,p):return int.from_bytes(b[p:p+2],'little')
def signed24(b,p):
    v=int.from_bytes(b[p:p+3],'little')
    return v-(1<<24) if v&(1<<23) else v

def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()

def mapping_for(name):
    result={}
    path=ROOT/f'build/recovered-combat/{name}-pose-map.json'
    if path.exists():result.update({int(k):v for k,v in json.loads(path.read_text()).items()})
    if name in ('ryu','ken'):
        data=json.loads((ROOT/'build/recovered-combat/normals-recovery.json').read_text())
        result.update({int(k):v['library_pose'] for k,v in data['fighters'][name]['mapping'].items()})
        data=json.loads((ROOT/'build/recovered-combat/motion-pose-mapping.json').read_text())
        result.update({int(k.split('/')[1]):v['library_pose'] for k,v in data.items() if k.startswith(name+'/')})
        for file,key in [('reaction-runtime.json','mapping'),('interaction-pose-map.json',None)]:
            data=json.loads((ROOT/'build/recovered-combat'/file).read_text())
            result.update({int(k):v for k,v in (data[key] if key else data)[name].items()})
    return result

class Capture:
    def __init__(self,folder):
        self.folder=folder
        self.plan=json.loads((folder/'plan.json').read_text())
        self.period=self.plan['period']
        self.raw=(folder/'actor-updates.bin').read_bytes()
        self.eligible=(folder/'eligibility.bin').read_bytes()
        self.globals=(folder/'globals.bin').read_bytes()
        self.gates=(folder/'gate-bits.bin').read_bytes() if (folder/'gate-bits.bin').exists() else None
        self.drift=(folder/'update-drift.bin').read_bytes() if (folder/'update-drift.bin').exists() else None
        self.drift_calls=(folder/'drift.bin').read_bytes() if (folder/'drift.bin').exists() else None
        camera=folder/'update-camera.bin'
        self.viewport=(camera if camera.exists() else folder/'viewport.bin').read_bytes()
        assert len(self.raw)==len(self.plan['cases'])*self.period*576,folder
    def rows(self,case):
        result=[]
        for t in range(case*self.period,(case+1)*self.period):
            if not self.eligible[t*2]&1:continue
            raw=self.raw[t*576:(t+1)*576]
            result.append(dict(field=t%self.period,before=raw[4:260],actor=raw[260:516],
                desc=raw[516:532],boxes=raw[532:548],attack=raw[548:576],
                freeze=self.globals[t*4+1],gates=self.gates[t] if self.gates else None,
                drift=struct.unpack_from('<h',self.drift,t*2)[0] if self.drift else None,
                viewport=word(self.viewport,t*2),
                drift_call=self.drift_calls[t*20:(t+1)*20] if self.drift_calls else None))
        return result
    def proof(self):
        return {str(p.relative_to(ROOT)):sha(p) for p in self.folder.iterdir()
                if p.name in ('plan.json','inputs.txt','actor-updates.bin','eligibility.bin','globals.bin',
                              'gate-bits.bin','update-drift.bin','drift.bin','drift-calls.csv','viewport.bin','update-camera.bin','position-writes.csv')}

def combat_record(actor,desc,boxes,raw,custom,rom):
    shapes=[list(struct.unpack_from('<bbbB',boxes,j*4)) for j in range(4)]
    if not actor[19]&64:
        for box in shapes:box[0]=-box[0]
    v=impact(raw) if desc[3] else [0]*13
    if custom and desc[3]:
        v[0]=rom[0x1fa0f8+(raw[22]&31)*32+16]
        # C0:A3D4-A3DE replaces the launch selector (+45), not the
        # ordinary reaction/effect opcode at attack byte9.
        v[11]=(raw[21]&63)|(v[11]&192)
        v[8]=7 if raw[24] else 5+bool(raw[4]&64) if raw[4]&128 else 8+2*bool(raw[19])
    return (b''.join(struct.pack('<bbbB',*box) for box in shapes)+
            bytes([sum(1<<j for j in range(4) if desc[j])]+v[:8]+[v[12]]+v[8:12]+[desc[11]])).hex()

def recover():
    rom=(ROOT/'assets/Street Fighter Alpha 2 (USA).sfc').read_bytes()
    assert hashlib.sha256(rom).hexdigest()==ROM_SHA
    result=dict(schema=1,source_rom_sha256=ROM_SHA,runtime_implemented=False,fighters={})
    for name,original in ROSTER:
        ground=Capture(OUT/('custom-'+name+('v4' if name=='ken' else '-v3' if name=='akuma' else '-v2')))
        # Birdie's six-update jump startup is still grounded at the early
        # activation. Its original later-air capture contains every terminal
        # entry; all other fighters use the longer remaining-airtime control.
        air=Capture(OUT/('custom-air-normals-'+name+('' if name=='birdie' else '-early')))
        air_activation=Capture(OUT/('custom-air-'+name))
        special=Capture(OUT/('custom-specials-'+name+('-v6' if name=='m-bison' else 'v4')))
        startup_case=next(i for i,c in enumerate(ground.plan['cases']) if c['custom'] and c['name']=='activation')
        startup=[]
        for r in ground.rows(startup_case):
            a=r['actor'];b=r['before']
            if a[6]==16 or b[6]==16:
                startup.append(r)
                if a[6]!=16:break
        assert startup and startup[-1]['actor'][92],name
        raw_profiles={99:startup};normal_pairs=0;normal_updates=0
        air_startups=[];jump_directions={}
        for direction in range(3):
            rows=air_activation.rows(direction)
            air_startups.append([r for r in rows if r['actor'][6]==16 or r['before'][6]==16])
            jump=[r for r in rows if r['field']>=108 and r['actor'][6]==6 and
                  (r['field']<126 or r['before'][6]==6)]
            assert jump and air_startups[-1][-1]['actor'][92],(name,direction)
            move=(4,5,3)[direction];raw_profiles[move]=jump;jump_directions[move]=direction
        for i,c in enumerate(ground.plan['cases']):
            if not c.get('custom') or c.get('stance') not in ('standing','crouching'):continue
            control=next(j for j,d in enumerate(ground.plan['cases']) if not d.get('custom') and d['name']==c['name'])
            ordinary=[r for r in ground.rows(control) if r['actor'][6]==10]
            custom=[r for r in ground.rows(i) if r['actor'][6]==10 and r['actor'][39]]
            assert len(ordinary)==len(custom)>0,(name,c['name'],len(ordinary),len(custom))
            for a,b in zip(ordinary,custom):
                assert a['actor'][33]==b['actor'][33] and all(a[k]==b[k] for k in ('desc','boxes','attack')),(name,c['name'],a['field'],b['field'])
            move=6+BUTTONS.index(c['button'])+(6 if c['stance']=='crouching' else 0)
            raw_profiles[move]=custom;normal_pairs+=1;normal_updates+=len(custom)
        assert normal_pairs==12,name
        air_controls={};ordinary_air_scripts={};air_recovery={}
        for i,c in enumerate(air.plan['cases']):
            rows=[r for r in air.rows(i) if r['field']>=c['attack'] and r['actor'][6]==6 and r['actor'][7]==6]
            assert rows,(name,c['name'],'No executed air normal')
            assert rows[-1]['actor'][31]&128,(name,c['name'],'Air normal truncated before its terminal entry')
            move=18+BUTTONS.index(c['button'])+(6 if c['direction'] else 0)
            if c['direction']==64:
                other=air_controls[move]
                # A backward jump may land earlier, truncating the same script.
                for a,b in zip(other,rows):
                    assert a['actor'][33]==b['actor'][33] and all(a[k]==b[k] for k in ('desc','boxes','attack')),(name,c['name'],'Different backward-air animation')
            else:
                raw_profiles[move]=rows;air_controls[move]=rows
                tail=[r for r in air.rows(i) if r['field']>rows[0]['field'] and r['actor'][6]==6 and r['actor'][7]==2]
                def recovery_signature(r):
                    return r['actor'][33],combat_record(r['actor'],r['desc'],r['boxes'],r['attack'],True,rom)
                initial_signature=recovery_signature(rows[-1])
                changed=next((j for j,r in enumerate(tail)if recovery_signature(r)!=initial_signature),None)
                if changed is not None:
                    signature=recovery_signature(tail[changed])
                    assert all(recovery_signature(r)==signature for r in tail[changed:]),(name,move,'Nonconstant air recovery needs a script')
                    air_recovery[move]=dict(delay=changed,original_pose=signature[0],combat=signature[1],
                        source_fields=[r['field']for r in tail[:changed+1]])
                actor=rows[0]['actor'];bank=(actor[238]-126)*65536;pc=word(actor,26)
                snapshot=next(air.folder.glob(f'script-*-{bank+pc:06x}.wram'))
                ram=snapshot.read_bytes()
                descriptors=word(actor,246)+word(rom,0x1f9f92+original*2)
                entries=[]
                for _ in range(128):
                    duration,flags,pose,d=ram[bank+pc:bank+pc+4];pc+=4
                    desc=ram[bank+descriptors+d*16:bank+descriptors+d*16+16]
                    boxes=[];attack=bytes(28)
                    for j in range(4):
                        at=bank+word(actor,214+j*2)+desc[j]*(28 if j==3 else 4)
                        boxes.append(ram[at:at+4] if desc[j] else bytes(4))
                        if j==3 and desc[j]:attack=ram[at:at+28]
                    direction_flags=8 if desc[3] and attack[7]&128 else 4 if desc[3] and not(actor[19]^attack[7])&64 else 0
                    entries.append(dict(duration=duration,flags=flags,original_pose=pose,
                        runtime_flags=direction_flags,combat=combat_record(actor,desc,b''.join(boxes),attack,False,rom)))
                    if flags&128:break
                else:raise AssertionError((name,move,'Unterminated air-normal script'))
                ordinary_air_scripts[move]=entries
        assert all(i in raw_profiles for i in range(18,30)),name
        rejected=[];variants={}
        for i,c in enumerate(special.plan['cases']):
            rows=[r for r in special.rows(i) if r['actor'][6]==14 and r['actor'][39]]
            if not rows:
                rejected.append(dict(case=i,name=c['name'],profile=c['profile']))
                assert c['name'].startswith('short-charge-'),(name,c,'Missing original special')
                continue
            if c['name'].startswith('charge-') or c['name'].endswith('-followup'):
                variants[c['name']+'-'+str(c['strength'])]=dict(case=i,profile=c['profile'],rows=rows)
            else:
                assert c['profile'] not in raw_profiles,(name,c)
                raw_profiles[c['profile']]=rows
        # Original reaction directory uses the same selector identities as the
        # ordinary port, with different scripts. Read actual decompressed WRAM.
        snapshot=next(ground.folder.glob('script-*.wram'));ram=snapshot.read_bytes();actor=ram[0x700:0x800]
        bank=(actor[238]-126)*65536;base=word(actor,246)
        directory=base+word(rom,0x1fa010+original*2)
        descriptors=base+word(rom,0x1f9f92+original*2)
        reactions={};needed={r['actor'][33] for rows in raw_profiles.values() for r in rows}
        needed.update(r['actor'][33] for rows in air_startups for r in rows)
        needed.update(e['original_pose'] for entries in ordinary_air_scripts.values() for e in entries)
        for number,selector in enumerate(SELECTORS):
            q=base+word(ram,bank+directory+selector*2);entries=[]
            for _ in range(128):
                duration,flags,pose,d=ram[bank+q:bank+q+4];q+=4
                desc=ram[bank+descriptors+d*16:bank+descriptors+d*16+16]
                boxes=b''.join(ram[bank+word(actor,214+j*2)+desc[j]*4:bank+word(actor,214+j*2)+desc[j]*4+4] if desc[j] else bytes(4) for j in range(3))+bytes(4)
                entries.append(dict(duration=duration,flags=flags,original_pose=pose,
                    combat=combat_record(actor,desc,boxes,bytes(28),False,rom)))
                needed.add(pose)
                if flags&128:break
            else:raise AssertionError((name,selector,'Unterminated reaction script'))
            reactions[str(51+number)]=dict(original_selector=selector,entries=entries)
        needed.update(v['original_pose']for v in air_recovery.values())
        for v in variants.values():needed.update(r['actor'][33] for r in v['rows'])
        mapping=retain_poses(name,needed,[special.folder,air.folder,ground.folder],mapping_for(name))
        combats=[];attacks={};profiles={}
        drift_at=0x1f0000+word(rom,0x1fa57a+original*2);drift_table=list(rom[drift_at:drift_at+12])
        def convert(move,rows):
            frames=[];metadata=[];source=[];intrinsic_total=0;last_x=0
            first_source_x=signed24(rows[0]['before'],8)
            for age,r in enumerate(rows,1):
                a,b,d,raw=r['actor'],r['before'],r['desc'],r['attack']
                record=combat_record(a,d,r['boxes'],raw,move!=99,rom)
                if record not in combats:combats.append(record)
                index=combats.index(record)
                if d[3]:
                    originals=attacks.setdefault(str(index),[])
                    if raw.hex() not in originals:originals.append(raw.hex())
                face=1 if a[19]&64 else -1
                drift=r['drift']
                selector=(3 if a[118] else 0)+(a[119]>>1)
                assert selector<6,(name,move,selector)
                if drift is None:
                    # Ground controls prove this source call structure. Air
                    # poses are overlaid on the ordinary jump trajectory.
                    drift=(drift_table[(6 if a[117] else 0)+selector]<<4) if move!=99 and not d[15]&128 else 0
                    if b[6]==0 and 6<=move<18:drift+=1024
                    drift*=face
                intrinsic=(signed24(a,8)-signed24(b,8)-drift)*face
                if move in jump_directions:
                    # The original common viewport clamp is environment
                    # motion. Jump root motion comes from the actual velocity
                    # used by this update, not that later boundary correction.
                    intrinsic=struct.unpack_from('<h',b,50)[0]*face if b[6]==6 and b[7] else 0
                intrinsic_total+=intrinsic
                x=round(intrinsic_total*25/8192);dx=x-last_x;last_x=x
                height=word(a,76)-word(a,12)
                lift=0 if move==99 else 1 if 18<=move<30 else max(0,round(height*5/7))
                # GameSuperPause consumes the preceding committed frame. The
                # original's final phase-6 update still owns the freeze even
                # though the global counter has already reached zero.
                flags=(int(a[6]==16 and a[7]>=4) if move==99 else int(bool(r['freeze'])))
                if move==99 and a[6]!=16:flags|=32
                if d[3]:flags|=8 if raw[7]&128 else 4 if not(a[19]^raw[7])&64 else 0
                # A projectile changes +86 from zero to nonzero at release.
                if a[134] and not b[134] and move>=30 and move!=99:flags|=2
                if name=='m-bison' and 78<=move<82:
                    # C1:7719-774A uses viewport-relative ROM positions,
                    # not an offset from the opponent. Keep arrival centered
                    # around source screen X128 so it fits the signed frame.
                    arrival=b[7]==4 and a[7]==6
                    flags=128 if arrival else 64 if a[7]==4 else 0
                    if arrival:
                        position=word(rom,0x1fd11c+(0,2,1,3)[move-78]*2)
                        expected=r['viewport']+(position if a[19]&64 else 256-position)
                        # C1:F88A-F932 applies body/viewport bounds after the
                        # warp write. ADC/ADC/SBC with clear carry makes the
                        # positive right limit viewport+257-halfwidth.
                        expected=max(r['viewport']+a[136],min(expected,r['viewport']+257-a[136]))
                        assert word(a,9)==expected,(name,move,r['field'],word(a,9),expected)
                        dx=round((position-128)*25/32)
                    else:dx=0
                if move==99:dx=0
                assert -128<=dx<=127 and 0<=lift<256,(name,move,age,dx,lift)
                frames.append([mapping[a[33]],lift,dx,flags,index])
                # Preserve selectors and gates separately from render flags.
                # Source posture is inherited into a special after crouch/air.
                calls=r['drift_call']
                meta_selector=selector|(8 if calls is not None and not calls[17] else 0)
                # Captured calls describe input eligibility before that
                # update. Runtime queries the next input after this frame.
                # A fresh special is absent in whiff playback, so evaluate
                # its independently verified original owner predicate too.
                gates=(rows[age]['gates'] or 0)&1 if age<len(rows) else 0
                owner=bytes(a[j] for j in OWNER_OFFSETS)
                if source_special_gate(0xc10e37,owner,bytes([2,0,0]),bytes(6)):gates|=2
                air_owner=bytearray(owner);air_owner[4]=0
                if tuple(owner[:2])==(2,0) and tuple(owner[2:4])!=(6,6) and source_special_gate(0xc10e37,air_owner,bytes([2,0,0]),bytes(6)):gates|=4
                metadata.append([meta_selector,gates])
                source.append([r['field'],a[33],word(a,26),a[30],a[6],a[7],a[39],a[92],a[94],a[117],a[118],a[119],intrinsic,drift*face])
            return dict(frames=frames,metadata=metadata,source=source)
        for move,rows in raw_profiles.items():profiles[str(move)]=convert(move,rows)
        airborne_startup=[convert(99,rows) for rows in air_startups]
        for key,v in variants.items():v['playback']=convert(v['profile'],v.pop('rows'))
        for entries in ordinary_air_scripts.values():
            for entry in entries:
                entry['pose']=mapping[entry['original_pose']]
                if entry['combat'] not in combats:combats.append(entry['combat'])
                entry['combat']=combats.index(entry['combat'])
        for v in air_recovery.values():
            v['pose']=mapping[v['original_pose']]
            if v['combat']not in combats:combats.append(v['combat'])
            v['combat']=combats.index(v['combat'])
        for record in reactions.values():
            for entry in record['entries']:entry['pose']=mapping[entry['original_pose']]
        evidence={}
        for capture in (ground,air,air_activation,special):evidence.update(capture.proof())
        evidence[str(snapshot.relative_to(ROOT))]=sha(snapshot)
        result['fighters'][name]=dict(original_id=original,profiles=profiles,combat=combats,
            original_attack_records=attacks,reactions=reactions,drift_table=drift_table,variants=variants,
            airborne_startup=airborne_startup,
            ordinary_air_normals=ordinary_air_scripts,air_recovery=air_recovery,
            rejected_attempts=rejected,ground_normal_control_pairs=normal_pairs,
            ground_normal_animation_updates_compared=normal_updates,pose_mapping=mapping,source_sha256=evidence)
        print(name,len(profiles),'profiles',len(combats),'combat records',len(needed),'original poses',flush=True)
    validate(result)
    RESOURCE.write_text(json.dumps(result,indent=2)+'\n')
    return result

def validate(s):
    assert s['source_rom_sha256']==ROM_SHA and not s['runtime_implemented']
    assert set(s['fighters'])=={name for name,_ in ROSTER}
    frames=normals=specials=reactions=impact_records=0
    for name,f in s['fighters'].items():
        assert f['ground_normal_control_pairs']==12 and len(f['drift_table'])==12
        assert all(str(i) in f['profiles'] for i in [*range(6,30),99])
        assert set(map(int,f['reactions']))==set(range(51,72))
        for index,records in f['original_attack_records'].items():
            packed=bytes.fromhex(f['combat'][int(index)])
            for raw in records:
                original=bytes.fromhex(raw)
                # C0:A3A1 -> strength, A3D4 -> CC launch, A5B9 -> effect.
                assert packed[21]==original[5]&15,(name,index,'strength')
                assert packed[22]==original[9],(name,index,'reaction opcode')
                assert packed[29]&63==original[21]&63,(name,index,'custom launch selector')
                impact_records+=1
        for move,p in f['profiles'].items():
            assert len(p['frames'])==len(p['metadata'])==len(p['source'])>0
            for frame,meta,source in zip(p['frames'],p['metadata'],p['source']):
                assert frame[0]==f['pose_mapping'].get(source[1],f['pose_mapping'].get(str(source[1])))
                assert len(bytes.fromhex(f['combat'][frame[4]]))==31
                assert len(frame)==5 and len(meta)==2 and meta[0]&7<6
            frames+=len(p['frames']);specials+=int(30<=int(move)<96)
        normals+=f['ground_normal_animation_updates_compared']
        reactions+=sum(len(r['entries']) for r in f['reactions'].values())
    return dict(passed=True,retained_fighters=len(s['fighters']),playback_updates=frames,
        ground_normal_control_updates=normals,special_profiles=specials,reaction_script_entries=reactions,custom_impact_records_checked=impact_records,
        runtime_implemented=False)

if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__);parser.add_argument('--check',action='store_true')
    args=parser.parse_args();data=json.loads(RESOURCE.read_text()) if args.check else recover()
    print(json.dumps(validate(data)))
