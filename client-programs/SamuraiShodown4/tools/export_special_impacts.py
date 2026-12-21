"""Recover special attack records and check damage against executed SNES code."""
import csv,hashlib,json,struct
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1];OUT=ROOT/'build/recovered-combat'
KNOCKDOWN={}
ROM=(ROOT/'assets/Street Fighter Alpha 2 (USA).sfc').read_bytes()
def word(r,p):return int.from_bytes(r[p:p+2],'little')
def attack(r):
    p=word(r,0x1c);bank=r[0x1e]
    return r[(bank-126)*65536+p:][:28] if bank in (126,127) else ROM[((bank&63)<<16)+p:][:24]
def impact(r):
    return [ROM[0x1fa0f8+(r[4]&31)*32+16],r[10],r[11],r[13]&31,r[5]&15,r[9],r[14]&127,r[8],(r[4]>>7)+((r[4]>>5)&2),int(bool(r[16])),r[20],(r[6]&63)|(64 if r[4]&128 or r[9] in (4,7,28) else 0)|(r[14]&128),r[15]]
def damage(v,ahp,hp,combo,r1,r2,guard):
    variance=ROM[0x62d55+v[2 if ahp<48 else 1]*32+(r1&31)]
    base=max(0,v[0]+(variance if variance<128 else variance-256))
    if guard:
        if not v[9]:return 0
        base=(base+7)//8
    defense=31 if combo>=31 else ROM[0x657ab+v[8]*32+combo]
    if hp<48:defense+=ROM[0x633f5+(r2&31)]
    return ROM[0x63695+min(defense,32)*128+base]
