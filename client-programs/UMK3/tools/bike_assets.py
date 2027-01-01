"""Bicycle process records for the shared controlled-flight/paired-pose ABI."""
import json
import struct
from source_sonya_bike import miss,blocked,capture
from source_combat import script


def programs(sources):
    sonya=sources[2]
    result=dict(miss=miss(sonya),hits=[],blocks=[],choices=[])
    for age in range(7,19):
        def count(f):return capture(sonya,sonya,age,f)['rise_sleeps']
        low=count(0);high=count(65535);cut=65535
        if low!=high:
            a,b=0,65535
            while a<b:
                mid=(a+b)//2
                if count(mid)==low:a=mid+1
                else:b=mid
            cut=a
        indices=[]
        for fraction in (0,cut) if low!=high else (0,):
            variants=[capture(sonya,v,age,fraction,owner_first=False) for v in sources]
            rows=variants[0]['fields'];fields=[]
            for r in rows:
                fields.append(dict(pose=r['owner_pose'],collision=r['owner_pose'],
                    y=r['owner_y']+sonya.ground*65536-fraction,
                    post_y=r['owner_post_y']+sonya.ground*65536-fraction,
                    vx=r['owner_request_vx'],no_collision=True,active=False))
            y=fields[-1]['post_y']+fraction
            # Release already displays the first recovery image for one sleep.
            recovery=[p for p,n,_,_ in script(sonya,66,2,4) for _ in range(n)]
            for pose in recovery[1:]:
                before=y;y+=0x6ccc
                fields.append(dict(pose=pose,collision=pose,y=before-fraction,
                    post_y=y-fraction,vx=0xcccc,no_collision=True))
            pose=sonya.animation(22)[1];vy=0x1b333
            while y>>16<0:
                before=y;vy+=0x6ccc;y+=vy
                fields.append(dict(pose=pose,collision=pose,y=before-fraction,
                    post_y=y-fraction,vx=0,no_collision=True,fall=True,
                    face_opponent=before==fields[-1]['post_y']+fraction and len(fields)==len(rows)+len(recovery)-1))
            landing=len(fields)
            for pose in (sonya.animation(22)[1],)*3+(sonya.animation(22)[0],)*3:
                fields.append(dict(pose=pose,collision=pose,y=0,post_y=0,vx=0))
            indices.append(len(result['hits']))
            result['hits'].append(dict(fields=fields,landing=landing,targets=variants,fraction=fraction))
        result['choices'].append((cut,*indices,indices[-1]))
        # Blocked flight inherits its live root/fraction and cycle cursor.
        b=blocked(sonya,age);origin=b['fields'][0]['y']
        fields=b['fields'][:b['landing']]
        cycle=sonya.animation(66,part=1);cursor=(age-7+3)//4
        y=fields[-1]['post_y'];vy=fields[-1]['vy'];pose=fields[-1]['pose']
        # Extend the flight so an arbitrary high or fractional contact can
        # land by the shared live floor test, rather than a sampled duration.
        while len(fields)<120:
            n=len(fields)
            if n and (n-1)%4==0:pose=cycle[(cursor+(n-1)//4)%len(cycle)]
            before=y;vy+=0x6ccc;y+=vy
            fields.append(dict(pose=pose,collision=pose,y=before,post_y=y,vx=0,no_collision=True))
        for r in fields:
            r['y']-=origin;r['post_y']-=origin;r['fall']=True
        for pose in (sonya.animation(22)[1],)*3+(sonya.animation(22)[0],)*3:
            fields.append(dict(pose=pose,collision=pose,y=0,post_y=0,vx=0))
        result['blocks'].append(dict(fields=fields,landing=120))
    all_fields=result['miss']['fields']+[r for h in result['hits']+result['blocks'] for r in h['fields']]
    result['poses']=list(dict.fromkeys([p for r in all_fields for p in (r['pose'],r['collision'])]+[result['miss']['terminal_pose']]))
    return result


def export(out,bike,sources,maps,allocate):
    owner=maps[2];rules=[]
    for program in [bike['miss'],*bike['blocks'],*bike['hits']]:
        data=[]
        for n,r in enumerate(program['fields']):
            flags=(1 if r.get('active') else 0)|(2 if r.get('fall') else 0)
            y,post=r['y'],r['post_y']
            if n>=program['landing']:y=post=0
            if r.get('stage')=='fall':flags|=2
            collision=owner[r['collision']]|(0x8000 if post!=y else 0)
            collision|=0x1000 if r.get('no_repell') or program is bike['miss'] and n==program['landing'] else 0
            collision|=0x2000 if r.get('no_collision') else 0
            collision|=0x4000 if r.get('instant_dx') or r.get('face_opponent') else 0
            data.append(struct.pack('<HihHhHH',owner[r['pose']]|flags<<12,r['vx'],y//65536,y&65535,post//65536,post&65535,collision))
        is_miss=program is bike['miss']
        terminal=owner[program['terminal_pose']] if is_miss else 0
        data.append(struct.pack('<HihHhHH',0x8000|terminal,0,0,0,0,0,0x1000 if is_miss else 0))
        rules.append((allocate(b''.join(data)),len(data),program['landing'],32 if is_miss else 2|32,66))
    rule_address=allocate(b''.join(struct.pack('<IBBBB',*r) for r in rules))
    choices=allocate(b''.join(struct.pack('<HBB',c[0],13+c[1],13+c[2]) for c in bike['choices']))
    targets=[]
    for h in bike['hits']:
        for j,t in enumerate(h['targets']):
            data=[]
            for n,r in enumerate(t['fields']):
                y=r['victim_post_y']+sources[j].ground*65536-h['fraction']
                flags=(8 if r['matched'] else 0)|(32 if r['stage']=='release' else 0)
                if n==0 or (n-1)%4==0:flags|=16
                if n==t['rise_sleeps']:flags|=64
                if r['smack']:flags|=1
                data.append(struct.pack('<HHihHB',owner[r['owner_pose']],maps[j][r['victim_pose']],38<<16,y//65536,y&65535,flags))
            address=allocate(b''.join(data))
            targets.append((address,0,255,0,0,0,0,
                (sources[j].ground-sources[2].ground-27)&255,t['release_wake']))
    target_address=allocate(b''.join(struct.pack('<II7B',*r) for r in targets))
    (out/'psx_bike_assets.h').write_text('#pragma once\n'+
        f'#define PSX_BIKE_RULES {rule_address}UL\n#define PSX_BIKE_CHOICES {choices}UL\n#define PSX_BIKE_TARGETS {target_address}UL\n')
    (out/'bike.json').write_text(json.dumps(dict(choices=bike['choices'],rules=rules,targets=targets,
        source='MKPROP prop_sonya_bike_kick/bike_hit/bike_hit_call; MKREACT r_post_bike',
        pose_count=len(bike['poses'])),indent=2)+'\n')