def main():
    # Isolated, complete knockdown exits. Reactions truncated by the fixture
    # boundary are intentionally left unclaimed (zero means provisional).
    for name in ('ryu','ken'):
        folder=ROOT/f'build/reference-timing/specials-{name}-1'
        changes=list(csv.reader((folder/'impact-changes.csv').open()))
        dispatch={int(r[0]):int(r[9]) for r in csv.reader((folder/'impact-code.csv').open()) if r[1]=='c0a646'}
        snapshots=list(folder.glob('*-c0a646.wram'))
        for path in snapshots:
            tick=int(path.name[:6]);phase=(tick-2400)//150;ram=path.read_bytes();r=attack(ram)
            if phase not in (6,7,8,15,16,17) or r[9] not in (7,19):continue
            if sum((int(p.name[:6])-2400)//150==phase for p in snapshots)!=1:continue
            exits=[int(q[5])-dispatch[tick]-(r[13]&31) for q in changes if tick<int(q[0])<2400+(phase+1)*150 and q[2:5]==['5','2','0']]
            assert len(exits)==1,(path,exits)
            key=(r[9],r[6]);assert KNOCKDOWN.get(key,exits[0])==exits[0]
            KNOCKDOWN[key]=exits[0]
    source=json.loads((OUT/'motion-profiles.json').read_text())
    records=[[0]*13];ids=[];raws=[];projectiles=[];projectile_frames=[];vectors=[];provenance={};coverage={}
    def add(r):
        v=impact(r)
        if v not in records:records.append(v)
        raws.append(r)
        return records.index(v)
    for raw in source['attack_records']:ids.append(add(bytes.fromhex(raw)) if raw else 0)
    air=json.loads((OUT/'air-profiles.json').read_text())
    air_ids=[add(bytes.fromhex(raw)) if raw else 0 for raw in air['attack_records']]
    for name in ('ryu','ken'):
        folder=ROOT/f'build/reference-timing/specials-{name}-0'
        rows=list(csv.reader((folder/'projectiles.csv').open()))
        for phase in range(3):
            frames=[]
            for tick,obj,ptr,raw,record in rows:
                if (int(tick)-2400)//150!=phase:continue
                r=bytes.fromhex(record);o=bytes.fromhex(raw)
                frames.append([add(r),*struct.unpack('bbbB',r[:4])])
                assert word(o,0x32)==512+phase*128
            assert frames
            # The final collision record persists for the remaining flight.
            while len(frames)>1 and frames[-1]==frames[-2]:frames.pop()
            projectiles.append([len(projectile_frames),len(frames),47 if name=='ryu' else 42])
            projectile_frames+=frames
        for variant in (0,1,2,3,4):
            folder=ROOT/f'build/reference-timing/specials-{name}-{variant}'
            for f in [*folder.glob('*.csv'),*folder.glob('*.wram'),folder/'special-steps.bin']:
                provenance[str(f.relative_to(ROOT))]=hashlib.sha256(f.read_bytes()).hexdigest()
            by_tick={}
            for row in csv.reader((folder/'impact-code.csv').open()):by_tick.setdefault(int(row[0]),{})[row[1]]=row
            for f in sorted(folder.glob('*-c0a646.wram')):
                tick=int(f.name[:6]);phase=(tick-2400)//150
                if phase not in (0,1,2,6,7,8,15,16,17):continue
                ram=f.read_bytes();r=attack(ram);a=word(ram,0x28);b=word(ram,0x14);v=impact(r)
                idx=add(r);stages=by_tick[tick];guard=ram[b+0x43]==255
                assert 'c0a917' in stages,(f,guard)
                r1=int(stages['c0a6d4'][5])&31;r2=int(stages['c0a876'][5])&31 if 'c0a876' in stages else 0
                ahp=word(ram,a+62);hp=word(ram,b+62);combo=ram[b+0x4f]
                wanted=hp-int(stages['c0a917'][5]);actual=damage(v,ahp,hp,combo,r1,r2,guard)
                assert wanted==actual,(f,wanted,actual,v)
                assert v[3]==ram[a+0x2e]==ram[b+0x2e]
                vectors.append([idx,ahp,hp,combo,r1,r2,int(guard),wanted])
                coverage.setdefault(f'{name}/{variant}/{phase}',[]).append(dict(tick=tick,damage=wanted,contact=v[6],reaction=v[5],pause=v[3],attack=r.hex()))
    # Shinkuu Hadouken initial projectile descriptors, one per meter level.
    super_ids=[]
    shot_rows=list(csv.reader((ROOT/'build/reference-timing/supers-ryu/projectiles.csv').open()))
    for level in range(3):
        row=next(r for r in shot_rows if (int(r[0])-2400)//360==level)
        super_ids.append(add(bytes.fromhex(row[4])))
    all_impacts=records+[c[2] for c in json.loads((OUT/'super-animations.json').read_text())['combat']]
    sagat_path=OUT/'sagat.json'
    if sagat_path.exists():all_impacts += [c[2] for c in json.loads(sagat_path.read_text())['combat']]
    maxvariance=max(max(v[1:3]) for v in all_impacts)
    columns=1+max(v[0]+max(v if v<128 else v-256 for v in ROM[0x62d55+q*32:0x62d55+(q+1)*32]) for v in all_impacts for q in v[1:3])
    recovery=[];push=[]
    for strength in range(1+max(v[4] for v in all_impacts)):
        p=0x1fd71a+word(ROM,0x1fd71a+strength*2);start=p
        while ROM[p]<128:p+=1
        assert not any(ROM[start+20:p]), "Nonzero recoil exceeds runtime window"
        recovery.append(p-start+4);push.extend(list(ROM[start:p])[:20]+[0]*max(0,20-(p-start)))
    hurt_shapes=[];hurt_frames=[]
    folder=ROOT/'build/reference-timing/specials-ken-1'
    raw=(folder/'special-steps.bin').read_bytes();ram=(folder/'initial.wram').read_bytes()
    for phase,strength in ((17,1),(15,3)):
        start=max(int(p.name[:6]) for p in folder.glob('*-c0a646.wram') if (int(p.name[:6])-2400)//150==phase)
        frames=[]
        for offset in range(0,len(raw),8196):
            tick=int.from_bytes(raw[offset:offset+4],'little');r=raw[offset+4+0x980:offset+4+0xa80]
            if tick<=start or (tick-2400)//150!=phase:continue
            if r[5]!=2:
                if frames:break
                continue
            if r[0x2e]:continue
            bank=(r[0xee]-126)*65536;desc=ram[bank+word(r,0x1c):][:16];boxes=[]
            for slot in range(3):
                n=desc[slot];p=bank+word(r,0xd6+slot*2)+n*4
                boxes.append(list(struct.unpack('bbbB',ram[p:p+4])) if n else [0,0,0,0])
            shape=[sum(1<<i for i,n in enumerate(desc[:3]) if n),boxes+[[0,0,0,0]]]
            if shape not in hurt_shapes:hurt_shapes.append(shape)
            frames.append(hurt_shapes.index(shape))
        assert len(frames)==recovery[strength]-1,(phase,len(frames))
        frames.insert(0,frames[0]);hurt_frames.extend(frames+[frames[-1]]*(24-len(frames)))
    arrays={'super_shot_impacts':super_ids,'special_hurt_frames':hurt_frames,'special_push_steps':push,'special_frame_impacts':ids,'special_variance':list(ROM[0x62d55:0x62d55+(maxvariance+1)*32]),'special_combo_defense':list(ROM[0x657ab:0x657ab+128]),'special_recovery':recovery,'special_damage':[ROM[0x63695+d*128+b] for d in range(33) for b in range(columns)]}
    header=['/* Generated from the original special-move traces. */','#ifndef SFA2_SPECIAL_DATA_H','#define SFA2_SPECIAL_DATA_H','#include "normal_impact.h"',f'#define SPECIAL_DAMAGE_COLUMNS {columns}',
        'typedef struct {NormalImpact impact;uint8_t combo_bank,chip,limit,launch;} SpecialImpact;',
        'typedef struct {uint8_t first,count,offset;} ProjectileProfile;',
        'typedef struct {uint8_t impact;OriginalBox box;} ProjectileFrame;',
        'static const SpecialImpact special_impacts[] NORMAL_STORAGE={'+','.join('{{'+','.join(map(str,v[:8]+[v[12]]))+'},'+','.join(map(str,v[8:12]))+'}' for v in records)+'};',
        'static const ProjectileProfile projectile_profiles[] NORMAL_STORAGE={'+','.join('{'+','.join(map(str,r))+'}' for r in projectiles)+'};',
        'static const ProjectileFrame projectile_frames[] NORMAL_STORAGE={'+','.join('{'+str(r[0])+',{'+','.join(map(str,r[1:]))+'}}' for r in projectile_frames)+'};']
    for name,data in arrays.items():
        spi=name in ('special_damage','special_variance','special_combo_defense')
        if spi:header.append('#ifndef __AVR__')
        header.append(f'static const uint8_t {name}[] NORMAL_STORAGE={{'+','.join(map(str,data))+'};')
        if spi:header.append('#endif')
    header.append('static const NormalShape special_hurt_shapes[] NORMAL_STORAGE={'+','.join('{{'+','.join('{'+','.join(map(str,b))+'}' for b in boxes)+'},'+str(mask)+'}' for mask,boxes in hurt_shapes)+'};')
    header.append('#endif')
    (ROOT/'fifo_display/special_data.h').write_text('\n'.join(header)+'\n')
    air_frames=[[v[0],v[1],v[2],air_ids[v[3]],v[4]] for v in air['frames']]
    ah=['/* Generated air Tatsumaki: animation is independent of jump physics. */',
        '#ifndef SFA2_AIR_DATA_H','#define SFA2_AIR_DATA_H','#include "special_moves.h"',
        'typedef struct {uint8_t first,count,landing_pose,landing_shape;} AirProfile;',
        'typedef struct {uint8_t duration,pose,shape,impact,juggle;} AirFrame;',
        'static const AirProfile air_profiles[] NORMAL_STORAGE={'+','.join('{'+','.join(map(str,p))+'}' for p in air['profiles'])+'};',
        'static const AirFrame air_frames[] NORMAL_STORAGE={'+','.join('{'+','.join(map(str,p))+'}' for p in air_frames)+'};',
        'static const NormalShape air_shapes[] NORMAL_STORAGE={'+','.join('{{'+','.join('{'+','.join(map(str,b))+'}' for b in boxes)+'},'+str(mask)+'}' for mask,boxes in air['shapes'])+'};','#endif']
    (ROOT/'fifo_display/air_data.h').write_text('\n'.join(ah)+'\n')
    air['linked_frames']=air_frames
    (OUT/'air-profiles.json').write_text(json.dumps(air,indent=2)+'\n')
    (OUT/'special-vectors.txt').write_text('\n'.join(' '.join(map(str,v)) for v in vectors)+'\n')
    for f in ('tools/capture.cpp','tools/export_special_impacts.py','tools/export_motion_profiles.py','build/recovered-combat/motion-profiles.json','build/reference-timing/supers-ryu/projectiles.csv'):
        provenance[f]=hashlib.sha256((ROOT/f).read_bytes()).hexdigest()
    limitations=['Projectile clash distance, expiry and visuals remain prototype behavior.',
        'Global hitstop still freezes both fighters and projectiles together.',
        'Measured source knockdown totals are 99/112; reaction-runtime.json supplies launch, bounce and recovery scripts. Exact handler-transition delays and reaction-12 overlays remain deferred.',
        'Grounded Tatsumaki body separation is fitted to the measured 21-source-pixel gap, not a complete original pushbox dispatcher.',
        'Ordinary air Tatsumaki and juggle gates are covered by air-profiles.json and juggle-recovery.json; dizzy, throws, supers and turbo/custom-combo modifiers remain deferred.']
    (OUT/'special-recovery.json').write_text(json.dumps(dict(passed=True,damage_vectors=len(vectors),records=records,hurt_shapes=hurt_shapes,projectiles=projectiles,projectile_frames=projectile_frames,arrays=arrays,coverage=coverage,knockdown_updates={str(k):v for k,v in KNOCKDOWN.items()},limitations=limitations,trace_sha256=provenance,rom_sha256=hashlib.sha256(ROM).hexdigest()),indent=2)+'\n')
    print('Verified special damage/chip vectors:',len(vectors),'impact records:',len(records),'damage columns:',columns,'recovery:',recovery)
if __name__=='__main__':main()
